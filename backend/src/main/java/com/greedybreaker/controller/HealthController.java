package com.greedybreaker.controller;

import com.greedybreaker.config.EngineProperties;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.jdbc.core.JdbcTemplate;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.RestController;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.LinkedHashMap;
import java.util.Map;

@RestController
public class HealthController {

    private final EngineProperties engineProperties;
    private final JdbcTemplate jdbcTemplate;

    public HealthController(EngineProperties engineProperties, JdbcTemplate jdbcTemplate) {
        this.engineProperties = engineProperties;
        this.jdbcTemplate = jdbcTemplate;
    }

    @GetMapping({"/api/v1/health", "/health"})
    public ResponseEntity<Map<String, Object>> health() {
        boolean engineReady = false;
        try {
            String resolved = engineProperties.resolveBinaryPath();
            if (resolved != null && !resolved.isBlank()) {
                Path p = Path.of(resolved);
                engineReady = Files.isRegularFile(p) && Files.isExecutable(p);
            }
        } catch (Exception ignored) {
            engineReady = false;
        }

        boolean dbReady = false;
        try {
            Integer one = jdbcTemplate.queryForObject("SELECT 1", Integer.class);
            dbReady = Integer.valueOf(1).equals(one);
        } catch (Exception ignored) {
            dbReady = false;
        }

        boolean healthy = engineReady && dbReady;
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("status", healthy ? "UP" : "DOWN");
        body.put("engine", engineReady ? "UP" : "DOWN");
        body.put("database", dbReady ? "UP" : "DOWN");
        return ResponseEntity.status(healthy ? HttpStatus.OK : HttpStatus.SERVICE_UNAVAILABLE).body(body);
    }
}
