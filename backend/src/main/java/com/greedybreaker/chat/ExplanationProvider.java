package com.greedybreaker.chat;

import com.greedybreaker.dto.request.ChatMessageDTO;
import java.util.List;

/**
 * Abstraction over explanation backends (Gemini LLM, deterministic Template
 * fallback, and test-only MockProvider).
 */
public interface ExplanationProvider {

    record ProviderResult(String reply, String source) {}

    String id();

    boolean isConfigured();

    ProviderResult explain(
            GroundedExperimentContext context,
            String fixedSystemPrompt,
            String delimitedDataBlock,
            List<ChatMessageDTO> messages);
}
