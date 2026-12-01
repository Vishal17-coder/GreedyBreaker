package com.greedybreaker.dto.request;

import com.fasterxml.jackson.annotation.JsonProperty;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Size;

import java.util.List;

public class MatroidCertifyRequest {

    @Size(max = 64, message = "preset cannot exceed 64 characters")
    @JsonProperty("preset")
    private String preset;

    @Min(1)
    @Max(12)
    @JsonProperty("ground_set_size")
    private Integer groundSetSize;

    @Size(max = 4096, message = "independent_sets cannot exceed 4096 subsets for n <= 12")
    @JsonProperty("independent_sets")
    private List<@NotNull @Size(max = 12) List<@NotNull @Min(0) @Max(11) Integer>> independentSets;

    @Size(max = 12)
    @JsonProperty("labels")
    private List<@NotNull @Size(max = 64) String> labels;

    @Min(value = 0, message = "seed must be non-negative")
    @JsonProperty("seed")
    private Long seed = 42L;

    @Min(1)
    @Max(200)
    @JsonProperty("weight_trials")
    private Integer weightTrials = 25;

    public String getPreset() { return preset; }
    public void setPreset(String preset) { this.preset = preset; }

    public Integer getGroundSetSize() { return groundSetSize; }
    public void setGroundSetSize(Integer groundSetSize) { this.groundSetSize = groundSetSize; }

    public List<List<Integer>> getIndependentSets() { return independentSets; }
    public void setIndependentSets(List<List<Integer>> independentSets) { this.independentSets = independentSets; }

    public List<String> getLabels() { return labels; }
    public void setLabels(List<String> labels) { this.labels = labels; }

    public Long getSeed() { return seed; }
    public void setSeed(Long seed) { this.seed = seed; }

    public Integer getWeightTrials() { return weightTrials; }
    public void setWeightTrials(Integer weightTrials) { this.weightTrials = weightTrials; }
}
