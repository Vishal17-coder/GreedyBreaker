package com.greedybreaker.chat;

import com.fasterxml.jackson.core.type.TypeReference;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.dto.engine.EngineOutputDTO;
import com.greedybreaker.exception.ResourceNotFoundException;
import com.greedybreaker.model.Counterexample;
import com.greedybreaker.model.Experiment;
import com.greedybreaker.model.ExperimentConfiguration;
import com.greedybreaker.model.ExperimentExecution;
import com.greedybreaker.model.ForensicReportEntity;
import com.greedybreaker.repository.CounterexampleRepository;
import com.greedybreaker.repository.ExperimentExecutionRepository;
import com.greedybreaker.repository.ExperimentRepository;
import com.greedybreaker.repository.ForensicReportRepository;
import com.greedybreaker.service.ProblemRegistryService;
import java.util.Collections;
import java.util.List;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

/**
 * Loads stored engine & persistence records strictly by experimentId, ensuring
 * only structured algorithmic data reaches explainers (never user names/labels).
 */
@Service
public class ChatContextBuilder {

    private final ExperimentRepository experimentRepository;
    private final ExperimentExecutionRepository executionRepository;
    private final CounterexampleRepository counterexampleRepository;
    private final ForensicReportRepository forensicReportRepository;
    private final ProblemRegistryService problemRegistryService;
    private final ObjectMapper objectMapper;

    public ChatContextBuilder(ExperimentRepository experimentRepository,
                              ExperimentExecutionRepository executionRepository,
                              CounterexampleRepository counterexampleRepository,
                              ForensicReportRepository forensicReportRepository,
                              ProblemRegistryService problemRegistryService,
                              ObjectMapper objectMapper) {
        this.experimentRepository = experimentRepository;
        this.executionRepository = executionRepository;
        this.counterexampleRepository = counterexampleRepository;
        this.forensicReportRepository = forensicReportRepository;
        this.problemRegistryService = problemRegistryService;
        this.objectMapper = objectMapper;
    }

    @Transactional(readOnly = true)
    public GroundedExperimentContext build(String experimentId) {
        Experiment exp = experimentRepository.findById(experimentId)
                .orElseThrow(() -> new ResourceNotFoundException("Experiment not found with ID: " + experimentId));

        ExperimentConfiguration cfg = exp.getConfiguration();
        String problemId = exp.getProblemType().getId();
        String objective = problemRegistryService.findProblemById(problemId)
                .map(p -> p.getObjective())
                .orElse("OPTIMIZE");

        String strategyId = cfg != null ? cfg.getStrategyId() : "default";
        String oracleId = cfg != null ? cfg.getOracleId() : "default";
        String mode = cfg != null && cfg.getMode() != null ? cfg.getMode().getValue() : "ANY";
        String strategy = cfg != null && cfg.getStrategy() != null ? cfg.getStrategy().getValue() : "EXHAUSTIVE";
        long seed = cfg != null ? cfg.getRandomSeed() : 42L;
        long maxCand = cfg != null ? cfg.getMaxCandidates() : 1000L;
        long maxTime = cfg != null ? cfg.getMaxTimeMs() : 5000L;
        String searchSpaceJson = cfg != null ? cfg.getSearchSpaceJson() : "{}";

        ExperimentExecution exec = executionRepository.findFirstByExperimentIdOrderByStartedAtDesc(experimentId)
                .orElse(null);

        if (exec == null) {
            return new GroundedExperimentContext(
                    exp.getId(), problemId, objective, exp.getStatus(),
                    strategyId, oracleId, mode, strategy, seed, maxCand, maxTime, searchSpaceJson,
                    false, 0L, 0L, 0L, 0.0, 0.0, 0.0, 0.0, "PARTIAL", 0.0,
                    false, null, null, null, null, null, null,
                    Collections.emptyList(), Collections.emptyList(), null, null, null,
                    null, null, null, null, null, 0
            );
        }

        EngineOutputDTO.EngineSearchResult sr = parseSearchResult(exec.getRawResultJson());
        long spaceSize = sr != null
                ? (sr.getSpaceSize() != null ? sr.getSpaceSize() : sr.getEstimatedSpaceSize())
                : exec.getInstancesEvaluated();

        Counterexample ce = counterexampleRepository.findByExecutionId(exec.getId()).orElse(null);
        ForensicReportEntity fr = forensicReportRepository.findByExecutionId(exec.getId()).orElse(null);

        boolean isMinimized = ce != null && ce.getReductionSteps() > 0;
        List<Object> frGreedyItems = parseItemList(fr != null ? fr.getGreedyItemsJson() : null);
        List<Object> frOracleItems = parseItemList(fr != null ? fr.getOracleItemsJson() : null);

        List<Object> greedyItems = frGreedyItems != null
                ? frGreedyItems
                : (!isMinimized && sr != null && sr.getBestGreedy() != null && sr.getBestGreedy().getItemsSelected() != null
                        ? sr.getBestGreedy().getItemsSelected()
                        : Collections.emptyList());
        List<Object> oracleItems = frOracleItems != null
                ? frOracleItems
                : (!isMinimized && sr != null && sr.getBestOracle() != null && sr.getBestOracle().getItemsSelected() != null
                        ? sr.getBestOracle().getItemsSelected()
                        : Collections.emptyList());
        String greedyDesc = (fr != null && fr.getGreedySolution() != null)
                ? fr.getGreedySolution()
                : (!isMinimized && sr != null && sr.getBestGreedy() != null ? sr.getBestGreedy().getSolutionDescription() : null);
        String oracleDesc = (fr != null && fr.getOptimalSolution() != null)
                ? fr.getOptimalSolution()
                : (!isMinimized && sr != null && sr.getBestOracle() != null ? sr.getBestOracle().getSolutionDescription() : null);
        String oracleMethod = (fr != null && fr.getOptimalMethod() != null)
                ? fr.getOptimalMethod()
                : (sr != null && sr.getBestOracle() != null ? sr.getBestOracle().getOracleMethod() : null);

        int traceCount = parseTraceStepCount(fr);

        return new GroundedExperimentContext(
                exp.getId(), problemId, objective, exp.getStatus(),
                strategyId, oracleId, mode, strategy, seed, maxCand, maxTime, searchSpaceJson,
                true, exec.getInstancesEvaluated(), spaceSize, exec.getCounterexamplesFound(),
                exec.getFailureRate(), exec.getWorstGap(), exec.getAverageGap(), exec.getElapsedTimeMs(),
                exec.getCoverage() != null ? exec.getCoverage().name() : "PARTIAL",
                exec.getCoverageRatio(),
                ce != null,
                ce != null ? ce.getMinimalInstanceJson() : null,
                ce != null ? ce.getGreedyValue() : null,
                ce != null ? ce.getOptimalValue() : null,
                ce != null ? ce.getAbsoluteGap() : null,
                ce != null ? ce.getRelativeGap() : null,
                ce != null ? ce.getFailurePercent() : null,
                greedyItems,
                oracleItems,
                greedyDesc,
                oracleDesc,
                oracleMethod,
                fr != null ? Long.valueOf(fr.getDivergenceStepIndex()) : null,
                fr != null ? fr.getCriticalGreedyAction() : null,
                fr != null ? fr.getOptimalAlternativeAction() : null,
                fr != null ? fr.getCausalConsequence() : null,
                fr != null ? fr.getEvidenceConfidence() : null,
                traceCount
        );
    }

    private EngineOutputDTO.EngineSearchResult parseSearchResult(String rawJson) {
        if (rawJson == null || rawJson.isBlank()) return null;
        try {
            return objectMapper.readValue(rawJson, EngineOutputDTO.EngineSearchResult.class);
        } catch (Exception ignored) {
            return null;
        }
    }

    private int parseTraceStepCount(ForensicReportEntity fr) {
        if (fr == null || fr.getTraceStepsJson() == null || fr.getTraceStepsJson().isBlank()) return 0;
        try {
            EngineOutputDTO.EngineTrace trace = objectMapper.readValue(fr.getTraceStepsJson(), EngineOutputDTO.EngineTrace.class);
            return trace != null && trace.getSteps() != null ? trace.getSteps().size() : 0;
        } catch (Exception ignored) {
            return 0;
        }
    }

    private List<Object> parseItemList(String json) {
        if (json == null || json.isBlank()) return null;
        try {
            return objectMapper.readValue(json, new TypeReference<List<Object>>() {});
        } catch (Exception ignored) {
            return null;
        }
    }
}
