package com.greedybreaker.dto.request;

import com.fasterxml.jackson.annotation.JsonProperty;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Pattern;
import jakarta.validation.constraints.Size;

public class ChatMessageDTO {

    @NotBlank(message = "role is required")
    @Pattern(regexp = "^user$", message = "Only 'user' role is permitted in client messages")
    @JsonProperty("role")
    private String role;

    @NotBlank(message = "text must not be blank")
    @Size(max = 1000, message = "Message text must not exceed 1000 characters")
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
