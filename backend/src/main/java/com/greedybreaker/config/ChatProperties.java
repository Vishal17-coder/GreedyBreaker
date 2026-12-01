package com.greedybreaker.config;

import org.springframework.boot.context.properties.ConfigurationProperties;
import org.springframework.context.annotation.Configuration;

@Configuration
@ConfigurationProperties(prefix = "greedybreaker.chat")
public class ChatProperties {

    /**
     * Global feature flag for AI-assisted explanations. OFF by default.
     */
    private boolean enabled = false;

    /**
     * Active provider identifier ("gemini" in production, "mock" only in tests).
     */
    private String provider = "gemini";

    private int connectTimeoutMs = 3000;
    private int readTimeoutMs = 20000;
    private int rateLimitPerMinute = 10;
    private int maxMessages = 10;
    private int maxMessageChars = 1000;
    private int maxPromptChars = 12000;
    private int maxOutputTokens = 1024;
    private int maxReplyChars = 4000;

    public boolean isEnabled() { return enabled; }
    public void setEnabled(boolean enabled) { this.enabled = enabled; }

    public String getProvider() { return provider; }
    public void setProvider(String provider) { this.provider = provider; }

    public int getConnectTimeoutMs() { return connectTimeoutMs; }
    public void setConnectTimeoutMs(int connectTimeoutMs) { this.connectTimeoutMs = connectTimeoutMs; }

    public int getReadTimeoutMs() { return readTimeoutMs; }
    public void setReadTimeoutMs(int readTimeoutMs) { this.readTimeoutMs = readTimeoutMs; }

    public int getRateLimitPerMinute() { return rateLimitPerMinute; }
    public void setRateLimitPerMinute(int rateLimitPerMinute) { this.rateLimitPerMinute = rateLimitPerMinute; }

    public int getMaxMessages() { return maxMessages; }
    public void setMaxMessages(int maxMessages) { this.maxMessages = maxMessages; }

    public int getMaxMessageChars() { return maxMessageChars; }
    public void setMaxMessageChars(int maxMessageChars) { this.maxMessageChars = maxMessageChars; }

    public int getMaxPromptChars() { return maxPromptChars; }
    public void setMaxPromptChars(int maxPromptChars) { this.maxPromptChars = maxPromptChars; }

    public int getMaxOutputTokens() { return maxOutputTokens; }
    public void setMaxOutputTokens(int maxOutputTokens) { this.maxOutputTokens = maxOutputTokens; }

    public int getMaxReplyChars() { return maxReplyChars; }
    public void setMaxReplyChars(int maxReplyChars) { this.maxReplyChars = maxReplyChars; }
}
