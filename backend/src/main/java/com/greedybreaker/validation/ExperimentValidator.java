package com.greedybreaker.validation;

import com.fasterxml.jackson.databind.JsonNode;
import com.greedybreaker.config.EngineProperties;
import com.greedybreaker.dto.request.CreateExperimentRequest;
import com.greedybreaker.dto.response.ValidationResultDTO;
import com.greedybreaker.model.enums.ExperimentStatus;
import com.greedybreaker.model.enums.ProblemType;
import com.greedybreaker.model.enums.SearchStrategy;
import com.greedybreaker.service.ProblemRegistryService;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.stereotype.Component;

import java.util.ArrayList;
import java.util.List;

@Component
public class ExperimentValidator {

    private static final int MAX_SEARCH_SPACE_BYTES = 32_768;

    private final EngineProperties engineProperties;
    private final ProblemRegistryService problemRegistryService;

    public ExperimentValidator(EngineProperties engineProperties) {
        this(engineProperties, new ProblemRegistryService());
    }

    @Autowired
    public ExperimentValidator(EngineProperties engineProperties, ProblemRegistryService problemRegistryService) {
        this.engineProperties = engineProperties;
        this.problemRegistryService = problemRegistryService;
    }

    public ValidationResultDTO validate(CreateExperimentRequest request, String experimentId) {
        ValidationResultDTO result = new ValidationResultDTO();
        result.setExperimentId(experimentId);
        List<ValidationResultDTO.ValidationErrorItem> errors = new ArrayList<>();
        List<String> warnings = new ArrayList<>();

        if (request.getProblemType() == null) {
            errors.add(new ValidationResultDTO.ValidationErrorItem("problem_type", "null", "problem_type is required."));
            result.setValid(false);
            result.setStatus(ExperimentStatus.INVALID);
            result.setValidationErrors(errors);
            return result;
        }

        // 1. Candidate and Duration Hard Limits
        if (request.getMaxCandidates() != null && request.getMaxCandidates() > engineProperties.getMaxCandidatesLimit()) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(
                    "max_candidates",
                    String.valueOf(request.getMaxCandidates()),
                    "Candidate count exceeds system maximum ceiling of " + engineProperties.getMaxCandidatesLimit()
            ));
        }

        if (request.getMaxTimeMs() != null && request.getMaxTimeMs() > engineProperties.getMaxDurationLimitMs()) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(
                    "max_time_ms",
                    String.valueOf(request.getMaxTimeMs()),
                    "Max duration exceeds system maximum ceiling of " + engineProperties.getMaxDurationLimitMs() + " ms"
            ));
        }

        // 1.5 Validate strategy_id and oracle_id against registry (allowing "default")
        problemRegistryService.findProblemById(request.getProblemType().getId()).ifPresent(meta -> {
            String sid = request.getStrategyId();
            if (sid != null && !sid.equals("default")) {
                boolean validStrat = meta.getStrategies().stream().anyMatch(s -> s.getId().equals(sid));
                if (!validStrat) {
                    errors.add(new ValidationResultDTO.ValidationErrorItem(
                            "strategy_id", sid, "Unsupported strategy_id for " + meta.getId()));
                }
            }
            String oid = request.getOracleId();
            if (oid != null && !oid.equals("default") &&
                    !(meta.getId().equals("huffman_coding") && oid.equals("priority_queue_exact"))) {
                boolean validOracle = meta.getOracles().stream().anyMatch(o -> o.getId().equals(oid));
                if (!validOracle) {
                    errors.add(new ValidationResultDTO.ValidationErrorItem(
                            "oracle_id", oid, "Unsupported oracle_id for " + meta.getId()));
                }
            }
        });

        // 2. Search Space Structure & Range Checks
        JsonNode space = request.getSearchSpace();
        int preRangeErrors = errors.size();
        if (space == null || space.isNull() || !space.isObject() || space.isEmpty()) {
            errors.add(new ValidationResultDTO.ValidationErrorItem("search_space", "null", "search_space definition must be a non-empty JSON object."));
        } else if (space.toString().length() > MAX_SEARCH_SPACE_BYTES) {
            errors.add(new ValidationResultDTO.ValidationErrorItem("search_space", "<oversized>", "search_space payload exceeds 32 KiB limit."));
        } else {
            validateSearchSpaceRanges(request.getProblemType(), space, errors);
        }

        // 3. Search Space Cardinality Estimation (skip loop over invalid range inputs)
        boolean rangesValid = errors.size() == preRangeErrors;
        long estimatedSize = rangesValid ? estimateCardinality(request.getProblemType(), space) : 0L;
        result.setEstimatedSpaceSize(estimatedSize);

        if (rangesValid && request.getStrategy() == SearchStrategy.EXHAUSTIVE && estimatedSize > 1_000_000_000_000L) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(
                    "strategy",
                    "EXHAUSTIVE",
                    "Exhaustive search space exceeds 10^12 instances. Switch to RANDOMIZED or GUIDED strategy, or restrict bounds."
            ));
        } else if (rangesValid && estimatedSize > 100_000_000L && request.getStrategy() == SearchStrategy.EXHAUSTIVE) {
            warnings.add("Large search space (" + estimatedSize + " instances). Search may be terminated early by max_candidates budget.");
        }

        if (errors.isEmpty()) {
            result.setValid(true);
            result.setStatus(ExperimentStatus.VALID);
        } else {
            result.setValid(false);
            result.setStatus(ExperimentStatus.INVALID);
        }
        result.setWarnings(warnings);
        result.setValidationErrors(errors);
        return result;
    }

    private void validateSearchSpaceRanges(ProblemType type, JsonNode space,
                                           List<ValidationResultDTO.ValidationErrorItem> errors) {
        switch (type) {
            case COIN_CHANGE -> {
                boolean okK = validateRange(space, "denomination_count", errors, 1, 50);
                boolean okD = validateRange(space, "denomination_range", errors, 1, 100_000);
                validateRange(space, "target_range", errors, 1, 100_000);
                if (okK && okD) {
                    long kMin = space.get("denomination_count").get("min").asLong();
                    long dSpan = space.get("denomination_range").get("max").asLong()
                            - space.get("denomination_range").get("min").asLong() + 1;
                    if (dSpan < kMin) {
                        errors.add(new ValidationResultDTO.ValidationErrorItem(
                                "denomination_range",
                                String.valueOf(dSpan),
                                "denomination_range span (" + dSpan + ") must be at least denomination_count.min (" + kMin + ")."));
                    }
                }
            }
            case KNAPSACK_01, FRACTIONAL_KNAPSACK -> {
                validateRange(space, "item_count", errors, 1, 50);
                validateRange(space, "weight_range", errors, 1, 100_000);
                validateRange(space, "value_range", errors, 1, 100_000);
                validateRange(space, "capacity_range", errors, 1, 100_000);
            }
            case ACTIVITY_SELECTION -> {
                validateRange(space, "activity_count", errors, 1, 50);
                validateRange(space, "time_range", errors, 0, 100_000);
                validateRange(space, "duration_range", errors, 1, 100_000);
            }
            case HUFFMAN_CODING -> {
                validateRange(space, "symbol_count", errors, 2, 14);
                validateRange(space, "frequency_range", errors, 1, 100_000);
            }
            case SET_COVER -> {
                boolean okU = validateRange(space, "universe_size", errors, 2, 20);
                validateRange(space, "subset_count", errors, 2, 16);
                boolean okS = validateRange(space, "subset_size_range", errors, 1, 20);
                if (okU && okS) {
                    long sMin = space.get("subset_size_range").get("min").asLong();
                    long uMax = space.get("universe_size").get("max").asLong();
                    if (sMin > uMax) {
                        errors.add(new ValidationResultDTO.ValidationErrorItem(
                                "subset_size_range.min",
                                String.valueOf(sMin),
                                "subset_size_range.min (" + sMin + ") cannot exceed universe_size.max (" + uMax + ")."));
                    }
                }
            }
            case BIN_PACKING -> {
                validateRange(space, "item_count", errors, 2, 16);
                boolean okS = validateRange(space, "size_range", errors, 1, 1000);
                boolean okC = validateRange(space, "capacity_range", errors, 1, 1000);
                if (okS && okC) {
                    long sMin = space.get("size_range").get("min").asLong();
                    long cMin = space.get("capacity_range").get("min").asLong();
                    if (cMin < sMin) {
                        errors.add(new ValidationResultDTO.ValidationErrorItem(
                                "capacity_range.min",
                                String.valueOf(cMin),
                                "capacity_range.min (" + cMin + ") must be at least size_range.min (" + sMin + ")."));
                    }
                }
            }
        }
    }

    private boolean validateRange(JsonNode parent, String field, List<ValidationResultDTO.ValidationErrorItem> errors, long hardMin, long hardMax) {
        if (!parent.has(field)) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(field, "missing", "Required range field '" + field + "' is missing."));
            return false;
        }
        JsonNode r = parent.get(field);
        if (!r.isObject() || !r.has("min") || !r.has("max")) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(field, r.toString(), "Range '" + field + "' must specify both 'min' and 'max'."));
            return false;
        }
        JsonNode minNode = r.get("min");
        JsonNode maxNode = r.get("max");
        if (!minNode.isIntegralNumber() || !maxNode.isIntegralNumber()
                || !minNode.canConvertToLong() || !maxNode.canConvertToLong()) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(field, r.toString(), "Range '" + field + "' bounds 'min' and 'max' must be finite integers."));
            return false;
        }
        long min = minNode.asLong();
        long max = maxNode.asLong();
        boolean valid = true;

        if (min > max) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(
                    field,
                    "{min: " + min + ", max: " + max + "}",
                    "Minimum value (" + min + ") cannot exceed maximum value (" + max + ") for range '" + field + "'."
            ));
            valid = false;
        }
        if (min < hardMin) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(
                    field + ".min",
                    String.valueOf(min),
                    "Minimum value (" + min + ") cannot be less than system lower bound " + hardMin + "."
            ));
            valid = false;
        }
        if (max > hardMax) {
            errors.add(new ValidationResultDTO.ValidationErrorItem(
                    field + ".max",
                    String.valueOf(max),
                    "Maximum value (" + max + ") cannot exceed system upper bound " + hardMax + "."
            ));
            valid = false;
        }
        return valid;
    }

    private long estimateCardinality(ProblemType type, JsonNode space) {
        if (space == null || space.isNull()) return 0;
        final long CAP = 1_000_000_000_000L;
        try {
            switch (type) {
                case COIN_CHANGE -> {
                    long kMin = space.path("denomination_count").path("min").asLong(3);
                    long kMax = space.path("denomination_count").path("max").asLong(3);
                    long dSpan = Math.max(0, space.path("denomination_range").path("max").asLong(10) - space.path("denomination_range").path("min").asLong(1) + 1);
                    long tSpan = Math.max(0, space.path("target_range").path("max").asLong(20) - space.path("target_range").path("min").asLong(1) + 1);
                    long combos = 0;
                    for (long k = kMin; k <= kMax; ++k) {
                        combos = Math.min(CAP, combos + nCr(dSpan, k));
                        if (combos >= CAP) break;
                    }
                    if (combos == 0 || tSpan == 0) return 0;
                    return (combos > CAP / tSpan) ? CAP : combos * tSpan;
                }
                case KNAPSACK_01, FRACTIONAL_KNAPSACK -> {
                    long nMax = space.path("item_count").path("max").asLong(4);
                    long wSpan = Math.max(1, space.path("weight_range").path("max").asLong(20) - space.path("weight_range").path("min").asLong(1) + 1);
                    long vSpan = Math.max(1, space.path("value_range").path("max").asLong(50) - space.path("value_range").path("min").asLong(1) + 1);
                    long cSpan = Math.max(1, space.path("capacity_range").path("max").asLong(30) - space.path("capacity_range").path("min").asLong(10) + 1);
                    double itemPairs = (double) wSpan * vSpan;
                    double total = Math.pow(itemPairs, nMax) * cSpan;
                    return (total > 1e12) ? CAP : (long) total;
                }
                case ACTIVITY_SELECTION -> {
                    long nMax = space.path("activity_count").path("max").asLong(4);
                    long tSpan = Math.max(1, space.path("time_range").path("max").asLong(20) - space.path("time_range").path("min").asLong(0) + 1);
                    long dSpan = Math.max(1, space.path("duration_range").path("max").asLong(10) - space.path("duration_range").path("min").asLong(1) + 1);
                    double options = (double) tSpan * dSpan;
                    double total = Math.pow(options, nMax);
                    return (total > 1e12) ? CAP : (long) total;
                }
                case HUFFMAN_CODING -> {
                    long nMax = space.path("symbol_count").path("max").asLong(4);
                    long fSpan = Math.max(1, space.path("frequency_range").path("max").asLong(100) - space.path("frequency_range").path("min").asLong(1) + 1);
                    double total = Math.pow(fSpan, nMax);
                    return (total > 1e12) ? CAP : (long) total;
                }
                case SET_COVER -> {
                    long uMin = space.path("universe_size").path("min").asLong(6);
                    long uMax = space.path("universe_size").path("max").asLong(6);
                    long mMin = space.path("subset_count").path("min").asLong(4);
                    long mMax = space.path("subset_count").path("max").asLong(4);
                    long sMin = space.path("subset_size_range").path("min").asLong(1);
                    long sMax = space.path("subset_size_range").path("max").asLong(6);
                    long total = 0;
                    for (long u = uMin; u <= uMax; ++u) {
                        long perSubset = 0;
                        for (long k = sMin; k <= Math.min(u, sMax); ++k) {
                            perSubset = Math.min(CAP, perSubset + nCr(u, k));
                        }
                        if (perSubset == 0) continue;
                        for (long m = mMin; m <= mMax; ++m) {
                            long ways = (perSubset >= CAP) ? CAP : nCr(perSubset + m - 1, m);
                            total = Math.min(CAP, total + ways);
                            if (total >= CAP) return CAP;
                        }
                    }
                    return total;
                }
                case BIN_PACKING -> {
                    long nMin = space.path("item_count").path("min").asLong(6);
                    long nMax = space.path("item_count").path("max").asLong(6);
                    long sMin = space.path("size_range").path("min").asLong(1);
                    long sMax = space.path("size_range").path("max").asLong(10);
                    long cMin = space.path("capacity_range").path("min").asLong(8);
                    long cMax = space.path("capacity_range").path("max").asLong(12);
                    double total = 0;
                    for (long c = cMin; c <= cMax; ++c) {
                        long effMax = Math.min(sMax, c);
                        if (effMax < sMin) continue;
                        long sSpan = effMax - sMin + 1;
                        for (long n = nMin; n <= nMax; ++n) {
                            total += Math.pow(sSpan, n);
                            if (total >= 1e12) return CAP;
                        }
                    }
                    return (long) total;
                }
            }
        } catch (Exception e) {
            return 0;
        }
        return 0;
    }

    private static long nCr(long n, long r) {
        final long CAP = 1_000_000_000_000L;
        if (r > n) return 0;
        if (r == 0 || r == n) return 1;
        if (r > n / 2) r = n - r;
        double res = 1.0;
        for (long i = 1; i <= r; ++i) {
            res = res * (double) (n - i + 1) / (double) i;
            if (res >= CAP) return CAP;
        }
        return (long) Math.round(res);
    }
}
