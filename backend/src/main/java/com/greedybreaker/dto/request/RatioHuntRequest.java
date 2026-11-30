package com.greedybreaker.dto.request;

import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotBlank;

public class RatioHuntRequest {

    @NotBlank(message = "problemType is required")
    private String problemType = "knapsack_01";

    private String strategyId = "default";

    @Min(2)
    @Max(14)
    private int n = 5;

    @Min(10)
    @Max(500)
    private long scaleBound = 100;

    @Min(1)
    @Max(16)
    private int restarts = 8;

    @Min(5)
    @Max(200)
    private int stepsPerRestart = 80;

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

    public int getN() {
        return n;
    }

    public void setN(int n) {
        this.n = n;
    }

    public long getScaleBound() {
        return scaleBound;
    }

    public void setScaleBound(long scaleBound) {
        this.scaleBound = scaleBound;
    }

    public int getRestarts() {
        return restarts;
    }

    public void setRestarts(int restarts) {
        this.restarts = restarts;
    }

    public int getStepsPerRestart() {
        return stepsPerRestart;
    }

    public void setStepsPerRestart(int stepsPerRestart) {
        this.stepsPerRestart = stepsPerRestart;
    }

    public long getSeed() {
        return seed;
    }

    public void setSeed(long seed) {
        this.seed = seed;
    }
}
