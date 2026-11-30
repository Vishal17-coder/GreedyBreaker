package com.greedybreaker.chat;

import com.fasterxml.jackson.databind.JsonNode;
import com.greedybreaker.config.ChatProperties;
import com.greedybreaker.dto.response.ChatStatusDTO;
import java.util.List;
import java.util.Map;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.http.HttpStatus;
import org.springframework.http.MediaType;
import org.springframework.stereotype.Service;
import org.springframework.web.client.RestClient;
import org.springframework.web.client.RestClientResponseException;
import org.springframework.web.server.ResponseStatusException;

@Service
public class ChatService {

    private static final String SYSTEM_PROMPT = """
        You are the support assistant for Greedy Breaker, a platform that automatically finds,
        minimizes and explains counterexamples where greedy algorithms give suboptimal results.
        Problems supported: Coin Change, 0/1 Knapsack, Fractional Knapsack, Activity Selection, Huffman Coding.
        Each greedy strategy is checked against an exact oracle (DP, BFS, LP relaxation, etc.).
        Experiments are immutable and reproducible via a PRNG seed; "Reproduce Experiment" creates a linked child run.
        A NO_COUNTEREXAMPLE result only means none was found within the tested bounds, not a proof of correctness.

        Your job: guide users through the app, explain results and errors in plain language,
        and teach why greedy strategies fail or succeed. You explain results; you never compute or
        invent results yourself. If you are unsure, say so. Keep answers concise.
        If "Current page context" is provided below, use it to answer questions about what the user is viewing.
        """;

    private final RestClient client = RestClient.builder()
            .baseUrl("https://generativelanguage.googleapis.com/v1beta")
            .build();
    private final ChatProperties chatProperties;
    private final String apiKey;
    private final String model;

    public ChatService(ChatProperties chatProperties,
                       @Value("${gemini.api-key:}") String apiKey,
                       @Value("${gemini.model}") String model) {
        this.chatProperties = chatProperties;
        this.apiKey = apiKey;
        this.model = model;
    }

    public ChatStatusDTO getStatus() {
        boolean configured = "mock".equalsIgnoreCase(chatProperties.getProvider())
                || (apiKey != null && !apiKey.isBlank());
        return new ChatStatusDTO(chatProperties.isEnabled(), configured);
    }

    public String reply(ChatController.ChatRequest req) {
        if (!chatProperties.isEnabled()) {
            throw new ResponseStatusException(HttpStatus.SERVICE_UNAVAILABLE,
                    "AI explanations are disabled.");
        }
        if (apiKey == null || apiKey.isBlank()) {
            throw new ResponseStatusException(HttpStatus.SERVICE_UNAVAILABLE,
                    "AI provider is not configured.");
        }
        if (req.messages() == null || req.messages().isEmpty()) {
            throw new ResponseStatusException(HttpStatus.BAD_REQUEST, "No messages provided.");
        }

        String system = SYSTEM_PROMPT;
        if (req.context() != null && !req.context().isBlank()) {
            String ctx = req.context().length() > 8000 ? req.context().substring(0, 8000) : req.context();
            system += "\nCurrent page context:\n" + ctx;
        }

        // Keep only the last 10 messages to control size
        List<ChatController.ChatMessage> recent = req.messages().size() > 10
                ? req.messages().subList(req.messages().size() - 10, req.messages().size())
                : req.messages();

        List<Map<String, Object>> contents = recent.stream()
                .map(m -> Map.<String, Object>of(
                        "role", "assistant".equals(m.role()) ? "model" : "user",
                        "parts", List.of(Map.of("text", m.text()))))
                .toList();

        Map<String, Object> body = Map.of(
                "systemInstruction", Map.of("parts", List.of(Map.of("text", system))),
                "contents", contents);

        try {
            JsonNode res = client.post()
                    .uri("/models/{model}:generateContent", model)
                    .header("x-goog-api-key", apiKey)
                    .contentType(MediaType.APPLICATION_JSON)
                    .body(body)
                    .retrieve()
                    .body(JsonNode.class);

            return res.path("candidates").path(0).path("content").path("parts").path(0).path("text")
                    .asText("Sorry, I couldn't generate a reply.");
        } catch (RestClientResponseException e) {
            if (e.getStatusCode().value() == 429) {
                throw new ResponseStatusException(HttpStatus.TOO_MANY_REQUESTS,
                        "The free AI quota is used up for now. Please try again in a minute.");
            }
            throw new ResponseStatusException(HttpStatus.BAD_GATEWAY,
                    "The AI service returned an error (" + e.getStatusCode().value() + "). Check the model name and API key.");
        }
    }
}
