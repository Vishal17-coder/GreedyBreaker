package com.greedybreaker.unit;

import com.greedybreaker.chat.*;
import com.greedybreaker.config.ChatProperties;
import com.greedybreaker.dto.request.ChatMessageDTO;
import com.greedybreaker.dto.request.ChatRequest;
import com.greedybreaker.dto.response.ChatResponse;
import com.greedybreaker.model.enums.ExperimentStatus;
import java.util.List;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.mockito.Mockito;

import static org.junit.jupiter.api.Assertions.*;
import static org.mockito.Mockito.when;

class ChatProviderFallbackTest {

    private GroundedExperimentContext sampleContext() {
        return new GroundedExperimentContext(
                "exp-coin-1", "coin_change", "MINIMIZE", ExperimentStatus.COMPLETED,
                "largest_denomination_first", "dp_exact", "ANY", "EXHAUSTIVE",
                42L, 500L, 5000L, "{\"denominations\":[1,3,4],\"target\":6}",
                true, 3L, 4L, 1L, 0.3333, 1.0, 1.0, 1.2,
                "PARTIAL", 0.75, true, "{\"denominations\":[1,3,4],\"target\":6}",
                3.0, 2.0, 1.0, 1.5, 50.0,
                List.of(4, 1, 1), List.of(3, 3),
                "Used 3 coins: [4, 1, 1]", "Exact optimum: 2 coins: [3, 3]",
                "Dynamic Programming Unbounded Knapsack O(K*T)",
                0L, "Selected coin 4", "Optimal selection uses coin 3",
                "Residual target 2 needed two 1-coins.", "HIGH_CONFIDENCE_EVIDENCE", 3
        );
    }

    @Test
    @DisplayName("Primary MockProvider failure cleanly falls back to deterministic TemplateProvider")
    void testFallbackOnProviderFailure() {
        ChatProperties props = new ChatProperties();
        props.setEnabled(true);
        props.setProvider("mock");

        ChatContextBuilder builder = Mockito.mock(ChatContextBuilder.class);
        when(builder.build("exp-coin-1")).thenReturn(sampleContext());

        TemplateProvider templateProvider = new TemplateProvider();
        MockProvider mockProvider = new MockProvider();

        ChatService service = new ChatService(props, builder, templateProvider, List.of(mockProvider, templateProvider));
        ChatRequest req = new ChatRequest("exp-coin-1", List.of(new ChatMessageDTO("user", "Explain this")));

        // 1. Healthy LLM path
        ChatResponse ok = service.reply(req);
        assertEquals("LLM", ok.getSource());
        assertEquals("AI-generated explanation, not a proof", ok.getDisclaimer());
        assertTrue(ok.getReply().contains("exp-coin-1"));

        // 2. Provider failure path falls back to TEMPLATE
        mockProvider.setSimulateFailure(true);
        ChatResponse fallback = service.reply(req);
        assertEquals("TEMPLATE", fallback.getSource());
        assertEquals(TemplateProvider.TEMPLATE_DISCLAIMER, fallback.getDisclaimer());
        assertTrue(fallback.getReply().contains("[4, 1, 1]"));
        assertTrue(fallback.getReply().contains("[3, 3]"));
    }
}
