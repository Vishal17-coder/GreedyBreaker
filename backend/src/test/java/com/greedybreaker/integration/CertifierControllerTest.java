package com.greedybreaker.integration;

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

import static org.junit.jupiter.api.Assertions.*;

@SpringBootTest(webEnvironment = SpringBootTest.WebEnvironment.RANDOM_PORT)
class CertifierControllerTest {

    @Autowired
    private TestRestTemplate restTemplate;

    private HttpEntity<String> jsonEntity(String json) {
        HttpHeaders h = new HttpHeaders();
        h.setContentType(MediaType.APPLICATION_JSON);
        return new HttpEntity<>(json, h);
    }

    @Test
    @DisplayName("POST /api/v1/certify/coin-system certifies {1,3,4} NON_CANONICAL and {1,5,10,25} CANONICAL")
    void testCoinSystemCertifier() {
        ResponseEntity<JsonNode> nonCan = restTemplate.postForEntity(
                "/api/v1/certify/coin-system",
                jsonEntity("{\"denominations\":[1,3,4]}"),
                JsonNode.class);
        assertEquals(HttpStatus.OK, nonCan.getStatusCode());
        assertNotNull(nonCan.getBody());
        assertEquals("NON_CANONICAL", nonCan.getBody().get("verdict").asText());
        assertEquals(6, nonCan.getBody().get("smallest_counterexample").asInt());
        assertEquals(7, nonCan.getBody().get("kozen_zaks_bound").asInt());

        ResponseEntity<JsonNode> can = restTemplate.postForEntity(
                "/api/v1/certify/coin-system",
                jsonEntity("{\"denominations\":[1,5,10,25]}"),
                JsonNode.class);
        assertEquals(HttpStatus.OK, can.getStatusCode());
        assertEquals("CANONICAL", can.getBody().get("verdict").asText());

        // Missing coin 1 -> 400 Bad Request
        ResponseEntity<JsonNode> invalid = restTemplate.postForEntity(
                "/api/v1/certify/coin-system",
                jsonEntity("{\"denominations\":[2,5,10]}"),
                JsonNode.class);
        assertEquals(HttpStatus.BAD_REQUEST, invalid.getStatusCode());
    }

    @Test
    @DisplayName("POST /api/v1/certify/matroid certifies presets and returns constructive witness on path3_matchings")
    void testMatroidCertifier() {
        ResponseEntity<JsonNode> k4 = restTemplate.postForEntity(
                "/api/v1/certify/matroid",
                jsonEntity("{\"preset\":\"graphic_k4\",\"seed\":42}"),
                JsonNode.class);
        assertEquals(HttpStatus.OK, k4.getStatusCode());
        assertEquals("MATROID", k4.getBody().get("verdict").asText());
        assertTrue(k4.getBody().get("all_trials_matched").asBoolean());

        ResponseEntity<JsonNode> path3 = restTemplate.postForEntity(
                "/api/v1/certify/matroid",
                jsonEntity("{\"preset\":\"path3_matchings\"}"),
                JsonNode.class);
        assertEquals(HttpStatus.OK, path3.getStatusCode());
        JsonNode body = path3.getBody();
        assertNotNull(body);
        assertEquals("NOT_MATROID", body.get("verdict").asText());
        assertEquals("EXCHANGE", body.get("axiom_violated").asText());
        assertEquals(3, body.get("greedy_result").get("value").asInt());
        assertEquals(4, body.get("optimal_result").get("value").asInt());

        // Bound n=13 rejected cleanly
        ResponseEntity<JsonNode> tooBig = restTemplate.postForEntity(
                "/api/v1/certify/matroid",
                jsonEntity("{\"ground_set_size\":13,\"independent_sets\":[[]]}"),
                JsonNode.class);
        assertEquals(HttpStatus.BAD_REQUEST, tooBig.getStatusCode());
    }
}
