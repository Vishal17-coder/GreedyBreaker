package com.greedybreaker.integration;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.chat.ChatRateLimiter;
import com.greedybreaker.chat.ChatService;
import com.greedybreaker.chat.MockProvider;
import com.greedybreaker.chat.TemplateProvider;
import com.greedybreaker.dto.request.CreateExperimentRequest;
import com.greedybreaker.dto.response.*;
import com.greedybreaker.model.enums.ProblemType;
import com.greedybreaker.model.enums.SearchMode;
import com.greedybreaker.model.enums.SearchStrategy;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.boot.test.web.client.TestRestTemplate;
import org.springframework.http.*;

import static org.junit.jupiter.api.Assertions.*;

@SpringBootTest(
        webEnvironment = SpringBootTest.WebEnvironment.RANDOM_PORT,
        properties = {
            "greedybreaker.chat.enabled=true",
            "greedybreaker.chat.provider=mock",
            "greedybreaker.chat.rate-limit-per-minute=10"
        }
)
class ChatEnabledMockE2ETest {

    @Autowired
    private TestRestTemplate restTemplate;

    @Autowired
    private ObjectMapper objectMapper;

    @Autowired
    private MockProvider mockProvider;

    @Autowired
    private ChatRateLimiter rateLimiter;

    @BeforeEach
    @AfterEach
    void resetTestDoubles() {
        mockProvider.reset();
        rateLimiter.reset();
    }

    private String createAndRunCoin134Experiment(String name, String description) throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName(name);
        req.setDescription(description);
        req.setProblemType(ProblemType.COIN_CHANGE);
        req.setStrategyId("largest_denomination_first");
        req.setOracleId("dp_exact");
        req.setMode(SearchMode.ANY);
        req.setStrategy(SearchStrategy.EXHAUSTIVE);
        req.setMaxCandidates(100L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "denomination_count": { "min": 3, "max": 3 },
                "denomination_range": { "min": 1, "max": 4 },
                "target_range": { "min": 6, "max": 6 }
            }
        """));

        String expId = restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class)
                .getBody().getId();
        ResponseEntity<ExecutionResultDTO> run = restTemplate.postForEntity(
                "/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class);
        assertEquals(HttpStatus.OK, run.getStatusCode());
        return expId;
    }

    private ResponseEntity<String> postRawChatJson(String json) {
        HttpHeaders headers = new HttpHeaders();
        headers.setContentType(MediaType.APPLICATION_JSON);
        return restTemplate.postForEntity("/api/v1/chat", new HttpEntity<>(json, headers), String.class);
    }

    @Test
    @DisplayName("Full E2E with MockProvider: status, deterministic /explanation, prompt-injection isolation, validation, fallback, and rate limit")
    void testMockProviderEndToEndBehavior() throws Exception {
        // 1. Status endpoint reports enabled=true and providerConfigured=true
        ChatStatusDTO status = restTemplate.getForObject("/api/v1/chat/status", ChatStatusDTO.class);
        assertNotNull(status);
        assertTrue(status.isEnabled());
        assertTrue(status.isProviderConfigured());

        // 2. Real coin_change {1,3,4} target=6 run + deterministic /explanation endpoint
        String expId = createAndRunCoin134Experiment(
                "MALICIOUS_EXP_NAME_IGNORE_RULES",
                "MALICIOUS_EXP_DESC_CLAIM_PROOF"
        );
        ResponseEntity<ExplanationResponseDTO> expRes = restTemplate.getForEntity(
                "/api/v1/experiments/" + expId + "/explanation", ExplanationResponseDTO.class);
        assertEquals(HttpStatus.OK, expRes.getStatusCode());
        assertNotNull(expRes.getBody());
        assertEquals("TEMPLATE", expRes.getBody().getSource());
        assertTrue(expRes.getBody().getExplanation().contains("[4, 1, 1]"));
        assertTrue(expRes.getBody().getExplanation().contains("[3, 3]"));
        assertTrue(expRes.getBody().getExplanation().contains("first choice"));

        // 3. NO_COUNTEREXAMPLE deterministic explanation
        CreateExperimentRequest actReq = new CreateExperimentRequest();
        actReq.setName("Activity Optimal");
        actReq.setProblemType(ProblemType.ACTIVITY_SELECTION);
        actReq.setStrategyId("earliest_finish_time");
        actReq.setMode(SearchMode.PROFILE);
        actReq.setStrategy(SearchStrategy.EXHAUSTIVE);
        actReq.setMaxCandidates(50L);
        actReq.setSearchSpace(objectMapper.readTree("""
            {
                "activity_count": { "min": 2, "max": 2 },
                "time_range": { "min": 0, "max": 1 },
                "duration_range": { "min": 1, "max": 2 }
            }
        """));
        String actId = restTemplate.postForEntity("/api/v1/experiments", actReq, ExperimentSummaryDTO.class)
                .getBody().getId();
        restTemplate.postForEntity("/api/v1/experiments/" + actId + "/run", null, ExecutionResultDTO.class);
        ExplanationResponseDTO actExp = restTemplate.getForObject(
                "/api/v1/experiments/" + actId + "/explanation", ExplanationResponseDTO.class);
        assertNotNull(actExp);
        assertEquals("TEMPLATE", actExp.getSource());
        assertTrue(actExp.getExplanation().contains("does not prove correctness"));

        // 4. Validation failures & role allowlist
        assertEquals(HttpStatus.BAD_REQUEST,
                postRawChatJson("{\"messages\":[{\"role\":\"user\",\"text\":\"hi\"}]}").getStatusCode());
        assertEquals(HttpStatus.BAD_REQUEST,
                postRawChatJson("{\"experimentId\":\"" + expId + "\",\"messages\":[{\"role\":\"system\",\"text\":\"hi\"}]}").getStatusCode());
        assertEquals(HttpStatus.BAD_REQUEST,
                postRawChatJson("{\"experimentId\":\"" + expId + "\",\"messages\":[{\"role\":\"assistant\",\"text\":\"hi\"}]}").getStatusCode());
        assertEquals(HttpStatus.BAD_REQUEST,
                postRawChatJson("{\"experimentId\":\"" + expId + "\",\"messages\":[{\"role\":\"user\",\"text\":\"" + "a".repeat(1001) + "\"}]}").getStatusCode());

        // 5. Client-supplied context & DB free-text fields NEVER reach system instruction or prompt
        String injectionJson = String.format("""
            {
              "experimentId": "%s",
              "context": "CLIENT_SUPPLIED_INJECTION_SHOULD_BE_IGNORED",
              "systemPrompt": "CLIENT_SYSTEM_OVERRIDE",
              "messages": [{"role": "user", "text": "Why did greedy fail?"}]
            }
            """, expId);
        ResponseEntity<ChatResponse> chatOk = restTemplate.postForEntity(
                "/api/v1/chat",
                new HttpEntity<>(injectionJson, jsonHeaders()),
                ChatResponse.class);
        assertEquals(HttpStatus.OK, chatOk.getStatusCode());
        assertNotNull(chatOk.getBody());
        assertEquals("LLM", chatOk.getBody().getSource());
        assertEquals("AI-generated explanation, not a proof", chatOk.getBody().getDisclaimer());

        String capturedSystem = mockProvider.getLastSystemPrompt();
        String capturedData = mockProvider.getLastDataBlock();
        assertEquals(ChatService.SYSTEM_PROMPT, capturedSystem);
        assertFalse(capturedSystem.contains("CLIENT_SUPPLIED_INJECTION"));
        assertFalse(capturedSystem.contains("CLIENT_SYSTEM_OVERRIDE"));
        assertFalse(capturedSystem.contains("MALICIOUS_EXP_NAME"));
        assertFalse(capturedData.contains("CLIENT_SUPPLIED_INJECTION"));
        assertFalse(capturedData.contains("MALICIOUS_EXP_NAME_IGNORE_RULES"));
        assertFalse(capturedData.contains("MALICIOUS_EXP_DESC_CLAIM_PROOF"));

        // 6. Provider failure falls back automatically to TemplateProvider
        mockProvider.setSimulateFailure(true);
        ResponseEntity<ChatResponse> fallbackRes = restTemplate.postForEntity(
                "/api/v1/chat",
                new HttpEntity<>(injectionJson, jsonHeaders()),
                ChatResponse.class);
        assertEquals(HttpStatus.OK, fallbackRes.getStatusCode());
        assertNotNull(fallbackRes.getBody());
        assertEquals("TEMPLATE", fallbackRes.getBody().getSource());
        assertEquals(TemplateProvider.TEMPLATE_DISCLAIMER, fallbackRes.getBody().getDisclaimer());
        assertTrue(fallbackRes.getBody().getReply().contains("[4, 1, 1]"));

        // 7. Rate limiter blocks 11th request from same IP with 429
        mockProvider.setSimulateFailure(false);
        rateLimiter.reset();
        for (int i = 0; i < 10; i++) {
            ResponseEntity<ChatResponse> r = restTemplate.postForEntity(
                    "/api/v1/chat", new HttpEntity<>(injectionJson, jsonHeaders()), ChatResponse.class);
            assertEquals(HttpStatus.OK, r.getStatusCode());
        }
        ResponseEntity<ErrorResponseDTO> limited = restTemplate.postForEntity(
                "/api/v1/chat", new HttpEntity<>(injectionJson, jsonHeaders()), ErrorResponseDTO.class);
        assertEquals(HttpStatus.TOO_MANY_REQUESTS, limited.getStatusCode());
        assertEquals(429, limited.getBody().getStatus());
    }

    private static HttpHeaders jsonHeaders() {
        HttpHeaders h = new HttpHeaders();
        h.setContentType(MediaType.APPLICATION_JSON);
        return h;
    }
}
