package com.greedybreaker.dto.request;

import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Size;
import java.util.List;

public class AtmAuditRequest {

    @NotNull(message = "denominations is required")
    @Size(min = 1, max = 12, message = "denominations must contain between 1 and 12 cassettes")
    private List<@NotNull @Min(1) @Max(50000) Long> denominations;

    @NotNull(message = "counts is required")
    @Size(min = 1, max = 12, message = "counts must contain between 1 and 12 entries")
    private List<@NotNull @Min(0) @Max(200) Long> counts;

    @Min(1)
    @Max(50000)
    private long minAmount = 100;

    @Min(1)
    @Max(50000)
    private long maxAmount = 1500;

    @Min(1)
    @Max(50000)
    private long step = 100;

    @Min(value = 0, message = "seed must be non-negative")
    private long seed = 42;

    @Min(0)
    @Max(200)
    private int mcTrials = 50;

    public List<Long> getDenominations() {
        return denominations;
    }

    public void setDenominations(List<Long> denominations) {
        this.denominations = denominations;
    }

    public List<Long> getCounts() {
        return counts;
    }

    public void setCounts(List<Long> counts) {
        this.counts = counts;
    }

    public long getMinAmount() {
        return minAmount;
    }

    public void setMinAmount(long minAmount) {
        this.minAmount = minAmount;
    }

    public long getMaxAmount() {
        return maxAmount;
    }

    public void setMaxAmount(long maxAmount) {
        this.maxAmount = maxAmount;
    }

    public long getStep() {
        return step;
    }

    public void setStep(long step) {
        this.step = step;
    }

    public long getSeed() {
        return seed;
    }

    public void setSeed(long seed) {
        this.seed = seed;
    }

    public int getMcTrials() {
        return mcTrials;
    }

    public void setMcTrials(int mcTrials) {
        this.mcTrials = mcTrials;
    }
}
