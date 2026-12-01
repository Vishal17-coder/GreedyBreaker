package com.greedybreaker.chat;

import com.greedybreaker.config.ChatProperties;
import com.greedybreaker.dto.request.ChatMessageDTO;
import com.greedybreaker.model.enums.ExperimentStatus;
import java.util.Collections;
import java.util.List;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.springframework.http.HttpMethod;
import org.springframework.http.MediaType;
import org.springframework.test.web.client.MockRestServiceServer;
import org.springframework.web.client.RestClient;

import static org.hamcrest.Matchers.containsString;
import static org.junit.jupiter.api.Assertions.*;
import static org.springframework.test.web.client.match.MockRestRequestMatchers.*;
import static org.springframework.test.web.client.response.MockRestResponseCreators.*;

class GeminiProviderMockRestTest {

    @Test
    @DisplayName("GeminiProvider sends fixed systemInstruction, x-goog-api-key header, maxOutputTokens, and delimited data block via MockRestServiceServer")
    void testGeminiPayloadFormatOffline() {
        RestClient.Builder builder = RestClient.builder().baseUrl("https://mock.gemini.local/v1beta");
        MockRestServiceServer server = MockRestServiceServer.bindTo(builder).build();

        ChatProperties props = new ChatProperties();
        props.setMaxOutputTokens(1024);

        GeminiProvider provider = new GeminiProvider(builder.build(), props, "test-dummy-key", "gemini-2.5-flash");

        server.expect(requestTo("https://mock.gemini.local/v1beta/models/gemini-2.5-flash:generateContent"))
                .andExpect(method(HttpMethod.POST))
                .andExpect(header("x-goog-api-key", "test-dummy-key"))
                .andExpect(content().string(containsString("\"maxOutputTokens\":1024")))
                .andExpect(content().string(containsString("<<<STORED_ENGINE_DATA>>>")))
                .andRespond(withSuccess("""
                        {"candidates":[{"content":{"parts":[{"text":"Grounded explanation text."}]}}]}
                        """, MediaType.APPLICATION_JSON));

        GroundedExperimentContext ctx = new GroundedExperimentContext(
                "exp-1", "coin_change", "MINIMIZE", ExperimentStatus.COMPLETED,
                "largest_denomination_first", "dp_exact", "ANY", "EXHAUSTIVE",
                42L, 100L, 5000L, "{}", true, 3L, 4L, 1L, 0.33, 1.0, 1.0, 1.0,
                "PARTIAL", 0.75, true, "{}", 3.0, 2.0, 1.0, 1.5, 50.0,
                List.of(4, 1, 1), List.of(3, 3), null, null, null,
                0L, "Selected coin 4", "Pick 3", "Residual 2", "HIGH", 3
        );

        ExplanationProvider.ProviderResult result = provider.explain(
                ctx,
                ChatService.SYSTEM_PROMPT,
                ctx.toDelimitedDataBlock(4000),
                List.of(new ChatMessageDTO("user", "Why did it fail?"))
        );

        server.verify();
        assertEquals("LLM", result.source());
        assertEquals("Grounded explanation text.", result.reply());
    }
}
