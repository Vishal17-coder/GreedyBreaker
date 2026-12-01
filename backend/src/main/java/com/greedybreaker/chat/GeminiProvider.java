package com.greedybreaker.chat;

import com.fasterxml.jackson.databind.JsonNode;
import com.greedybreaker.config.ChatProperties;
import com.greedybreaker.dto.request.ChatMessageDTO;
import java.time.Duration;
import java.util.List;
import java.util.Map;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.http.MediaType;
import org.springframework.http.client.SimpleClientHttpRequestFactory;
import org.springframework.stereotype.Component;
import org.springframework.web.client.RestClient;

/**
 * Backend-only Google Gemini API explanation provider with bounded HTTP timeouts
 * and output token limit. Never exposes the API key to clients or logs.
 */
@Component
public class GeminiProvider implements ExplanationProvider {

    public static final String LLM_SOURCE = "LLM";

    private final RestClient client;
    private final ChatProperties chatProperties;
    private final String apiKey;
    private final String model;

    @Autowired
    public GeminiProvider(ChatProperties chatProperties,
                          @Value("${gemini.api-key:}") String apiKey,
                          @Value("${gemini.model:gemini-2.5-flash}") String model) {
        this(buildDefaultClient(chatProperties), chatProperties, apiKey, model);
    }

    GeminiProvider(RestClient restClient,
                   ChatProperties chatProperties,
                   String apiKey,
                   String model) {
        this.client = restClient;
        this.chatProperties = chatProperties;
        this.apiKey = apiKey;
        this.model = model;
    }

    private static RestClient buildDefaultClient(ChatProperties props) {
        SimpleClientHttpRequestFactory factory = new SimpleClientHttpRequestFactory();
        factory.setConnectTimeout(Duration.ofMillis(props.getConnectTimeoutMs()));
        factory.setReadTimeout(Duration.ofMillis(props.getReadTimeoutMs()));
        return RestClient.builder()
                .baseUrl("https://generativelanguage.googleapis.com/v1beta")
                .requestFactory(factory)
                .build();
    }

    @Override
    public String id() {
        return "gemini";
    }

    @Override
    public boolean isConfigured() {
        return apiKey != null && !apiKey.isBlank();
    }

    @Override
    public ProviderResult explain(
            GroundedExperimentContext ctx,
            String fixedSystemPrompt,
            String delimitedDataBlock,
            List<ChatMessageDTO> messages) {
        if (!isConfigured()) {
            throw new IllegalStateException("Gemini API key is not configured.");
        }

        List<Map<String, Object>> contents = new java.util.ArrayList<>();
        if (delimitedDataBlock != null && !delimitedDataBlock.isBlank()) {
            contents.add(Map.of(
                    "role", "user",
                    "parts", List.of(Map.of("text", delimitedDataBlock))));
        }
        for (ChatMessageDTO m : messages) {
            contents.add(Map.of(
                    "role", "user",
                    "parts", List.of(Map.of("text", m.getText() != null ? m.getText() : ""))));
        }

        Map<String, Object> body = Map.of(
                "systemInstruction", Map.of("parts", List.of(Map.of("text", fixedSystemPrompt))),
                "contents", contents,
                "generationConfig", Map.of(
                        "maxOutputTokens", chatProperties.getMaxOutputTokens(),
                        "temperature", 0.2
                )
        );

        JsonNode res = client.post()
                .uri("/models/{model}:generateContent", model)
                .header("x-goog-api-key", apiKey)
                .contentType(MediaType.APPLICATION_JSON)
                .body(body)
                .retrieve()
                .body(JsonNode.class);

        if (res == null) {
            throw new IllegalStateException("Empty response from Gemini API.");
        }
        String text = res.path("candidates").path(0).path("content").path("parts").path(0).path("text").asText("");
        if (text == null || text.isBlank()) {
            throw new IllegalStateException("Gemini response contained no candidate text.");
        }
        return new ProviderResult(text, LLM_SOURCE);
    }
}
