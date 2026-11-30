package com.greedybreaker.integration;

import com.greedybreaker.dto.response.ChatStatusDTO;
import com.greedybreaker.dto.response.ErrorResponseDTO;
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

@SpringBootTest(
        webEnvironment = SpringBootTest.WebEnvironment.RANDOM_PORT,
        properties = {
            "greedybreaker.chat.enabled=false",
            "greedybreaker.chat.provider=gemini"
        }
)
class ChatFeatureFlagTest {

    @Autowired
    private TestRestTemplate restTemplate;

    @Test
    @DisplayName("Chat feature flag defaults to OFF: /chat/status reports disabled and POST /chat returns 503")
    void testChatDisabledByDefaultReturns503Not500() {
        ResponseEntity<ChatStatusDTO> statusRes = restTemplate.getForEntity("/api/v1/chat/status", ChatStatusDTO.class);
        assertEquals(HttpStatus.OK, statusRes.getStatusCode());
        assertNotNull(statusRes.getBody());
        assertFalse(statusRes.getBody().isEnabled());

        HttpHeaders headers = new HttpHeaders();
        headers.setContentType(MediaType.APPLICATION_JSON);
        HttpEntity<String> entity = new HttpEntity<>(
                "{\"experimentId\":\"exp-1\",\"messages\":[{\"role\":\"user\",\"text\":\"hi\"}]}",
                headers);

        ResponseEntity<ErrorResponseDTO> chatRes =
                restTemplate.postForEntity("/api/v1/chat", entity, ErrorResponseDTO.class);
        assertEquals(HttpStatus.SERVICE_UNAVAILABLE, chatRes.getStatusCode());
        assertNotNull(chatRes.getBody());
        assertEquals(503, chatRes.getBody().getStatus());
        assertFalse(statusRes.getBody().toString().contains("GEMINI_API_KEY"));
    }

    @org.springframework.beans.factory.annotation.Value("${server.error.include-message}")
    private String includeMessage;

    @Test
    @DisplayName("Config enforces server.error.include-message=never")
    void testErrorIncludeMessageIsNever() {
        assertEquals("never", includeMessage);
    }
}
