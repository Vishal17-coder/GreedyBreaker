package com.greedybreaker.dto.response;

import com.fasterxml.jackson.annotation.JsonProperty;
import com.greedybreaker.model.enums.ExperimentStatus;
import java.time.Instant;

public class ReproductionResultDTO {
    @JsonProperty("reproduction_experiment_id")
    private String reproductionExperimentId;
    @JsonProperty("original_experiment_id")
    private String originalExperimentId;
    private ExperimentStatus status;
    @JsonProperty("is_deterministic_match")
    private boolean isDeterministicMatch;
    @JsonProperty("hash_verified")
    private boolean hashVerified;
    @JsonProperty("original_integrity_hash")
    private String originalIntegrityHash;
    @JsonProperty("reproduction_integrity_hash")
    private String reproductionIntegrityHash;
    @JsonProperty("original_result_digest")
    private String originalResultDigest;
    @JsonProperty("reproduction_result_digest")
    private String reproductionResultDigest;
    @JsonProperty("match_summary")
    private String matchSummary;
    @JsonProperty("created_at")
    private Instant createdAt;

    public ReproductionResultDTO() {}

    public String getReproductionExperimentId() { return reproductionExperimentId; }
    public void setReproductionExperimentId(String reproductionExperimentId) { this.reproductionExperimentId = reproductionExperimentId; }
    public String getOriginalExperimentId() { return originalExperimentId; }
    public void setOriginalExperimentId(String originalExperimentId) { this.originalExperimentId = originalExperimentId; }
    public ExperimentStatus getStatus() { return status; }
    public void setStatus(ExperimentStatus status) { this.status = status; }
    public boolean isDeterministicMatch() { return isDeterministicMatch; }
    public void setDeterministicMatch(boolean deterministicMatch) { isDeterministicMatch = deterministicMatch; }
    public boolean isHashVerified() { return hashVerified; }
    public void setHashVerified(boolean hashVerified) { this.hashVerified = hashVerified; }
    public String getOriginalIntegrityHash() { return originalIntegrityHash; }
    public void setOriginalIntegrityHash(String originalIntegrityHash) { this.originalIntegrityHash = originalIntegrityHash; }
    public String getReproductionIntegrityHash() { return reproductionIntegrityHash; }
    public void setReproductionIntegrityHash(String reproductionIntegrityHash) { this.reproductionIntegrityHash = reproductionIntegrityHash; }
    public String getOriginalResultDigest() { return originalResultDigest; }
    public void setOriginalResultDigest(String originalResultDigest) { this.originalResultDigest = originalResultDigest; }
    public String getReproductionResultDigest() { return reproductionResultDigest; }
    public void setReproductionResultDigest(String reproductionResultDigest) { this.reproductionResultDigest = reproductionResultDigest; }
    public String getMatchSummary() { return matchSummary; }
    public void setMatchSummary(String matchSummary) { this.matchSummary = matchSummary; }
    public Instant getCreatedAt() { return createdAt; }
    public void setCreatedAt(Instant createdAt) { this.createdAt = createdAt; }
}
