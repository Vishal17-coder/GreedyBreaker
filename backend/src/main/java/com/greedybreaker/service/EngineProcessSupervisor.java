package com.greedybreaker.service;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.config.EngineProperties;
import com.greedybreaker.dto.engine.EngineOutputDTO;
import com.greedybreaker.dto.engine.EngineSearchConfigDTO;
import com.greedybreaker.exception.EngineExecutionException;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.http.HttpStatus;
import org.springframework.stereotype.Service;
import org.springframework.web.server.ResponseStatusException;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Semaphore;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

@Service
public class EngineProcessSupervisor {

    private static final Logger log = LoggerFactory.getLogger(EngineProcessSupervisor.class);

    private static final int MAX_STDOUT_BYTES = 16 * 1024 * 1024; // 16 MiB cap
    private static final int MAX_STDERR_BYTES = 256 * 1024;       // 256 KiB cap
    private static final Set<String> SAFE_CHILD_ENV_KEYS = Set.of(
            "PATH", "LANG", "LC_ALL", "TZ",
            "SYSTEMROOT", "WINDIR", "COMSPEC", "TEMP", "TMP", "TMPDIR", "HOME"
    );

    private final EngineProperties engineProperties;
    private final ObjectMapper objectMapper;
    private final Semaphore concurrencyLimiter =
            new Semaphore(Math.max(8, Runtime.getRuntime().availableProcessors() * 2), true);
    private final ExecutorService streamExecutor = Executors.newVirtualThreadPerTaskExecutor();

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
            log.error("C++ Engine exited with non-zero code {}. Stderr (truncated): {}",
                    raw.exitCode(), sanitizeLogText(raw.stderr(), 512));
            return new ProcessExecutionResult(false, raw.exitCode(), null, raw.stdout(), raw.stderr(), raw.elapsedMs());
        }
        try {
            EngineOutputDTO outputDTO = objectMapper.readValue(raw.stdout(), EngineOutputDTO.class);
            return new ProcessExecutionResult(false, 0, outputDTO, raw.stdout(), raw.stderr(), raw.elapsedMs());
        } catch (IOException e) {
            throw new EngineExecutionException("Failed to parse engine search JSON response.", e);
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
            if (isTimeoutError(raw.stderr())) {
                String msg = extractStructuredError(raw.stderr(), "Engine command timed out.");
                throw new ResponseStatusException(HttpStatus.REQUEST_TIMEOUT, msg);
            }
            String message = extractStructuredError(raw.stderr(), "Engine command failed with exit code " + raw.exitCode());
            throw new IllegalArgumentException(message);
        }
        try {
            return objectMapper.readTree(raw.stdout());
        } catch (IOException e) {
            throw new EngineExecutionException("Failed to parse command response JSON.", -2, raw.stderr());
        }
    }

    private boolean isTimeoutError(String stderr) {
        if (stderr == null || stderr.isBlank()) return false;
        try {
            JsonNode err = objectMapper.readTree(stderr);
            return "TIMED_OUT".equals(err.path("error_code").asText(""));
        } catch (Exception ignored) {
            return false;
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

    private static String sanitizeLogText(String text, int maxChars) {
        if (text == null) return "";
        String clean = text.replaceAll("[\\r\\n]+", " ").trim();
        return clean.length() > maxChars ? clean.substring(0, maxChars) + "..." : clean;
    }

    private RawProcessOutput runSubprocess(Object inputPayload, long timeoutMs) {
        String binaryPath = engineProperties.resolveBinaryPath();
        File binaryFile = new File(binaryPath);
        if (!binaryFile.exists() || !binaryFile.isFile() || !binaryFile.canExecute()) {
            log.error("GreedyBreaker engine binary missing or non-executable at resolved path: {}", binaryPath);
            throw new EngineExecutionException("Algorithmic engine executable is unavailable.", -2, "");
        }

        boolean acquired = false;
        try {
            acquired = concurrencyLimiter.tryAcquire(5, TimeUnit.SECONDS);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            throw new EngineExecutionException("Interrupted waiting for engine execution slot.", -2, "");
        }
        if (!acquired) {
            throw new ResponseStatusException(HttpStatus.SERVICE_UNAVAILABLE, "Engine worker pool is busy; please retry shortly.");
        }

        long actualTimeout = (timeoutMs > 0) ? timeoutMs : engineProperties.getDefaultTimeoutMs();
        long startTime = System.nanoTime();

        ProcessBuilder pb = new ProcessBuilder(binaryPath);
        pb.redirectErrorStream(false);
        if (binaryFile.getParentFile() != null) {
            pb.directory(binaryFile.getParentFile());
        }
        // Strip secrets (e.g., GEMINI_API_KEY, POSTGRES_PASSWORD) from child process env
        sanitizeEnvironment(pb.environment());

        Process process = null;
        try {
            process = pb.start();
            CompletableFuture<String> stdoutFuture = drainStreamAsync(process.getInputStream(), MAX_STDOUT_BYTES);
            CompletableFuture<String> stderrFuture = drainStreamAsync(process.getErrorStream(), MAX_STDERR_BYTES);

            try (OutputStream os = process.getOutputStream()) {
                objectMapper.writeValue(os, inputPayload);
                os.flush();
            }

            boolean finished = process.waitFor(actualTimeout, TimeUnit.MILLISECONDS);
            double elapsedMs = (System.nanoTime() - startTime) / 1_000_000.0;

            if (!finished) {
                log.warn("C++ Engine exceeded timeout of {} ms; terminating process tree forcefully.", actualTimeout);
                terminateProcessTree(process);
                String partialErr = awaitStreamQuietly(stderrFuture, 500);
                stdoutFuture.cancel(true);
                return new RawProcessOutput(true, -1, "", partialErr, elapsedMs);
            }

            String stdout = awaitStreamQuietly(stdoutFuture, 2000);
            String stderr = awaitStreamQuietly(stderrFuture, 1000);
            return new RawProcessOutput(false, process.exitValue(), stdout, stderr, elapsedMs);
        } catch (IOException e) {
            log.error("Failed to invoke C++ engine subprocess", e);
            throw new EngineExecutionException("Failed to invoke C++ engine subprocess.", -2, "");
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            if (process != null) {
                terminateProcessTree(process);
            }
            throw new EngineExecutionException("Engine execution was interrupted.", -2, "");
        } finally {
            if (process != null && process.isAlive()) {
                terminateProcessTree(process);
            }
            concurrencyLimiter.release();
        }
    }

    public static void sanitizeEnvironment(Map<String, String> env) {
        List<String> keysToRemove = env.keySet().stream()
                .filter(k -> !SAFE_CHILD_ENV_KEYS.contains(k.toUpperCase(java.util.Locale.ROOT)))
                .toList();
        keysToRemove.forEach(env::remove);
    }

    private static void terminateProcessTree(Process process) {
        try {
            process.descendants().forEach(ProcessHandle::destroyForcibly);
        } catch (Exception ignored) {
        }
        process.destroyForcibly();
        try {
            process.waitFor(2, TimeUnit.SECONDS);
        } catch (InterruptedException ie) {
            Thread.currentThread().interrupt();
        }
    }

    private static String awaitStreamQuietly(CompletableFuture<String> future, long timeoutMs) {
        try {
            return future.get(timeoutMs, TimeUnit.MILLISECONDS);
        } catch (TimeoutException te) {
            future.cancel(true);
            return "";
        } catch (Exception e) {
            return "";
        }
    }

    private CompletableFuture<String> drainStreamAsync(InputStream is, int maxBytes) {
        return CompletableFuture.supplyAsync(() -> {
            ByteArrayOutputStream buffer = new ByteArrayOutputStream(1024);
            byte[] chunk = new byte[4096];
            int total = 0;
            boolean truncated = false;
            try (InputStream in = is) {
                int read;
                while ((read = in.read(chunk)) != -1) {
                    int remaining = maxBytes - total;
                    if (remaining > 0) {
                        int toWrite = Math.min(read, remaining);
                        buffer.write(chunk, 0, toWrite);
                        total += toWrite;
                        if (toWrite < read) {
                            truncated = true;
                        }
                    } else {
                        truncated = true;
                    }
                }
            } catch (IOException ignored) {
                // Preserve any diagnostic bytes already read before stream closed/failed
            }
            String text = buffer.toString(StandardCharsets.UTF_8);
            return truncated ? (text + "\n[output truncated]") : text;
        }, streamExecutor);
    }
}
