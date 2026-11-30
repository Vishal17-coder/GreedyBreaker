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
}
