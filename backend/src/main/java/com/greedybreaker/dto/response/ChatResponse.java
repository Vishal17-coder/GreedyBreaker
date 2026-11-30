package com.greedybreaker.dto.response;

import com.fasterxml.jackson.annotation.JsonProperty;

public class ChatResponse {

    @JsonProperty("experimentId")
    private String experimentId;

    @JsonProperty("reply")
    private String reply;

    @JsonProperty("source")
    private String source;

    @JsonProperty("disclaimer")
    private String disclaimer;

    public ChatResponse() {}

    public ChatResponse(String experimentId, String reply, String source, String disclaimer) {
        this.experimentId = experimentId;
        this.reply = reply;
        this.source = source;
        this.disclaimer = disclaimer;
    }

    public String getExperimentId() { return experimentId; }
    public void setExperimentId(String experimentId) { this.experimentId = experimentId; }

    public String getReply() { return reply; }
    public void setReply(String reply) { this.reply = reply; }

    public String getSource() { return source; }
    public void setSource(String source) { this.source = source; }

    public String getDisclaimer() { return disclaimer; }
    public void setDisclaimer(String disclaimer) { this.disclaimer = disclaimer; }
}
