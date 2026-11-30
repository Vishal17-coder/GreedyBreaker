package com.greedybreaker.service;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.config.EngineProperties;
import com.greedybreaker.dto.engine.EngineOutputDTO;
import com.greedybreaker.dto.engine.EngineSearchConfigDTO;
import com.greedybreaker.exception.EngineExecutionException;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Service;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.TimeUnit;

@Service
public class EngineProcessSupervisor {

    private static final Logger log = LoggerFactory.getLogger(EngineProcessSupervisor.class);

    private final EngineProperties engineProperties;
    private final ObjectMapper objectMapper;

    public EngineProcessSupervisor(EngineProperties engineProperties, ObjectMapper objectMapper) {
        this.engineProperties = engineProperties;
        this.objectMapper = objectMapper;
    }

    public static class ProcessExecutionResult {
        private final boolean timedOut;
        private final int exitCode;
        private final EngineOutputDTO output;
        private final String stdout;
        private final String stderr;
        private final double elapsedMs;

        public ProcessExecutionResult(boolean timedOut, int exitCode, EngineOutputDTO output,
                                      String stdout, String stderr, double elapsedMs) {
            this.timedOut = timedOut;
            this.exitCode = exitCode;
            this.output = output;
            this.stdout = stdout;
            this.stderr = stderr;
            this.elapsedMs = elapsedMs;
        }

        public boolean isTimedOut() { return timedOut; }
        public int getExitCode() { return exitCode; }
        public EngineOutputDTO getOutput() { return output; }
        public String getStdout() { return stdout; }
        public String getStderr() { return stderr; }
        public double getElapsedMs() { return elapsedMs; }
    }

    private record RawProcessOutput(boolean timedOut, int exitCode, String stdout, String stderr, double elapsedMs) {}

    public ProcessExecutionResult executeEngine(EngineSearchConfigDTO config, long timeoutMs) {
        RawProcessOutput raw = runSubprocess(config, timeoutMs);
        if (raw.timedOut()) {
            return new ProcessExecutionResult(true, -1, null, "", raw.stderr(), raw.elapsedMs());
        }
        if (raw.exitCode() != 0) {
            log.error("C++ Engine exited with non-zero code {}. Stderr: {}", raw.exitCode(), raw.stderr());
            return new ProcessExecutionResult(false, raw.exitCode(), null, raw.stdout(), raw.stderr(), raw.elapsedMs());
        }
        try {
            EngineOutputDTO outputDTO = objectMapper.readValue(raw.stdout(), EngineOutputDTO.class);
            return new ProcessExecutionResult(false, 0, outputDTO, raw.stdout(), raw.stderr(), raw.elapsedMs());
        } catch (IOException e) {
            throw new EngineExecutionException("Failed to parse engine search JSON: " + e.getMessage(), e);
        }
    }

    /**
     * Executes a generic schema_version=2.0 CLI command (certifiers, labs, etc.)
     * against greedybreaker_cli with strict timeout and structured error handling.
     */
    public JsonNode executeCommand(Object requestPayload, long timeoutMs) {
        RawProcessOutput raw = runSubprocess(requestPayload, timeoutMs);
        if (raw.timedOut()) {
            throw new EngineExecutionException("Engine command exceeded timeout (" + timeoutMs + " ms).", -1, raw.stderr());
        }
        if (raw.exitCode() != 0) {
            String message = extractStructuredError(raw.stderr(), "Engine command failed with exit code " + raw.exitCode());
            throw new IllegalArgumentException(message);
        }
        try {
            return objectMapper.readTree(raw.stdout());
        } catch (IOException e) {
            throw new EngineExecutionException("Failed to parse command response JSON: " + e.getMessage(), e);
        }
    }

    private String extractStructuredError(String stderr, String fallback) {
        if (stderr == null || stderr.isBlank()) return fallback;
        try {
            JsonNode err = objectMapper.readTree(stderr);
            if (err.has("error") && err.get("error").isTextual()) {
                return err.get("error").asText();
            }
        } catch (Exception ignored) {
            // Non-JSON stderr falls back cleanly
        }
        return fallback;
    }

    private RawProcessOutput runSubprocess(Object inputPayload, long timeoutMs) {
        String binaryPath = engineProperties.resolveBinaryPath();
        File binaryFile = new File(binaryPath);
        if (!binaryFile.exists() || !binaryFile.isFile()) {
            throw new EngineExecutionException("GreedyBreaker engine binary not found at: " + binaryPath, -1, "");
        }

        long actualTimeout = (timeoutMs > 0) ? timeoutMs : engineProperties.getDefaultTimeoutMs();
        long startTime = System.nanoTime();

        ProcessBuilder pb = new ProcessBuilder(binaryPath);
        pb.redirectErrorStream(false);
        if (binaryFile.getParentFile() != null) {
            pb.directory(binaryFile.getParentFile());
        }

        Process process = null;
        try {
            process = pb.start();
            CompletableFuture<String> stdoutFuture = drainStreamAsync(process.getInputStream());
            CompletableFuture<String> stderrFuture = drainStreamAsync(process.getErrorStream());

            try (OutputStream os = process.getOutputStream()) {
                objectMapper.writeValue(os, inputPayload);
                os.flush();
            }

            boolean finished = process.waitFor(actualTimeout, TimeUnit.MILLISECONDS);
            double elapsedMs = (System.nanoTime() - startTime) / 1_000_000.0;

            if (!finished) {
                log.warn("C++ Engine exceeded timeout of {} ms; terminating forcefully.", actualTimeout);
                process.destroyForcibly();
                return new RawProcessOutput(true, -1, "", stderrFuture.join(), elapsedMs);
            }

            return new RawProcessOutput(false, process.exitValue(), stdoutFuture.join(), stderrFuture.join(), elapsedMs);
        } catch (IOException e) {
            throw new EngineExecutionException("Failed to invoke C++ engine subprocess: " + e.getMessage(), e);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            if (process != null) process.destroyForcibly();
            throw new EngineExecutionException("Engine execution was interrupted.", e);
        } finally {
            if (process != null && process.isAlive()) {
                process.destroyForcibly();
            }
        }
    }

    private CompletableFuture<String> drainStreamAsync(InputStream is) {
        return CompletableFuture.supplyAsync(() -> {
            try (BufferedReader reader = new BufferedReader(new InputStreamReader(is, StandardCharsets.UTF_8))) {
                StringBuilder sb = new StringBuilder();
                String line;
                while ((line = reader.readLine()) != null) {
                    sb.append(line).append("\n");
                }
                return sb.toString();
            } catch (IOException e) {
                return "";
            }
        });
    }
}
