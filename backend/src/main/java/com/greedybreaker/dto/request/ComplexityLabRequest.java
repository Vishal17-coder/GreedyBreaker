package com.greedybreaker.dto.request;

import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Size;
import java.util.List;

public class ComplexityLabRequest {

    @NotBlank(message = "problemType is required")
    private String problemType = "knapsack_01";

    private String strategyId = "default";

    @Size(min = 2, max = 10, message = "sizes ladder must contain between 2 and 10 entries when provided")
    private List<@NotNull @Min(2) @Max(1024) Integer> sizes;

    @Min(3)
    @Max(15)
    private int repeats = 7;

    private long seed = 42;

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
}
