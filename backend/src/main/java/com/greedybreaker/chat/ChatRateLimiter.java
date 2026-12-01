package com.greedybreaker.chat;

import com.greedybreaker.config.ChatProperties;
import java.time.Clock;
import java.util.ArrayDeque;
import java.util.Deque;
import java.util.Iterator;
import java.util.Map;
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

        if (buckets.size() >= MAX_TRACKED_IPS && !buckets.containsKey(key)) {
            pruneBuckets(cutoff);
        }

        final boolean[] allowed = {false};
        buckets.compute(key, (k, existing) -> {
            Deque<Long> timestamps = (existing != null) ? existing : new ArrayDeque<>();
            while (!timestamps.isEmpty() && timestamps.peekFirst() <= cutoff) {
                timestamps.pollFirst();
            }
            if (timestamps.size() < limit) {
                timestamps.addLast(now);
                allowed[0] = true;
            }
            return timestamps.isEmpty() ? null : timestamps;
        });
        return allowed[0];
    }

    private void pruneBuckets(long cutoff) {
        for (Iterator<String> it = buckets.keySet().iterator(); it.hasNext();) {
            String k = it.next();
            buckets.computeIfPresent(k, (key, timestamps) -> {
                while (!timestamps.isEmpty() && timestamps.peekFirst() <= cutoff) {
                    timestamps.pollFirst();
                }
                return timestamps.isEmpty() ? null : timestamps;
            });
        }
        // If active unique-IP flood exceeds MAX_TRACKED_IPS, bound memory unconditionally
        if (buckets.size() >= MAX_TRACKED_IPS) {
            int excess = buckets.size() - MAX_TRACKED_IPS + 1;
            for (Iterator<Map.Entry<String, Deque<Long>>> it = buckets.entrySet().iterator(); it.hasNext() && excess > 0;) {
                it.next();
                it.remove();
                excess--;
            }
        }
    }

    public void reset() {
        buckets.clear();
    }
}
