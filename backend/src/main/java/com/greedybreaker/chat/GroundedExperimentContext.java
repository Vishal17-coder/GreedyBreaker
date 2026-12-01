package com.greedybreaker.chat;

import com.greedybreaker.model.enums.ExperimentStatus;
import java.util.List;

/**
 * Immutable snapshot of strictly structured engine & experiment fields loaded
 * from persistence. Free-text user labels (experiment name/description) are
 * deliberately omitted to prevent stored prompt injection.
 */
public record GroundedExperimentContext(
        String experimentId,
        String problemType,
        String objective,
        ExperimentStatus status,
        String strategyId,
        String oracleId,
        String searchMode,
        String searchStrategy,
        long randomSeed,
        long maxCandidates,
        long maxTimeMs,
        String searchSpaceJson,
        boolean hasExecution,
        long instancesEvaluated,
        long spaceSize,
        long counterexamplesFound,
        double failureRate,
        double worstGap,
        double averageGap,
        double elapsedTimeMs,
        String coverage,
        double coverageRatio,
        boolean hasCounterexample,
        String minimalInstanceJson,
        Double greedyValue,
        Double optimalValue,
        Double absoluteGap,
        Double relativeGap,
        Double failurePercent,
        List<Object> greedyItemsSelected,
        List<Object> oracleItemsSelected,
        String greedySolutionDescription,
        String oracleSolutionDescription,
        String oracleMethod,
        Long divergenceStepIndex,
        String criticalGreedyAction,
        String optimalAlternativeAction,
        String causalConsequence,
        String evidenceConfidence,
        int traceStepCount
) {
    public String toDelimitedDataBlock(int maxChars) {
        StringBuilder sb = new StringBuilder();
        sb.append("<<<STORED_ENGINE_DATA>>>\n");
        sb.append("experiment_id=").append(experimentId).append('\n');
        sb.append("problem_type=").append(problemType).append('\n');
        sb.append("objective=").append(objective).append('\n');
        sb.append("status=").append(status != null ? status.name() : "UNKNOWN").append('\n');
        sb.append("strategy_id=").append(strategyId).append('\n');
        sb.append("oracle_id=").append(oracleId).append('\n');
        sb.append("mode=").append(searchMode).append('\n');
        sb.append("search_strategy=").append(searchStrategy).append('\n');
        sb.append("random_seed=").append(randomSeed).append('\n');
        sb.append("max_candidates=").append(maxCandidates).append('\n');
        sb.append("max_time_ms=").append(maxTimeMs).append('\n');
        sb.append("search_space=").append(safeLine(searchSpaceJson != null ? searchSpaceJson : "{}")).append('\n');
        if (hasExecution) {
            sb.append("instances_evaluated=").append(instancesEvaluated).append('\n');
            sb.append("space_size=").append(spaceSize).append('\n');
            sb.append("counterexamples_found=").append(counterexamplesFound).append('\n');
            sb.append("failure_rate=").append(failureRate).append('\n');
            sb.append("worst_gap=").append(worstGap).append('\n');
            sb.append("average_gap=").append(averageGap).append('\n');
            sb.append("elapsed_time_ms=").append(elapsedTimeMs).append('\n');
            sb.append("coverage=").append(coverage).append('\n');
            sb.append("coverage_ratio=").append(coverageRatio).append('\n');
        }
        if (hasCounterexample) {
            sb.append("minimal_instance=").append(minimalInstanceJson != null ? minimalInstanceJson : "{}").append('\n');
            sb.append("greedy_value=").append(greedyValue).append('\n');
            sb.append("optimal_value=").append(optimalValue).append('\n');
            sb.append("absolute_gap=").append(absoluteGap).append('\n');
            sb.append("failure_percent=").append(failurePercent).append('\n');
            if (greedyItemsSelected != null && !greedyItemsSelected.isEmpty()) {
                sb.append("greedy_selected=").append(greedyItemsSelected).append('\n');
            }
            if (oracleItemsSelected != null && !oracleItemsSelected.isEmpty()) {
                sb.append("optimal_selected=").append(oracleItemsSelected).append('\n');
            }
            if (oracleMethod != null) {
                sb.append("oracle_method=").append(oracleMethod).append('\n');
            }
        }
        if (divergenceStepIndex != null) {
            sb.append("divergence_step_index=").append(divergenceStepIndex).append('\n');
            sb.append("critical_greedy_action=").append(safeLine(criticalGreedyAction)).append('\n');
            sb.append("optimal_alternative_action=").append(safeLine(optimalAlternativeAction)).append('\n');
            sb.append("causal_consequence=").append(safeLine(causalConsequence)).append('\n');
            sb.append("evidence_confidence=").append(evidenceConfidence).append('\n');
            sb.append("trace_steps=").append(traceStepCount).append('\n');
        }
        sb.append("<<<END_STORED_ENGINE_DATA>>>");
        String raw = sb.toString();
        if (maxChars > 64 && raw.length() > maxChars) {
            return raw.substring(0, maxChars - 32) + "\n<<<END_STORED_ENGINE_DATA>>>";
        }
        return raw;
    }

    private static String safeLine(String s) {
        if (s == null) return "";
        return s.replace('\r', ' ')
                .replace('\n', ' ')
                .replace("<<<", "[")
                .replace(">>>", "]")
                .trim();
    }
}
