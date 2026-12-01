package com.greedybreaker.dto.request;

import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Size;
import java.util.List;

public class ComplexityLabRequest {

    @NotBlank(message = "problemType is required")
    @Size(max = 64, message = "problemType cannot exceed 64 characters")
    private String problemType = "knapsack_01";

    @NotNull(message = "strategyId is required")
    @Size(max = 64, message = "strategyId cannot exceed 64 characters")
    private String strategyId = "default";

    @Size(min = 2, max = 10, message = "sizes ladder must contain between 2 and 10 entries when provided")
    private List<@NotNull @Min(2) @Max(1024) Integer> sizes;

    @Min(value = 0, message = "warmupIterations must be between 0 and 20")
    @Max(value = 20, message = "warmupIterations must be between 0 and 20")
    private int warmupIterations = 3;

    @Min(value = 3, message = "Insufficient repetitions: repeats must be between 3 and 30")
    @Max(value = 30, message = "repeats must be between 3 and 30")
    private int repeats = 7;

    @Min(value = 0, message = "seed must be non-negative")
    private long seed = 42;

    @Min(value = 1, message = "timeoutMs must be between 1 and 25000")
    @Max(value = 25000, message = "timeoutMs must be between 1 and 25000")
    private long timeoutMs = 15000;

    public String getProblemType() {
        return problemType;
    }

    public void setProblemType(String problemType) {
        this.problemType = problemType;
    }

    public String getStrategyId() {
        return strategyId;
    }

    public void setStrategyId(String strategyId) {
        this.strategyId = strategyId;
    }

    public List<Integer> getSizes() {
        return sizes;
    }

    public void setSizes(List<Integer> sizes) {
        this.sizes = sizes;
    }

    public int getWarmupIterations() {
        return warmupIterations;
    }

    public void setWarmupIterations(int warmupIterations) {
        this.warmupIterations = warmupIterations;
    }

    public int getRepeats() {
        return repeats;
    }

    public void setRepeats(int repeats) {
        this.repeats = repeats;
    }

    public long getSeed() {
        return seed;
    }

    public void setSeed(long seed) {
        this.seed = seed;
    }

    public long getTimeoutMs() {
        return timeoutMs;
    }

    public void setTimeoutMs(long timeoutMs) {
        this.timeoutMs = timeoutMs;
    }
}
