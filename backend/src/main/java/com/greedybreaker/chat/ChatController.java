package com.greedybreaker.chat;

import com.greedybreaker.dto.request.ChatRequest;
import com.greedybreaker.dto.response.ChatResponse;
import com.greedybreaker.dto.response.ChatStatusDTO;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.validation.Valid;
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
    public ChatResponse chat(@Valid @RequestBody ChatRequest request, HttpServletRequest httpReq) {
        String clientIp = httpReq != null ? httpReq.getRemoteAddr() : "unknown";
        return service.reply(request, clientIp);
    }
}
