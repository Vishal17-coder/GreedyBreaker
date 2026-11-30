package com.greedybreaker.integration;

import static org.junit.jupiter.api.Assertions.*;

import com.fasterxml.jackson.databind.JsonNode;
import java.util.HashMap;
import java.util.Map;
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
class AtmAndCurrencyControllerTest {

    @Autowired
    private TestRestTemplate restTemplate;

    private HttpEntity<String> jsonEntity(String json) {
        HttpHeaders h = new HttpHeaders();
        h.setContentType(MediaType.APPLICATION_JSON);
        return new HttpEntity<>(json, h);
    }

    @Test
    @DisplayName("GET /api/v1/currencies/audit verifies all 7 reference currencies with provenance")
    void currencyAuditVerifiesCatalogWithProvenance() {
        ResponseEntity<JsonNode> resp = restTemplate.getForEntity("/api/v1/currencies/audit", JsonNode.class);
        assertEquals(HttpStatus.OK, resp.getStatusCode());
        JsonNode body = resp.getBody();
        assertNotNull(body);
        assertEquals(7, body.get("audited_count").asInt());

        Map<String, JsonNode> byCode = new HashMap<>();
        for (JsonNode entry : body.get("currencies")) {
            assertTrue(entry.get("needs_verification").asBoolean());
            assertFalse(entry.get("source").asText().isBlank());
            byCode.put(entry.get("code").asText(), entry);
        }

        assertEquals("CANONICAL", byCode.get("USD").get("verdict").asText());
        assertEquals("CANONICAL", byCode.get("EUR").get("verdict").asText());
        assertEquals("CANONICAL", byCode.get("INR").get("verdict").asText());
        assertEquals("CANONICAL", byCode.get("GBP").get("verdict").asText());
        assertEquals("CANONICAL", byCode.get("JPY").get("verdict").asText());
        assertEquals("NON_CANONICAL", byCode.get("GBP_PRE_1971").get("verdict").asText());
        assertEquals(48, byCode.get("GBP_PRE_1971").get("smallest_counterexample").asInt());
        assertEquals("NON_CANONICAL", byCode.get("SYNTH_134").get("verdict").asText());
        assertEquals(6, byCode.get("SYNTH_134").get("smallest_counterexample").asInt());
    }

    @Test
    @DisplayName("POST /api/v1/currencies/repair adds denomination 2 to make {1,3,4} canonical")
    void repairCurrencyAddsTwo() {
        ResponseEntity<JsonNode> resp = restTemplate.postForEntity(
            "/api/v1/currencies/repair",
            jsonEntity("{\"denominations\":[1,3,4]}"),
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, resp.getStatusCode());
        JsonNode body = resp.getBody();
        assertNotNull(body);
        assertEquals("REPAIRED", body.get("status").asText());
        assertEquals(2, body.get("added_denomination").asInt());
        assertEquals(2, body.get("repaired_denominations").get(1).asInt());
    }

    @Test
    @DisplayName("POST /api/v1/atm/audit flags 500x1, 200x3, 100x0 @ 600 and validates bounds")
    void atmAuditDetectsClassicFailureAndRejectsMismatchedSizes() {
        String payload = """
            {
              "denominations": [500, 200, 100],
              "counts": [1, 3, 0],
              "minAmount": 600,
              "maxAmount": 600,
              "step": 100,
              "seed": 42,
              "mcTrials": 20
            }
            """;

        ResponseEntity<JsonNode> resp = restTemplate.postForEntity(
            "/api/v1/atm/audit",
            jsonEntity(payload),
            JsonNode.class
        );
        assertEquals(HttpStatus.OK, resp.getStatusCode());
        JsonNode body = resp.getBody();
        assertNotNull(body);
        assertEquals(1, body.get("greedy_fail_optimal_ok_count").asInt());
        assertEquals("GREEDY_FAILS_OPTIMAL_EXISTS", body.get("outcomes").get(0).get("outcome").asText());
        assertEquals(3, body.get("outcomes").get(0).get("optimal_notes").asInt());
        assertTrue(body.get("monte_carlo").size() >= 1);

        String badPayload = """
            {
              "denominations": [500, 200],
              "counts": [1],
              "minAmount": 100,
              "maxAmount": 500,
              "step": 100
            }
            """;
        ResponseEntity<JsonNode> badResp = restTemplate.postForEntity(
            "/api/v1/atm/audit",
            jsonEntity(badPayload),
            JsonNode.class
        );
        assertEquals(HttpStatus.BAD_REQUEST, badResp.getStatusCode());
    }
}
