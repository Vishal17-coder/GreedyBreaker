package com.greedybreaker.integration;

import com.fasterxml.jackson.databind.JsonNode;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.boot.test.web.client.TestRestTemplate;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;

import static org.junit.jupiter.api.Assertions.*;

@SpringBootTest(webEnvironment = SpringBootTest.WebEnvironment.RANDOM_PORT)
class HealthControllerTest {

    @Autowired
    private TestRestTemplate restTemplate;

    @Test
    @DisplayName("Health endpoint reports engine and DB readiness cleanly")
    void testHealthEndpoint() {
        ResponseEntity<JsonNode> res = restTemplate.getForEntity("/api/v1/health", JsonNode.class);
        assertEquals(HttpStatus.OK, res.getStatusCode());
        assertNotNull(res.getBody());
        assertEquals("UP", res.getBody().get("status").asText());
        assertEquals("UP", res.getBody().get("engine").asText());
        assertEquals("UP", res.getBody().get("database").asText());
    }
}
