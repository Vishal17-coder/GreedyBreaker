package com.greedybreaker.chat;

import com.greedybreaker.dto.request.ChatRequest;
import com.greedybreaker.dto.response.ChatResponse;
import com.greedybreaker.dto.response.ChatStatusDTO;
import org.springframework.web.bind.annotation.*;

@RestController
@RequestMapping("/api/v1/chat")
public class ChatController {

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
        return service.reply(request);
    }
}
