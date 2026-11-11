package com.greedybreaker; // <-- change to match your project

import java.util.List;
import org.springframework.web.bind.annotation.*;

@RestController
@RequestMapping("/api/v1/chat")
public class ChatController {

    public record ChatMessage(String role, String text) {}          // role: "user" | "assistant"
    public record ChatRequest(List<ChatMessage> messages, String context) {}
    public record ChatResponse(String reply) {}

    private final ChatService service;

    public ChatController(ChatService service) {
        this.service = service;
    }

    @PostMapping
    public ChatResponse chat(@RequestBody ChatRequest request) {
        return new ChatResponse(service.reply(request));
    }
}