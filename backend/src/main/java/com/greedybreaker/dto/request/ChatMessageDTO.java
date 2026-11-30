package com.greedybreaker.dto.request;

import com.fasterxml.jackson.annotation.JsonProperty;

public class ChatMessageDTO {

    @JsonProperty("role")
    private String role;

    @JsonProperty("text")
    private String text;

    public ChatMessageDTO() {}

    public ChatMessageDTO(String role, String text) {
        this.role = role;
        this.text = text;
    }

    public String getRole() { return role; }
    public void setRole(String role) { this.role = role; }

    public String getText() { return text; }
    public void setText(String text) { this.text = text; }
}
