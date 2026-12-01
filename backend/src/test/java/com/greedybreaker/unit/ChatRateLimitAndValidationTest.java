package com.greedybreaker.unit;

import com.greedybreaker.chat.*;
import com.greedybreaker.config.ChatProperties;
import com.greedybreaker.dto.request.ChatMessageDTO;
import com.greedybreaker.dto.request.ChatRequest;
import com.greedybreaker.dto.response.ChatResponse;
import com.greedybreaker.model.enums.ExperimentStatus;
import jakarta.validation.Validation;
import jakarta.validation.Validator;
import java.time.Clock;
import java.time.Instant;
import java.time.ZoneOffset;
import java.util.Collections;
import java.util.List;
import java.util.stream.IntStream;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.mockito.Mockito;
import org.springframework.http.HttpStatus;
import org.springframework.web.server.ResponseStatusException;

import static org.junit.jupiter.api.Assertions.*;
import static org.mockito.Mockito.when;

class ChatRateLimitAndValidationTest {

    private final Validator validator = Validation.buildDefaultValidatorFactory().getValidator();

    private GroundedExperimentContext dummyContext() {
        return new GroundedExperimentContext(
                "exp-lim", "coin_change", "MINIMIZE", ExperimentStatus.NO_COUNTEREXAMPLE,
                "largest_denomination_first", "dp_exact", "PROFILE", "EXHAUSTIVE",
                42L, 10L, 1000L, "{}", true, 10L, 10L, 0L, 0.0, 0.0, 0.0, 1.0,
                "EXHAUSTIVE", 1.0, false, null, null, null, null, null, null,
                Collections.emptyList(), Collections.emptyList(), null, null, null,
                null, null, null, null, null, 0
        );
    }

    @Test
    @DisplayName("DTO validation enforces user-only role allowlist, <=10 messages, and <=1000 chars")
    void testDtoValidationBounds() {
        var validReq = new ChatRequest("exp-1", List.of(new ChatMessageDTO("user", "hello")));
        assertTrue(validator.validate(validReq).isEmpty());

        var badRoleSystem = new ChatRequest("exp-1", List.of(new ChatMessageDTO("system", "hack")));
        assertFalse(validator.validate(badRoleSystem).isEmpty());

        var badRoleAssistant = new ChatRequest("exp-1", List.of(new ChatMessageDTO("assistant", "hack")));
        assertFalse(validator.validate(badRoleAssistant).isEmpty());

        var tooLongText = new ChatRequest("exp-1", List.of(new ChatMessageDTO("user", "x".repeat(1001))));
        assertFalse(validator.validate(tooLongText).isEmpty());

        var tooManyMsgs = new ChatRequest("exp-1",
                IntStream.range(0, 11).mapToObj(i -> new ChatMessageDTO("user", "m" + i)).toList());
        assertFalse(validator.validate(tooManyMsgs).isEmpty());

        var nullEntry = new ChatRequest("exp-1", java.util.Arrays.asList((ChatMessageDTO) null));
        assertFalse(validator.validate(nullEntry).isEmpty());
    }

    @Test
    @DisplayName("Rate limiter enforces per-IP 10 requests/min and sanitizer strips HTML, control chars, and truncates")
    void testRateLimiterAndSanitization() {
        ChatProperties props = new ChatProperties();
        props.setEnabled(true);
        props.setProvider("mock");
        props.setRateLimitPerMinute(10);
        props.setMaxReplyChars(50);

        ChatContextBuilder builder = Mockito.mock(ChatContextBuilder.class);
        when(builder.build("exp-lim")).thenReturn(dummyContext());

        TemplateProvider templateProvider = new TemplateProvider();
        MockProvider mockProvider = new MockProvider();
        mockProvider.setCustomReply("Safe <b>reply</b><script>alert(1)</script>\u0007 " + "A".repeat(100));

        ChatRateLimiter limiter = new ChatRateLimiter(props, Clock.fixed(Instant.parse("2026-11-30T12:00:00Z"), ZoneOffset.UTC));
        ChatService service = new ChatService(props, builder, templateProvider, limiter, List.of(mockProvider, templateProvider));
        ChatRequest req = new ChatRequest("exp-lim", List.of(new ChatMessageDTO("user", "explain")));

        for (int i = 0; i < 10; i++) {
            ChatResponse r = service.reply(req, "192.0.2.10");
            assertFalse(r.getReply().contains("<script>"));
            assertFalse(r.getReply().contains("<b>"));
            assertFalse(r.getReply().contains("\u0007"));
            assertTrue(r.getReply().length() <= 50);
        }

        ResponseStatusException ex = assertThrows(ResponseStatusException.class,
                () -> service.reply(req, "192.0.2.10"));
        assertEquals(HttpStatus.TOO_MANY_REQUESTS, ex.getStatusCode());

        // Different IP is unaffected
        assertEquals("LLM", service.reply(req, "192.0.2.11").getSource());

        // Pruning bounds memory cleanly under >4096 distinct IPs
        for (int i = 0; i < 4500; i++) {
            limiter.tryAcquire("198.51." + (i / 256) + "." + (i % 256));
        }
        assertTrue(limiter.tryAcquire("203.0.113.1"));
    }
}
