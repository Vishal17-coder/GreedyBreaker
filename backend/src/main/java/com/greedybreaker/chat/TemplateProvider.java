package com.greedybreaker.chat;

import com.greedybreaker.dto.request.ChatMessageDTO;
import com.greedybreaker.model.enums.ExperimentStatus;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import org.springframework.stereotype.Component;

/**
 * Deterministic, zero-network explanation generator derived exclusively from
 * stored experiment, counterexample, and forensic trace data.
 */
@Component
public class TemplateProvider implements ExplanationProvider {

    public static final String TEMPLATE_SOURCE = "TEMPLATE";
    public static final String TEMPLATE_DISCLAIMER =
            "Deterministic explanation from stored forensics data, not a mathematical proof";

    @Override
    public String id() {
        return "template";
    }

    @Override
    public boolean isConfigured() {
        return true;
    }

    @Override
    public ProviderResult explain(
            GroundedExperimentContext ctx,
            String fixedSystemPrompt,
            String delimitedDataBlock,
            List<ChatMessageDTO> messages) {
        return new ProviderResult(buildPlainExplanation(ctx), TEMPLATE_SOURCE);
    }

    public String buildPlainExplanation(GroundedExperimentContext ctx) {
        ExperimentStatus status = ctx.status();
        if (status == null) {
            return "Experiment status is unavailable.";
        }

        return switch (status) {
            case COMPLETED -> buildCounterexampleExplanation(ctx);
            case NO_COUNTEREXAMPLE -> buildNoCounterexampleExplanation(ctx);
            case SEARCH_INCOMPLETE -> String.format(Locale.ROOT,
                    "Search incomplete for %s (%s vs %s): evaluated %d of %d bounded instances (%.2f%%, coverage=%s) before hitting the candidate cap.",
                    ctx.problemType(), ctx.strategyId(), ctx.oracleId(),
                    ctx.instancesEvaluated(), ctx.spaceSize(), ctx.coverageRatio() * 100.0, ctx.coverage());
            case TIMED_OUT -> String.format(Locale.ROOT,
                    "Execution timed out for %s (%s) after evaluating %d instances in %.1f ms (coverage=%s, %.2f%% of bounded space).",
                    ctx.problemType(), ctx.strategyId(),
                    ctx.instancesEvaluated(), ctx.elapsedTimeMs(), ctx.coverage(), ctx.coverageRatio() * 100.0);
            case FAILED -> "Engine execution failed for " + ctx.problemType()
                    + " (" + ctx.strategyId() + "). No verified counterexample or forensic trace is available.";
            case INVALID -> "Configuration validation failed for " + ctx.problemType()
                    + " (" + ctx.strategyId() + "); the engine was not executed.";
            case CANCELLED -> "Experiment was cancelled prior to completion.";
            default -> "Experiment is currently in non-terminal state " + status.name()
                    + "; results and forensic traces are not yet available.";
        };
    }

    public List<String> buildStructuredSections(GroundedExperimentContext ctx) {
        List<String> sections = new ArrayList<>();
        sections.add(String.format(Locale.ROOT,
                "Configuration: problem=%s (%s), greedy=%s, oracle=%s, mode=%s, search=%s, seed=%d",
                ctx.problemType(), ctx.objective(), ctx.strategyId(), ctx.oracleId(),
                ctx.searchMode(), ctx.searchStrategy(), ctx.randomSeed()));

        if (ctx.hasExecution()) {
            sections.add(String.format(Locale.ROOT,
                    "Search Coverage: evaluated %d / %d instances (%.2f%%, coverage=%s), counterexamples=%d, worst_gap=%.4f",
                    ctx.instancesEvaluated(), ctx.spaceSize(), ctx.coverageRatio() * 100.0,
                    ctx.coverage(), ctx.counterexamplesFound(), ctx.worstGap()));
        }
        if (ctx.hasCounterexample()) {
            sections.add(String.format(Locale.ROOT,
                    "Minimal Witness: %s | greedy=%s vs exact=%s (gap=%s, %.2f%% suboptimality)",
                    ctx.minimalInstanceJson() != null ? ctx.minimalInstanceJson() : "{}",
                    formatVal(ctx.greedyValue()), formatVal(ctx.optimalValue()),
                    formatVal(ctx.absoluteGap()), ctx.failurePercent() != null ? ctx.failurePercent() : 0.0));
        }
        if (ctx.divergenceStepIndex() != null) {
            sections.add(String.format(Locale.ROOT,
                    "Forensic Divergence (Step %d): greedy took '%s', optimal alternative is '%s'. Consequence: %s",
                    ctx.divergenceStepIndex(),
                    ctx.criticalGreedyAction(),
                    ctx.optimalAlternativeAction(),
                    ctx.causalConsequence()));
        }
        return sections;
    }

    private String buildCounterexampleExplanation(GroundedExperimentContext ctx) {
        if (!ctx.hasCounterexample()) {
            return String.format(Locale.ROOT,
                    "Experiment %s (%s) completed across %d evaluated instances, but no counterexample entity was persisted.",
                    ctx.experimentId(), ctx.problemType(), ctx.instancesEvaluated());
        }

        StringBuilder sb = new StringBuilder();
        sb.append(String.format(Locale.ROOT,
                "Greedy heuristic '%s' failed on %s instance %s.",
                ctx.strategyId(), ctx.problemType(),
                ctx.minimalInstanceJson() != null ? ctx.minimalInstanceJson() : "{}"));

        String greedySel = ctx.greedyItemsSelected() != null && !ctx.greedyItemsSelected().isEmpty()
                ? ctx.greedyItemsSelected().toString()
                : (ctx.greedySolutionDescription() != null ? ctx.greedySolutionDescription() : "");
        String oracleSel = ctx.oracleItemsSelected() != null && !ctx.oracleItemsSelected().isEmpty()
                ? ctx.oracleItemsSelected().toString()
                : (ctx.oracleSolutionDescription() != null ? ctx.oracleSolutionDescription() : "");

        sb.append(String.format(Locale.ROOT,
                " Greedy achieved %s%s, whereas exact oracle '%s' achieved %s%s (absolute gap=%s, %.1f%% suboptimality).",
                formatVal(ctx.greedyValue()),
                greedySel.isBlank() ? "" : " " + greedySel,
                ctx.oracleId(),
                formatVal(ctx.optimalValue()),
                oracleSel.isBlank() ? "" : " " + oracleSel,
                formatVal(ctx.absoluteGap()),
                ctx.failurePercent() != null ? ctx.failurePercent() : 0.0));

        if (ctx.divergenceStepIndex() != null) {
            String stepOrdinal = ctx.divergenceStepIndex() == 0
                    ? "the first choice (step 0)"
                    : "step " + ctx.divergenceStepIndex();
            sb.append(String.format(Locale.ROOT,
                    " The divergence occurred at %s: greedy chose '%s' instead of optimal '%s'. %s",
                    stepOrdinal,
                    safeText(ctx.criticalGreedyAction()),
                    safeText(ctx.optimalAlternativeAction()),
                    safeText(ctx.causalConsequence())));
        }
        return sb.toString().trim();
    }

    private String buildNoCounterexampleExplanation(GroundedExperimentContext ctx) {
        return String.format(Locale.ROOT,
                "No counterexample was discovered for %s using greedy strategy '%s' verified by exact oracle '%s' across %d evaluated candidates (coverage=%s, %.2f%% of bounded space). This empirical check within configured bounds does not prove correctness for unbounded inputs.",
                ctx.problemType(), ctx.strategyId(), ctx.oracleId(),
                ctx.instancesEvaluated(), ctx.coverage(), ctx.coverageRatio() * 100.0);
    }

    private static String formatVal(Double val) {
        if (val == null) return "N/A";
        if (Math.floor(val) == val && Math.abs(val) < 1e12) {
            return Long.toString(val.longValue());
        }
        return String.format(Locale.ROOT, "%.4f", val);
    }

    private static String safeText(String s) {
        return s == null ? "" : s.trim();
    }
}
