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
    @DisplayName("POST /api/v1/labs/complexity returns empirical slopes, IQR bounds, environment, and reproducible digest")
    void testComplexityLab() {
        String req = """
            {
              "problemType": "knapsack_01",
              "strategyId": "value_density_descending",
              "sizes": [8, 16, 32, 64],
              "warmupIterations": 2,
              "repeats": 5,
              "seed": 42,
              "timeoutMs": 10000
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
        assertEquals(2, body.get("warmup_iterations").asInt());
        assertEquals(64, body.get("config_digest").asText().length());
        assertTrue(body.get("empirical_oracle_slope").asDouble() > 0.0);
        assertFalse(body.get("caveat").asText().isBlank());
        assertTrue(body.get("methodology_warnings").size() >= 4);
        assertFalse(body.get("theoretical_model").get("is_asymptotic_proof").asBoolean());
        assertNotNull(body.get("runtime_environment").get("engine").get("compiler"));
        assertFalse(body.get("runtime_environment").get("backend").get("java_version").asText().isBlank());
        assertTrue(body.get("runtime_environment").get("backend").get("ipc_roundtrip_ms").asDouble() >= 0.0);
        JsonNode pt0 = body.get("points").get(0);
        assertTrue(pt0.get("greedy_q1_ns").asDouble() <= pt0.get("greedy_median_ns").asDouble());
        assertTrue(pt0.get("greedy_median_ns").asDouble() <= pt0.get("greedy_q3_ns").asDouble());
    }

    @Test
    @DisplayName("POST /api/v1/labs/complexity rejects insufficient repeats, malformed sizes, bad strategies, and timeouts")
    void testComplexityLabRejectsInvalidConfigsAndTimeouts() {
        // 1. Insufficient samples (< 3 repeats)
        String lowRepeats = """
            {"problemType": "knapsack_01", "sizes": [8, 16, 32, 64], "repeats": 2, "seed": 42}
            """;
        ResponseEntity<JsonNode> badRep = restTemplate.postForEntity("/api/v1/labs/complexity", jsonEntity(lowRepeats), JsonNode.class);
        assertEquals(HttpStatus.BAD_REQUEST, badRep.getStatusCode());

        // 2. Non-ascending / duplicate size progression
        String badProgression = """
            {"problemType": "knapsack_01", "sizes": [32, 16, 8], "repeats": 5, "seed": 42}
            """;
        ResponseEntity<JsonNode> badProgResp = restTemplate.postForEntity("/api/v1/labs/complexity", jsonEntity(badProgression), JsonNode.class);
        assertEquals(HttpStatus.BAD_REQUEST, badProgResp.getStatusCode());

        // 3. Unsupported strategy ID
        String badStrategy = """
            {"problemType": "knapsack_01", "strategyId": "nonexistent_rule", "sizes": [8, 16, 32, 64], "repeats": 5}
            """;
        ResponseEntity<JsonNode> badStratResp = restTemplate.postForEntity("/api/v1/labs/complexity", jsonEntity(badStrategy), JsonNode.class);
        assertEquals(HttpStatus.BAD_REQUEST, badStratResp.getStatusCode());

        // 4. Deterministic 1 ms timeout on O(3^N) Huffman ladder returns 408 Request Timeout
        String tinyTimeout = """
            {
              "problemType": "huffman_coding",
              "sizes": [4, 6, 8, 10, 12],
              "warmupIterations": 5,
              "repeats": 20,
              "seed": 42,
              "timeoutMs": 1
            }
            """;
        ResponseEntity<JsonNode> timeoutResp = restTemplate.postForEntity("/api/v1/labs/complexity", jsonEntity(tinyTimeout), JsonNode.class);
        assertEquals(HttpStatus.REQUEST_TIMEOUT, timeoutResp.getStatusCode());
    }
}
