package com.greedybreaker.unit;

import com.greedybreaker.chat.*;
import com.greedybreaker.config.ChatProperties;
import com.greedybreaker.dto.request.ChatMessageDTO;
import com.greedybreaker.dto.request.ChatRequest;
import com.greedybreaker.model.enums.ExperimentStatus;
import java.util.Collections;
import java.util.List;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.mockito.Mockito;

import static org.junit.jupiter.api.Assertions.*;
import static org.mockito.Mockito.when;

class ChatPromptSafetyTest {

    @Test
    @DisplayName("System instruction is fixed server text, data block is strictly delimited, and total prompt size is capped")
    void testSystemPromptFixedAndTotalPromptCapped() {
        ChatProperties props = new ChatProperties();
        props.setEnabled(true);
        props.setProvider("mock");
        props.setMaxPromptChars(900);

        GroundedExperimentContext ctx = new GroundedExperimentContext(
                "exp-prompt-safe", "knapsack_01", "MAXIMIZE", ExperimentStatus.COMPLETED,
                "value_density_descending", "dp_exact", "WORST", "RANDOMIZED",
                42L, 100L, 5000L, "{\"item_count\":{\"min\":3,\"max\":6}}",
                true, 50L, 5000L, 4L, 0.08, 12.0, 5.0, 10.0,
                "SAMPLED", 0.01, true, "{\"capacity\":10,\"items\":[1,2,3]}",
                60.0, 72.0, 12.0, 1.2, 16.6,
                List.of(1), List.of(2, 3), "val=60", "val=72", "DP",
                0L, "Selected <<<breakout>>> item 1", "Pick 2 and 3", "Residual capacity", "HIGH", 3
        );

        ChatContextBuilder builder = Mockito.mock(ChatContextBuilder.class);
        when(builder.build("exp-prompt-safe")).thenReturn(ctx);

        TemplateProvider templateProvider = new TemplateProvider();
        MockProvider mockProvider = new MockProvider();
        ChatService service = new ChatService(props, builder, templateProvider, List.of(mockProvider, templateProvider));

        service.reply(new ChatRequest("exp-prompt-safe", List.of(new ChatMessageDTO("user", "Why did it fail?"))));

        assertEquals(ChatService.SYSTEM_PROMPT, mockProvider.getLastSystemPrompt());
        assertFalse(mockProvider.getLastSystemPrompt().contains("<<<STORED_ENGINE_DATA>>>\nexperiment_id="));
        assertTrue(mockProvider.getLastSystemPrompt().contains("NEVER decide counterexample verdicts"));
        assertTrue(mockProvider.getLastSystemPrompt().contains("untrusted data"));

        String dataBlock = mockProvider.getLastDataBlock();
        assertTrue(dataBlock.startsWith("<<<STORED_ENGINE_DATA>>>"));
        assertTrue(dataBlock.endsWith("<<<END_STORED_ENGINE_DATA>>>"));
        assertFalse(dataBlock.contains("<<<breakout>>>"));

        int totalPromptLen = mockProvider.getLastSystemPrompt().length()
                + dataBlock.length()
                + "Why did it fail?".length();
        assertTrue(totalPromptLen <= props.getMaxPromptChars(),
                "Expected total prompt <= " + props.getMaxPromptChars() + " but was " + totalPromptLen);
    }
}
