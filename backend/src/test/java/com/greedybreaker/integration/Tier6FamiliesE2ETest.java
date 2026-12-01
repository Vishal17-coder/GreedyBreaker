package com.greedybreaker.integration;

import static org.junit.jupiter.api.Assertions.*;

import com.fasterxml.jackson.databind.JsonNode;
import com.greedybreaker.dto.response.CounterexampleDTO;
import com.greedybreaker.dto.response.ExecutionStatusDTO;
import com.greedybreaker.dto.response.ForensicReportDTO;
import com.greedybreaker.model.enums.ExperimentStatus;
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
class Tier6FamiliesE2ETest {

    @Autowired
    private TestRestTemplate restTemplate;

    private HttpEntity<String> jsonEntity(String json) {
        HttpHeaders h = new HttpHeaders();
        h.setContentType(MediaType.APPLICATION_JSON);
        return new HttpEntity<>(json, h);
    }

    @Test
    @DisplayName("GET /api/v1/problems exposes 7 families including set_cover and bin_packing")
    void problemRegistryIncludesSetCoverAndBinPacking() {
        ResponseEntity<JsonNode> resp = restTemplate.getForEntity("/api/v1/problems", JsonNode.class);
        assertEquals(HttpStatus.OK, resp.getStatusCode());
        JsonNode body = resp.getBody();
        assertNotNull(body);
        assertEquals(7, body.size());
    }

    @Test
    @DisplayName("E2E Set Cover guided experiment discovers and minimizes Chvatal counterexample")
    void setCoverE2EDiscoveryAndForensics() {
        String createPayload = """
            {
              "name": "Tier6 Set Cover Test",
              "description": "Find set_cover counterexample",
              "problem_type": "set_cover",
              "strategy_id": "max_newly_covered",
              "oracle_id": "subset_dp_exact",
              "mode": "ANY",
              "strategy": "GUIDED",
              "random_seed": 42,
              "max_candidates": 50,
              "max_time_ms": 5000,
              "search_space": {
                "universe_size": { "min": 5, "max": 7 },
                "subset_count": { "min": 3, "max": 5 },
                "subset_size_range": { "min": 2, "max": 4 }
              }
            }
            """;

        ResponseEntity<JsonNode> created = restTemplate.postForEntity(
            "/api/v1/experiments",
            jsonEntity(createPayload),
            JsonNode.class
        );
        assertEquals(HttpStatus.CREATED, created.getStatusCode());
        String expId = created.getBody().get("id").asText();

        ResponseEntity<JsonNode> validated = restTemplate.postForEntity(
            "/api/v1/experiments/" + expId + "/validate",
            null,
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, validated.getStatusCode());

        ResponseEntity<JsonNode> runResp = restTemplate.postForEntity(
            "/api/v1/experiments/" + expId + "/run",
            null,
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, runResp.getStatusCode());

        ResponseEntity<ExecutionStatusDTO> statusResp = restTemplate.getForEntity(
            "/api/v1/experiments/" + expId + "/status", ExecutionStatusDTO.class);
        assertEquals(HttpStatus.OK, statusResp.getStatusCode());
        assertEquals(ExperimentStatus.COMPLETED, statusResp.getBody().getStatus());
        assertEquals(1, statusResp.getBody().getCounterexamplesFound());

        ResponseEntity<CounterexampleDTO> ceResp = restTemplate.getForEntity(
            "/api/v1/experiments/" + expId + "/counterexamples", CounterexampleDTO.class);
        assertEquals(HttpStatus.OK, ceResp.getStatusCode());
        assertTrue(ceResp.getBody().isHasCounterexample());
        assertEquals(3.0, ceResp.getBody().getFinalVerification().getGreedyValue(), 1e-6);
        assertEquals(2.0, ceResp.getBody().getFinalVerification().getOptimalValue(), 1e-6);

        ResponseEntity<ForensicReportDTO> frResp = restTemplate.getForEntity(
            "/api/v1/experiments/" + expId + "/forensics", ForensicReportDTO.class);
        assertEquals(HttpStatus.OK, frResp.getStatusCode());
        assertEquals("set_cover", frResp.getBody().getProblemType());
        assertTrue(frResp.getBody().getDivergenceStepIndex() >= 0);
    }

    @Test
    @DisplayName("E2E Bin Packing guided experiment discovers FFD counterexample")
    void binPackingE2EDiscoveryAndForensics() {
        String createPayload = """
            {
              "name": "Tier6 Bin Packing FFD Test",
              "description": "Find bin_packing counterexample",
              "problem_type": "bin_packing",
              "strategy_id": "first_fit_decreasing",
              "oracle_id": "held_karp_exact",
              "mode": "ANY",
              "strategy": "GUIDED",
              "random_seed": 42,
              "max_candidates": 50,
              "max_time_ms": 5000,
              "search_space": {
                "item_count": { "min": 5, "max": 7 },
                "size_range": { "min": 2, "max": 6 },
                "capacity_range": { "min": 9, "max": 11 }
              }
            }
            """;

        ResponseEntity<JsonNode> created = restTemplate.postForEntity(
            "/api/v1/experiments",
            jsonEntity(createPayload),
            JsonNode.class
        );
        assertEquals(HttpStatus.CREATED, created.getStatusCode());
        String expId = created.getBody().get("id").asText();

        ResponseEntity<JsonNode> validated = restTemplate.postForEntity(
            "/api/v1/experiments/" + expId + "/validate",
            null,
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, validated.getStatusCode());

        ResponseEntity<JsonNode> runResp = restTemplate.postForEntity(
            "/api/v1/experiments/" + expId + "/run",
            null,
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, runResp.getStatusCode());

        ResponseEntity<ExecutionStatusDTO> statusResp = restTemplate.getForEntity(
            "/api/v1/experiments/" + expId + "/status", ExecutionStatusDTO.class);
        assertEquals(HttpStatus.OK, statusResp.getStatusCode());
        assertEquals(ExperimentStatus.COMPLETED, statusResp.getBody().getStatus());
        assertEquals(1, statusResp.getBody().getCounterexamplesFound());

        ResponseEntity<CounterexampleDTO> ceResp = restTemplate.getForEntity(
            "/api/v1/experiments/" + expId + "/counterexamples", CounterexampleDTO.class);
        assertEquals(HttpStatus.OK, ceResp.getStatusCode());
        assertTrue(ceResp.getBody().isHasCounterexample());
        assertEquals(3.0, ceResp.getBody().getFinalVerification().getGreedyValue(), 1e-6);
        assertEquals(2.0, ceResp.getBody().getFinalVerification().getOptimalValue(), 1e-6);

        ResponseEntity<ForensicReportDTO> frResp = restTemplate.getForEntity(
            "/api/v1/experiments/" + expId + "/forensics", ForensicReportDTO.class);
        assertEquals(HttpStatus.OK, frResp.getStatusCode());
        assertEquals("bin_packing", frResp.getBody().getProblemType());
        assertTrue(frResp.getBody().getDivergenceStepIndex() >= 0);
    }
}
