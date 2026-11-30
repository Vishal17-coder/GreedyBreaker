package com.greedybreaker.dto.request;

import com.fasterxml.jackson.annotation.JsonAlias;
import com.fasterxml.jackson.annotation.JsonProperty;
import java.util.List;

/**
 * Grounded explanation chat request. Intentionally excludes any client-supplied
 * context or systemPrompt fields; context is built strictly server-side from
 * stored experiment records.
 */
public class ChatRequest {

    @JsonProperty("experimentId")
    @JsonAlias("experiment_id")
    private String experimentId;

    @JsonProperty("messages")
    private List<ChatMessageDTO> messages;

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
