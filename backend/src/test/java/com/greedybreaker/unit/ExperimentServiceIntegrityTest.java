package com.greedybreaker.unit;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.dto.engine.EngineOutputDTO;
import com.greedybreaker.dto.response.ExecutionResultDTO;
import com.greedybreaker.exception.EngineExecutionException;
import com.greedybreaker.model.Experiment;
import com.greedybreaker.model.ExperimentConfiguration;
import com.greedybreaker.model.enums.ExperimentStatus;
import com.greedybreaker.model.enums.ProblemType;
import com.greedybreaker.model.enums.SearchMode;
import com.greedybreaker.model.enums.SearchStrategy;
import com.greedybreaker.repository.*;
import com.greedybreaker.service.EngineProcessSupervisor;
import com.greedybreaker.service.ExperimentService;
import com.greedybreaker.service.ProblemRegistryService;
import com.greedybreaker.service.ReproducibilityService;
import com.greedybreaker.validation.ExperimentValidator;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.util.Optional;

import static org.junit.jupiter.api.Assertions.*;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyLong;
import static org.mockito.Mockito.when;

@ExtendWith(MockitoExtension.class)
class ExperimentServiceIntegrityTest {

    @Mock private ExperimentRepository experimentRepository;
    @Mock private ExperimentExecutionRepository executionRepository;
    @Mock private CounterexampleRepository counterexampleRepository;
    @Mock private ForensicReportRepository forensicReportRepository;
    @Mock private ReproducibilityTokenRepository reproducibilityTokenRepository;
    @Mock private ExperimentValidator validator;
    @Mock private EngineProcessSupervisor engineSupervisor;

    private ObjectMapper mapper;
    private ReproducibilityService reproducibilityService;
    private ExperimentService experimentService;

    @BeforeEach
    void setUp() {
        mapper = new ObjectMapper();
        reproducibilityService = new ReproducibilityService(mapper, new ProblemRegistryService());
        experimentService = new ExperimentService(
                experimentRepository,
                executionRepository,
                counterexampleRepository,
                forensicReportRepository,
                reproducibilityTokenRepository,
                validator,
                engineSupervisor,
                reproducibilityService,
                mapper
        );
    }

    private Experiment validCoinChangeExperiment() {
        Experiment exp = new Experiment("exp-tamper-1", "Tamper Check", ProblemType.COIN_CHANGE);
        exp.setStatus(ExperimentStatus.VALID);
        ExperimentConfiguration cfg = new ExperimentConfiguration();
        cfg.setStrategyId("largest_denomination_first");
        cfg.setOracleId("dp_exact");
        cfg.setMode(SearchMode.PROFILE);
        cfg.setStrategy(SearchStrategy.EXHAUSTIVE);
        cfg.setRandomSeed(42L);
        cfg.setMaxCandidates(10L);
        cfg.setMaxTimeMs(5000L);
        cfg.setSearchSpaceJson("{\"denomination_count\":{\"min\":3,\"max\":3},\"denomination_range\":{\"min\":1,\"max\":6},\"target_range\":{\"min\":5,\"max\":6}}");
        exp.setConfiguration(cfg);
        return exp;
    }

    private EngineOutputDTO validOutputFor(Experiment exp) {
        String expectedIntegrity = reproducibilityService.computeIntegrityHash(exp, exp.getConfiguration());
        String expectedDigest = reproducibilityService.computeResultDigest(10L, 0L, 0.0, 0.0, null);
        EngineOutputDTO.EngineSearchResult sr = new EngineOutputDTO.EngineSearchResult();
        sr.setInstancesEvaluated(10L);
        sr.setCounterexamplesFound(0L);
        sr.setWorstGap(0.0);
        sr.setAverageGap(0.0);
        sr.setCoverage("PARTIAL");
        sr.setCoverageRatio(0.25);
        sr.setStatusCode(0);
        sr.setHasCounterexample(false);
        sr.setIntegrityHash(expectedIntegrity);
        sr.setResultDigest(expectedDigest);
        EngineOutputDTO out = new EngineOutputDTO();
        out.setSearchResult(sr);
        return out;
    }

    @Test
    @DisplayName("Backend rejects tampered integrity_hash emitted by engine")
    void rejectsTamperedEngineIntegrityHash() {
        Experiment exp = validCoinChangeExperiment();
        EngineOutputDTO out = validOutputFor(exp);
        String valid = out.getSearchResult().getIntegrityHash();
        out.getSearchResult().setIntegrityHash((valid.startsWith("0") ? "1" : "0") + valid.substring(1));

        when(experimentRepository.findById("exp-tamper-1")).thenReturn(Optional.of(exp));
        when(experimentRepository.save(any())).thenAnswer(i -> i.getArgument(0));
        when(executionRepository.save(any())).thenAnswer(i -> i.getArgument(0));
        when(engineSupervisor.executeEngine(any(), anyLong()))
                .thenReturn(new EngineProcessSupervisor.ProcessExecutionResult(false, 0, out, "", "", 12.0));

        assertThrows(EngineExecutionException.class, () -> experimentService.runExperiment("exp-tamper-1"));
    }

    @Test
    @DisplayName("Backend rejects tampered result_digest emitted by engine")
    void rejectsTamperedEngineResultDigest() {
        Experiment exp = validCoinChangeExperiment();
        EngineOutputDTO out = validOutputFor(exp);
        String valid = out.getSearchResult().getResultDigest();
        out.getSearchResult().setResultDigest((valid.startsWith("0") ? "1" : "0") + valid.substring(1));

        when(experimentRepository.findById("exp-tamper-1")).thenReturn(Optional.of(exp));
        when(experimentRepository.save(any())).thenAnswer(i -> i.getArgument(0));
        when(executionRepository.save(any())).thenAnswer(i -> i.getArgument(0));
        when(engineSupervisor.executeEngine(any(), anyLong()))
                .thenReturn(new EngineProcessSupervisor.ProcessExecutionResult(false, 0, out, "", "", 12.0));

        assertThrows(EngineExecutionException.class, () -> experimentService.runExperiment("exp-tamper-1"));
    }

    @Test
    @DisplayName("Backend fails closed when engine omits or blanks integrity_hash or result_digest")
    void rejectsMissingOrBlankHashes() {
        Experiment exp = validCoinChangeExperiment();
        when(experimentRepository.findById("exp-tamper-1")).thenReturn(Optional.of(exp));
        when(experimentRepository.save(any())).thenAnswer(i -> i.getArgument(0));
        when(executionRepository.save(any())).thenAnswer(i -> i.getArgument(0));

        EngineOutputDTO blankIntegrity = validOutputFor(exp);
        blankIntegrity.getSearchResult().setIntegrityHash("");
        when(engineSupervisor.executeEngine(any(), anyLong()))
                .thenReturn(new EngineProcessSupervisor.ProcessExecutionResult(false, 0, blankIntegrity, "", "", 5.0));
        assertThrows(EngineExecutionException.class, () -> experimentService.runExperiment("exp-tamper-1"));

        EngineOutputDTO nullDigest = validOutputFor(exp);
        nullDigest.getSearchResult().setResultDigest(null);
        when(engineSupervisor.executeEngine(any(), anyLong()))
                .thenReturn(new EngineProcessSupervisor.ProcessExecutionResult(false, 0, nullDigest, "", "", 5.0));
        assertThrows(EngineExecutionException.class, () -> experimentService.runExperiment("exp-tamper-1"));
    }

    @Test
    @DisplayName("Backend maps process timeout and engine TIMED_OUT code to TIMED_OUT state cleanly")
    void mapsTimeoutPathsCleanly() {
        Experiment expProcessTimeout = validCoinChangeExperiment();
        when(experimentRepository.findById("exp-tamper-1")).thenReturn(Optional.of(expProcessTimeout));
        when(experimentRepository.save(any())).thenAnswer(i -> i.getArgument(0));
        when(executionRepository.save(any())).thenAnswer(i -> i.getArgument(0));
        when(engineSupervisor.executeEngine(any(), anyLong()))
                .thenReturn(new EngineProcessSupervisor.ProcessExecutionResult(true, -1, null, "", "", 7000.0));

        ExecutionResultDTO procTimedOut = experimentService.runExperiment("exp-tamper-1");
        assertEquals(ExperimentStatus.TIMED_OUT, procTimedOut.getStatus());

        Experiment expEngineTimeout = validCoinChangeExperiment();
        EngineOutputDTO out = validOutputFor(expEngineTimeout);
        out.getSearchResult().setStatusCode(5);
        out.getSearchResult().setCoverage("PARTIAL");
        when(experimentRepository.findById("exp-tamper-1")).thenReturn(Optional.of(expEngineTimeout));
        when(engineSupervisor.executeEngine(any(), anyLong()))
                .thenReturn(new EngineProcessSupervisor.ProcessExecutionResult(false, 0, out, "", "", 5000.0));

        ExecutionResultDTO engTimedOut = experimentService.runExperiment("exp-tamper-1");
        assertEquals(ExperimentStatus.TIMED_OUT, engTimedOut.getStatus());
        assertEquals("PARTIAL", engTimedOut.getSearchResult().getCoverage());
    }
}
