package com.greedybreaker.integration;

import static org.junit.jupiter.api.Assertions.*;

import com.fasterxml.jackson.databind.JsonNode;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.boot.test.web.client.TestRestTemplate;
import org.springframework.http.HttpEntity;
import org.springframework.http.HttpHeaders;
import org.springframework.http.HttpStatus;
import org.springframework.http.MediaType;
import org.springframework.http.ResponseEntity;

@SpringBootTest(webEnvironment = SpringBootTest.WebEnvironment.RANDOM_PORT)
class LabControllerTest {

    @Autowired
    private TestRestTemplate restTemplate;

    private HttpEntity<String> jsonEntity(String json) {
        HttpHeaders h = new HttpHeaders();
        h.setContentType(MediaType.APPLICATION_JSON);
        return new HttpEntity<>(json, h);
    }

    @Test
    @DisplayName("POST /api/v1/labs/ratio-hunt breaks density greedy and respects 2.0 bound on 1/2-approx")
    void testRatioHuntComparisons() {
        String plainReq = """
            {
              "problemType": "knapsack_01",
              "strategyId": "value_density_descending",
              "n": 4,
              "scaleBound": 80,
              "restarts": 6,
              "stepsPerRestart": 60,
              "seed": 42
            }
            """;
        ResponseEntity<JsonNode> plain = restTemplate.postForEntity(
            "/api/v1/labs/ratio-hunt",
            jsonEntity(plainReq),
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, plain.getStatusCode());
        assertNotNull(plain.getBody());
        assertTrue(plain.getBody().get("worst_ratio").asDouble() > 3.0);
        assertTrue(plain.getBody().get("trajectory").size() >= 1);

        String halfReq = """
            {
              "problemType": "knapsack_01",
              "strategyId": "density_or_best_item",
              "n": 4,
              "scaleBound": 80,
              "restarts": 6,
              "stepsPerRestart": 60,
              "seed": 42
            }
            """;
        ResponseEntity<JsonNode> half = restTemplate.postForEntity(
            "/api/v1/labs/ratio-hunt",
            jsonEntity(halfReq),
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, half.getStatusCode());
        assertNotNull(half.getBody());
        assertTrue(half.getBody().get("worst_ratio").asDouble() <= 2.0 + 1e-9);
        assertEquals(2.0, half.getBody().get("theoretical_bound_numeric").asDouble(), 1e-9);
    }

    @Test
    @DisplayName("POST /api/v1/labs/complexity returns empirical log-log slopes and doubling metrics")
    void testComplexityLab() {
        String req = """
            {
              "problemType": "knapsack_01",
              "sizes": [8, 16, 32, 64],
              "repeats": 5,
              "seed": 42
            }
            """;
        ResponseEntity<JsonNode> resp = restTemplate.postForEntity(
            "/api/v1/labs/complexity",
            jsonEntity(req),
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, resp.getStatusCode());
        JsonNode body = resp.getBody();
        assertNotNull(body);
        assertEquals(4, body.get("points").size());
        assertTrue(body.get("empirical_oracle_slope").asDouble() > 0.0);
        assertFalse(body.get("caveat").asText().isBlank());
    }
}
