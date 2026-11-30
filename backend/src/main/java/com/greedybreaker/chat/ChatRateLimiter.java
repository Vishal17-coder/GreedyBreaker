package com.greedybreaker.chat;

import com.greedybreaker.config.ChatProperties;
import java.time.Clock;
import java.util.ArrayDeque;
import java.util.Deque;
import java.util.concurrent.ConcurrentHashMap;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.stereotype.Component;

/**
 * Pure-Java sliding-window per-IP rate limiter for AI chat endpoints.
 */
@Component
public class ChatRateLimiter {

    private static final long WINDOW_MS = 60_000L;
    private static final int MAX_TRACKED_IPS = 4096;

    private final ConcurrentHashMap<String, Deque<Long>> buckets = new ConcurrentHashMap<>();
    private final ChatProperties chatProperties;
    private final Clock clock;

    @Autowired
    public ChatRateLimiter(ChatProperties chatProperties) {
        this(chatProperties, Clock.systemUTC());
    }

    public ChatRateLimiter(ChatProperties chatProperties, Clock clock) {
        this.chatProperties = chatProperties;
        this.clock = clock;
    }

    public boolean tryAcquire(String clientIp) {
        String key = (clientIp == null || clientIp.isBlank()) ? "unknown" : clientIp;
        long now = clock.millis();
        long cutoff = now - WINDOW_MS;
        int limit = Math.max(1, chatProperties.getRateLimitPerMinute());

        if (buckets.size() > MAX_TRACKED_IPS) {
            buckets.entrySet().removeIf(e -> {
                synchronized (e.getValue()) {
                    while (!e.getValue().isEmpty() && e.getValue().peekFirst() <= cutoff) {
                        e.getValue().pollFirst();
                    }
                    return e.getValue().isEmpty();
                }
            });
        }

        Deque<Long> timestamps = buckets.computeIfAbsent(key, k -> new ArrayDeque<>());
        synchronized (timestamps) {
            while (!timestamps.isEmpty() && timestamps.peekFirst() <= cutoff) {
                timestamps.pollFirst();
            }
            if (timestamps.size() >= limit) {
                return false;
            }
            timestamps.addLast(now);
            return true;
        }
    }

    public void reset() {
        buckets.clear();
    }
}
