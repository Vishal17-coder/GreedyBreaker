package com.greedybreaker.dto.request;

import com.fasterxml.jackson.annotation.JsonProperty;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotEmpty;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Size;

import java.util.List;

public class CoinCertifyRequest {

    @NotEmpty(message = "denominations must not be empty")
    @Size(min = 1, max = 25, message = "denominations count must be between 1 and 25")
    @JsonProperty("denominations")
    private List<@NotNull @Min(1) @Max(50000) Integer> denominations;

    public List<Integer> getDenominations() { return denominations; }
    public void setDenominations(List<Integer> denominations) { this.denominations = denominations; }
}
