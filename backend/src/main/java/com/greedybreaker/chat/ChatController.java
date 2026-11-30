package com.greedybreaker.chat;

import com.greedybreaker.dto.response.ChatStatusDTO;
import java.util.List;
import org.springframework.web.bind.annotation.*;

@RestController
@RequestMapping("/api/v1/chat")
public class ChatController {

    public record ChatMessage(String role, String text) {}
    public record ChatRequest(List<ChatMessage> messages, String context) {}
    public record ChatResponse(String reply) {}

    private final ChatService service;

    public ChatController(ChatService service) {
        this.service = service;
    }

    @GetMapping("/status")
    public ChatStatusDTO status() {
        return service.getStatus();
    }

    @PostMapping
    public ChatResponse chat(@RequestBody ChatRequest request) {
        return new ChatResponse(service.reply(request));
    }
}
