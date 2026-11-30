package com.greedybreaker.dto.response;

import com.fasterxml.jackson.annotation.JsonProperty;

public class ChatStatusDTO {

    @JsonProperty("enabled")
    private boolean enabled;

    @JsonProperty("providerConfigured")
    private boolean providerConfigured;

    public ChatStatusDTO() {}

    public ChatStatusDTO(boolean enabled, boolean providerConfigured) {
        this.enabled = enabled;
        this.providerConfigured = providerConfigured;
    }

    public boolean isEnabled() { return enabled; }
    public void setEnabled(boolean enabled) { this.enabled = enabled; }

    public boolean isProviderConfigured() { return providerConfigured; }
    public void setProviderConfigured(boolean providerConfigured) { this.providerConfigured = providerConfigured; }
}
