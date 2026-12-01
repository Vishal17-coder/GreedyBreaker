package com.greedybreaker.dto.request;

import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Size;
import java.util.List;

public class CurrencyRepairRequest {

    @NotNull(message = "denominations is required")
    @Size(min = 2, max = 32, message = "denominations must contain between 2 and 32 entries")
    private List<@NotNull @Min(1) @Max(50000) Long> denominations;

    public List<Long> getDenominations() {
        return denominations;
    }

    public void setDenominations(List<Long> denominations) {
        this.denominations = denominations;
    }
}
