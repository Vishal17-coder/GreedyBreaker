package com.greedybreaker.unit;

import com.greedybreaker.config.EngineProperties;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.nio.file.Files;
import java.nio.file.Path;

import static org.junit.jupiter.api.Assertions.*;

class EnginePropertiesTest {

    @Test
    @DisplayName("Explicit binaryPath resolves when present")
    void testExplicitBinaryPath(@TempDir Path tempDir) throws Exception {
        Path fakeBin = tempDir.resolve("custom_cli");
        Files.writeString(fakeBin, "stub");

        EngineProperties props = new EngineProperties();
        props.setBinaryPath(fakeBin.toString());

        assertEquals(fakeBin.toAbsolutePath().toString(), props.resolveBinaryPath());
    }

    @Test
    @DisplayName("Default binary resolution uses OS-appropriate binary name")
    void testOsAwareDefaultBinaryName() {
        String originalOs = System.getProperty("os.name");
        try {
            EngineProperties props = new EngineProperties();
            props.setBinaryPath("");
            System.setProperty("os.name", "Linux");
            String resolved = props.resolveBinaryPath();
            assertFalse(resolved.endsWith(".exe"), "Linux default must not force .exe: " + resolved);
            assertTrue(resolved.endsWith("greedybreaker_cli"));
        } finally {
            if (originalOs != null) {
                System.setProperty("os.name", originalOs);
            }
        }
    }

    @Test
    @DisplayName("EngineProcessSupervisor strips sensitive env vars and does not leak missing binary paths")
    void testSupervisorEnvSanitizationAndSafeError(@TempDir Path tempDir) {
        java.util.Map<String, String> env = new java.util.HashMap<>();
        env.put("PATH", "/usr/bin");
        env.put("LANG", "C.UTF-8");
        env.put("GEMINI_API_KEY", "secret-key");
        env.put("POSTGRES_PASSWORD", "secret-db");

        com.greedybreaker.service.EngineProcessSupervisor.sanitizeEnvironment(env);
        assertEquals("/usr/bin", env.get("PATH"));
        assertFalse(env.containsKey("GEMINI_API_KEY"));
        assertFalse(env.containsKey("POSTGRES_PASSWORD"));

        EngineProperties props = new EngineProperties();
        String missingPath = tempDir.resolve("missing_secret_dir_cli").toString();
        props.setBinaryPath(missingPath);
        com.greedybreaker.service.EngineProcessSupervisor sup =
                new com.greedybreaker.service.EngineProcessSupervisor(props, new com.fasterxml.jackson.databind.ObjectMapper());
        var ex = assertThrows(com.greedybreaker.exception.EngineExecutionException.class,
                () -> sup.executeCommand(java.util.Map.of("command", "certify_coin"), 1000L));
        assertFalse(ex.getMessage().contains("missing_secret_dir_cli"));
    }
}
