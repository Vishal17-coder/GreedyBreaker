package com.greedybreaker.config;

import org.springframework.boot.context.properties.ConfigurationProperties;
import org.springframework.context.annotation.Configuration;

import java.io.File;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

@Configuration
@ConfigurationProperties(prefix = "greedybreaker.engine")
public class EngineProperties {

    /**
     * Explicit path to the C++ greedybreaker_cli binary (or empty for OS-aware auto-resolution).
     * Can be set via GREEDYBREAKER_ENGINE_PATH or greedybreaker.engine.binary-path.
     */
    private String binaryPath = "";

    /**
     * Default execution timeout in milliseconds.
     */
    private long defaultTimeoutMs = 5000L;

    /**
     * Hard ceiling on candidates evaluated per experiment.
     */
    private long maxCandidatesLimit = 100000L;

    /**
     * Hard ceiling on execution duration per experiment in ms.
     */
    private long maxDurationLimitMs = 30000L;

    public EngineProperties() {}

    public String getBinaryPath() { return binaryPath; }
    public void setBinaryPath(String binaryPath) { this.binaryPath = binaryPath; }

    public long getDefaultTimeoutMs() { return defaultTimeoutMs; }
    public void setDefaultTimeoutMs(long defaultTimeoutMs) { this.defaultTimeoutMs = defaultTimeoutMs; }

    public long getMaxCandidatesLimit() { return maxCandidatesLimit; }
    public void setMaxCandidatesLimit(long maxCandidatesLimit) { this.maxCandidatesLimit = maxCandidatesLimit; }

    public long getMaxDurationLimitMs() { return maxDurationLimitMs; }
    public void setMaxDurationLimitMs(long maxDurationLimitMs) { this.maxDurationLimitMs = maxDurationLimitMs; }

    /**
     * Resolves the executable path from explicit configuration/environment or OS-aware default paths.
     */
    public String resolveBinaryPath() {
        String configured = binaryPath;
        if (configured == null || configured.isBlank()) {
            configured = System.getenv("GREEDYBREAKER_ENGINE_PATH");
        }
        if (configured != null && !configured.isBlank()) {
            File explicit = new File(configured.trim());
            return explicit.exists() ? explicit.getAbsolutePath() : configured.trim();
        }

        boolean isWindows = System.getProperty("os.name", "")
                .toLowerCase(Locale.ROOT)
                .contains("win");
        String binName = isWindows ? "greedybreaker_cli.exe" : "greedybreaker_cli";

        List<String> candidates = new ArrayList<>();
        if (!isWindows) {
            candidates.add("../engine/build-linux/bin/" + binName);
            candidates.add("engine/build-linux/bin/" + binName);
        }
        candidates.add("../engine/build/bin/" + binName);
        candidates.add("engine/build/bin/" + binName);
        if (!isWindows) {
            candidates.add("/app/bin/" + binName);
        }

        for (String candidate : candidates) {
            File f = new File(candidate);
            if (f.exists() && f.isFile()) {
                return f.getAbsolutePath();
            }
        }
        return "../engine/build/bin/" + binName;
    }
}
