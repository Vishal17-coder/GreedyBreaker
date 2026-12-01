package com.greedybreaker.dto.request;

import com.fasterxml.jackson.annotation.JsonAlias;
import com.fasterxml.jackson.annotation.JsonProperty;
import jakarta.validation.Valid;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.NotEmpty;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Size;
import java.util.List;

/**
 * Validated, grounded explanation chat request. Intentionally omits client-supplied
 * context or systemPrompt fields; context is loaded server-side by experimentId.
 */
public class ChatRequest {

    @NotBlank(message = "experimentId is required")
    @Size(max = 64, message = "experimentId length exceeded")
    @JsonProperty("experimentId")
    @JsonAlias("experiment_id")
    private String experimentId;

    @NotEmpty(message = "messages must not be empty")
    @Size(max = 10, message = "At most 10 messages are allowed per request")
    @Valid
    @JsonProperty("messages")
    private List<@NotNull(message = "message entries must not be null") ChatMessageDTO> messages;

    public ChatRequest() {}

    public ChatRequest(String experimentId, List<ChatMessageDTO> messages) {
        this.experimentId = experimentId;
        this.messages = messages;
    }

    public String getExperimentId() { return experimentId; }
    public void setExperimentId(String experimentId) { this.experimentId = experimentId; }

    public List<ChatMessageDTO> getMessages() { return messages; }
    public void setMessages(List<ChatMessageDTO> messages) { this.messages = messages; }
}
