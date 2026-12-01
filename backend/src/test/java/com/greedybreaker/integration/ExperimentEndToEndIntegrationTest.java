package com.greedybreaker.integration;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.dto.request.CreateExperimentRequest;
import com.greedybreaker.dto.response.*;
import com.greedybreaker.model.enums.ExperimentStatus;
import com.greedybreaker.model.enums.ProblemType;
import com.greedybreaker.model.enums.SearchCoverage;
import com.greedybreaker.model.enums.SearchMode;
import com.greedybreaker.model.enums.SearchStrategy;
import com.greedybreaker.repository.ExperimentExecutionRepository;
import com.greedybreaker.repository.ExperimentRepository;
import com.greedybreaker.service.ReproducibilityService;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.MethodOrderer;
import org.junit.jupiter.api.Order;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.TestMethodOrder;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.boot.test.web.client.TestRestTemplate;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.jdbc.core.JdbcTemplate;

import static org.junit.jupiter.api.Assertions.*;

@SpringBootTest(webEnvironment = SpringBootTest.WebEnvironment.RANDOM_PORT)
@TestMethodOrder(MethodOrderer.OrderAnnotation.class)
class ExperimentEndToEndIntegrationTest {

    @Autowired
    private TestRestTemplate restTemplate;

    @Autowired
    private ObjectMapper objectMapper;

    @Autowired
    private JdbcTemplate jdbcTemplate;

    @Autowired
    private ExperimentExecutionRepository executionRepository;

    @Autowired
    private ExperimentRepository experimentRepository;

    @Autowired
    private ReproducibilityService reproducibilityService;

    @Test
    @Order(1)
    @DisplayName("E2E: Problem Registry endpoints return supported problem families")
    void testProblemRegistry() {
        ResponseEntity<ProblemMetadataDTO[]> response =
                restTemplate.getForEntity("/api/v1/problems", ProblemMetadataDTO[].class);

        assertEquals(HttpStatus.OK, response.getStatusCode());
        assertNotNull(response.getBody());
        assertTrue(response.getBody().length >= 5);

        // Fetch single problem
        ResponseEntity<ProblemMetadataDTO> single =
                restTemplate.getForEntity("/api/v1/problems/coin_change", ProblemMetadataDTO.class);
        assertEquals(HttpStatus.OK, single.getStatusCode());
        assertNotNull(single.getBody());
        assertEquals("coin_change", single.getBody().getId());
        assertEquals("MINIMIZE", single.getBody().getObjective());
    }

    @Test
    @Order(2)
    @DisplayName("E2E: Coin Change canonical counterexample discovery, minimization, forensics, and reproduction")
    void testCoinChangeDiscoveryPipeline() throws Exception {
        // 1. Create Experiment
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Coin Change Integration Test");
        req.setProblemType(ProblemType.COIN_CHANGE);
        req.setStrategyId("largest_denomination_first");
        req.setOracleId("dp_exact");
        req.setMode(SearchMode.ANY);
        req.setStrategy(SearchStrategy.EXHAUSTIVE);
        req.setMaxCandidates(100L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "denomination_count": { "min": 3, "max": 3 },
                "denomination_range": { "min": 1, "max": 4 },
                "target_range": { "min": 6, "max": 6 }
            }
        """));

        ResponseEntity<ExperimentSummaryDTO> createRes =
                restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class);
        assertEquals(HttpStatus.CREATED, createRes.getStatusCode());
        assertNotNull(createRes.getBody());
        String expId = createRes.getBody().getId();

        // 2. Validate Experiment
        ResponseEntity<ValidationResultDTO> valRes =
                restTemplate.postForEntity("/api/v1/experiments/" + expId + "/validate", null, ValidationResultDTO.class);
        assertEquals(HttpStatus.OK, valRes.getStatusCode());
        assertTrue(valRes.getBody().isValid());
        assertEquals(ExperimentStatus.VALID, valRes.getBody().getStatus());

        // 3. Execute Experiment Run (Calls C++ Engine)
        ResponseEntity<ExecutionResultDTO> runRes =
                restTemplate.postForEntity("/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class);
        assertEquals(HttpStatus.OK, runRes.getStatusCode());
        assertNotNull(runRes.getBody());
        assertEquals(ExperimentStatus.COMPLETED, runRes.getBody().getStatus());
        assertTrue(runRes.getBody().getSearchResult().isHasCounterexample());
        assertEquals(3.0, runRes.getBody().getSearchResult().getBestGreedy().getObjectiveValue());
        assertEquals(2.0, runRes.getBody().getSearchResult().getBestOracle().getOptimalValue());

        // 4. Retrieve Status
        ResponseEntity<ExecutionStatusDTO> statusRes =
                restTemplate.getForEntity("/api/v1/experiments/" + expId + "/status", ExecutionStatusDTO.class);
        assertEquals(HttpStatus.OK, statusRes.getStatusCode());
        assertEquals(ExperimentStatus.COMPLETED, statusRes.getBody().getStatus());
        assertEquals(1, statusRes.getBody().getCounterexamplesFound());

        // 5. Retrieve Counterexample Details
        ResponseEntity<CounterexampleDTO> ceRes =
                restTemplate.getForEntity("/api/v1/experiments/" + expId + "/counterexamples", CounterexampleDTO.class);
        assertEquals(HttpStatus.OK, ceRes.getStatusCode());
        assertTrue(ceRes.getBody().isHasCounterexample());
        assertEquals(3.0, ceRes.getBody().getFinalVerification().getGreedyValue());
        assertEquals(2.0, ceRes.getBody().getFinalVerification().getOptimalValue());
        assertEquals("Smallest verified counterexample under the configured ordering",
                ceRes.getBody().getMinimalityStatus());

        // 6. Retrieve Forensic Report
        ResponseEntity<ForensicReportDTO> frRes =
                restTemplate.getForEntity("/api/v1/experiments/" + expId + "/forensics", ForensicReportDTO.class);
        assertEquals(HttpStatus.OK, frRes.getStatusCode());
        assertEquals("coin_change", frRes.getBody().getProblemType());
        assertEquals(0, frRes.getBody().getDivergenceStepIndex());
        assertEquals("HIGH_CONFIDENCE_EVIDENCE", frRes.getBody().getEvidenceConfidence());
        assertNotNull(frRes.getBody().getGreedyTrace());

        // 7. Reproduce Experiment
        ResponseEntity<ReproductionResultDTO> reproRes =
                restTemplate.postForEntity("/api/v1/experiments/" + expId + "/reproduce", null, ReproductionResultDTO.class);
        assertEquals(HttpStatus.CREATED, reproRes.getStatusCode());
        assertNotNull(reproRes.getBody());
        assertTrue(reproRes.getBody().isDeterministicMatch());
        assertNotEquals(expId, reproRes.getBody().getReproductionExperimentId());
        assertEquals(expId, reproRes.getBody().getOriginalExperimentId());
    }

    @Test
    @Order(3)
    @DisplayName("E2E: 0/1 Knapsack live randomized discovery and minimization")
    void testKnapsack01RandomizedDiscovery() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Knapsack 0/1 Randomized Search");
        req.setProblemType(ProblemType.KNAPSACK_01);
        req.setStrategyId("value_density_descending");
        req.setOracleId("dp_exact");
        req.setMode(SearchMode.ANY);
        req.setStrategy(SearchStrategy.RANDOMIZED);
        req.setRandomSeed(12345L);
        req.setMaxCandidates(500L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "item_count": { "min": 3, "max": 4 },
                "weight_range": { "min": 1, "max": 20 },
                "value_range": { "min": 1, "max": 50 },
                "capacity_range": { "min": 10, "max": 30 }
            }
        """));

        // Create & Run directly
        ResponseEntity<ExperimentSummaryDTO> createRes =
                restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class);
        String expId = createRes.getBody().getId();

        ResponseEntity<ExecutionResultDTO> runRes =
                restTemplate.postForEntity("/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class);
        assertEquals(HttpStatus.OK, runRes.getStatusCode());
        assertEquals(ExperimentStatus.COMPLETED, runRes.getBody().getStatus());
        assertTrue(runRes.getBody().getSearchResult().isHasCounterexample());

        // Verify Counterexample and Minimization
        ResponseEntity<CounterexampleDTO> ceRes =
                restTemplate.getForEntity("/api/v1/experiments/" + expId + "/counterexamples", CounterexampleDTO.class);
        assertEquals(HttpStatus.OK, ceRes.getStatusCode());
        assertTrue(ceRes.getBody().getReductionSteps() >= 1);
        assertTrue(ceRes.getBody().getReductionPercent() > 0.0);
        assertEquals("Smallest verified counterexample under the configured ordering",
                ceRes.getBody().getMinimalityStatus());

        // Verify Forensics
        ResponseEntity<ForensicReportDTO> frRes =
                restTemplate.getForEntity("/api/v1/experiments/" + expId + "/forensics", ForensicReportDTO.class);
        assertEquals(HttpStatus.OK, frRes.getStatusCode());
        assertTrue(frRes.getBody().getDivergenceStepIndex() >= 0);
        assertEquals("HIGH_CONFIDENCE_EVIDENCE", frRes.getBody().getEvidenceConfidence());
    }

    @Test
    @Order(4)
    @DisplayName("E2E: Activity Selection Earliest Finish Time yields NO_COUNTEREXAMPLE")
    void testActivitySelectionNoCounterexample() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Activity Selection Optimal Invariance");
        req.setProblemType(ProblemType.ACTIVITY_SELECTION);
        req.setStrategyId("earliest_finish_time");
        req.setOracleId("dp_exact");
        req.setMode(SearchMode.PROFILE);
        req.setStrategy(SearchStrategy.RANDOMIZED);
        req.setRandomSeed(777L);
        req.setMaxCandidates(100L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "activity_count": { "min": 3, "max": 5 },
                "time_range": { "min": 0, "max": 20 },
                "duration_range": { "min": 1, "max": 10 }
            }
        """));

        ResponseEntity<ExperimentSummaryDTO> createRes =
                restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class);
        String expId = createRes.getBody().getId();

        ResponseEntity<ExecutionResultDTO> runRes =
                restTemplate.postForEntity("/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class);
        assertEquals(HttpStatus.OK, runRes.getStatusCode());
        assertEquals(ExperimentStatus.NO_COUNTEREXAMPLE, runRes.getBody().getStatus());
        assertFalse(runRes.getBody().getSearchResult().isHasCounterexample());
        assertEquals(0, runRes.getBody().getSearchResult().getCounterexamplesFound());
    }

    @Test
    @Order(5)
    @DisplayName("E2E: Invalid range configuration is rejected with HTTP 422")
    void testInvalidConfigurationRejection() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Invalid Range Test");
        req.setProblemType(ProblemType.COIN_CHANGE);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "denomination_count": { "min": 3, "max": 3 },
                "denomination_range": { "min": 10, "max": 2 },
                "target_range": { "min": 1, "max": 10 }
            }
        """));

        ResponseEntity<ExperimentSummaryDTO> createRes =
                restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class);
        String expId = createRes.getBody().getId();

        ResponseEntity<ValidationResultDTO> valRes =
                restTemplate.postForEntity("/api/v1/experiments/" + expId + "/validate", null, ValidationResultDTO.class);
        assertEquals(HttpStatus.UNPROCESSABLE_ENTITY, valRes.getStatusCode());
        assertFalse(valRes.getBody().isValid());
        assertEquals(ExperimentStatus.INVALID, valRes.getBody().getStatus());
    }

    @Test
    @Order(6)
    @DisplayName("E2E: Non-existent experiment returns HTTP 404")
    void testNonExistentExperimentReturns404() {
        ResponseEntity<ErrorResponseDTO> response =
                restTemplate.getForEntity("/api/v1/experiments/exp-non-existent-xyz", ErrorResponseDTO.class);
        assertEquals(HttpStatus.NOT_FOUND, response.getStatusCode());
    }

    @Test
    @Order(7)
    @DisplayName("E2E: Capped exhaustive search returns SEARCH_INCOMPLETE and PARTIAL coverage with accurate metrics")
    void testCappedExhaustiveReportsPartialCoverage() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Capped Exhaustive Test");
        req.setProblemType(ProblemType.COIN_CHANGE);
        req.setMode(SearchMode.PROFILE);
        req.setStrategy(SearchStrategy.EXHAUSTIVE);
        req.setMaxCandidates(2L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "denomination_count": { "min": 3, "max": 3 },
                "denomination_range": { "min": 1, "max": 6 },
                "target_range": { "min": 5, "max": 6 }
            }
        """));

        ResponseEntity<ExperimentSummaryDTO> createRes =
                restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class);
        assertEquals(HttpStatus.CREATED, createRes.getStatusCode());
        String expId = createRes.getBody().getId();

        ResponseEntity<ExecutionResultDTO> runRes =
                restTemplate.postForEntity("/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class);
        assertEquals(HttpStatus.OK, runRes.getStatusCode());
        assertEquals(ExperimentStatus.SEARCH_INCOMPLETE, runRes.getBody().getStatus());
        var sr = runRes.getBody().getSearchResult();
        assertNotNull(sr);
        assertEquals("PARTIAL", sr.getCoverage());
        assertEquals(40L, sr.getSpaceSize());
        assertEquals(2L, sr.getEvaluated());
        assertEquals(2.0 / 40.0, sr.getCoverageFraction(), 1e-9);
    }

    @Test
    @Order(8)
    @SuppressWarnings("deprecation")
    @DisplayName("E2E: Legacy DB row with RANDOMIZED_SAMPLE coverage still loads cleanly")
    void testLegacyDatabaseCoverageRowDeserializes() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Legacy DB Coverage Row Test");
        req.setProblemType(ProblemType.ACTIVITY_SELECTION);
        req.setStrategyId("earliest_finish_time");
        req.setMode(SearchMode.PROFILE);
        req.setStrategy(SearchStrategy.RANDOMIZED);
        req.setMaxCandidates(10L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "activity_count": { "min": 3, "max": 4 },
                "time_range": { "min": 0, "max": 10 },
                "duration_range": { "min": 1, "max": 5 }
            }
        """));

        String expId = restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class)
                .getBody().getId();
        restTemplate.postForEntity("/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class);

        int updated = jdbcTemplate.update(
                "UPDATE experiment_executions SET coverage = 'RANDOMIZED_SAMPLE' WHERE experiment_id = ?",
                expId);
        assertEquals(1, updated);

        var loadedExec = executionRepository.findFirstByExperimentIdOrderByStartedAtDesc(expId);
        assertTrue(loadedExec.isPresent());
        assertEquals(SearchCoverage.RANDOMIZED_SAMPLE, loadedExec.get().getCoverage());

        ResponseEntity<ExecutionResultDTO> resultRes =
                restTemplate.getForEntity("/api/v1/experiments/" + expId + "/result", ExecutionResultDTO.class);
        assertEquals(HttpStatus.OK, resultRes.getStatusCode());
        assertNotNull(resultRes.getBody());
        assertNotNull(resultRes.getBody().getSearchResult());

        ResponseEntity<ExperimentDetailDTO> detailRes =
                restTemplate.getForEntity("/api/v1/experiments/" + expId, ExperimentDetailDTO.class);
        assertEquals(HttpStatus.OK, detailRes.getStatusCode());
        assertNotNull(detailRes.getBody());
        assertEquals(10L, detailRes.getBody().getSummary().getInstancesEvaluated());
    }

    @Test
    @Order(9)
    @DisplayName("E2E: SHA-256 integrity_hash and result_digest verify across engine, backend, and /reproduce")
    void testSha256IntegrityHashAndReproductionVerification() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Repro Hash E2E");
        req.setProblemType(ProblemType.KNAPSACK_01);
        req.setStrategyId("value_density_descending");
        req.setOracleId("dp_exact");
        req.setMode(SearchMode.WORST);
        req.setStrategy(SearchStrategy.RANDOMIZED);
        req.setRandomSeed(20260401L);
        req.setMaxCandidates(120L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "item_count": { "min": 4, "max": 6 },
                "weight_range": { "min": 1, "max": 12 },
                "value_range": { "min": 5, "max": 35 },
                "capacity_range": { "min": 10, "max": 20 }
            }
        """));

        String origId = restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class)
                .getBody().getId();
        ExecutionResultDTO origRun = restTemplate.postForEntity(
                "/api/v1/experiments/" + origId + "/run", null, ExecutionResultDTO.class).getBody();
        assertNotNull(origRun);
        String origHash = origRun.getSearchResult().getIntegrityHash();
        String origDigest = origRun.getSearchResult().getResultDigest();
        assertNotNull(origHash);
        assertEquals(64, origHash.length());
        assertNotNull(origDigest);
        assertEquals(64, origDigest.length());

        var origExp = experimentRepository.findById(origId).orElseThrow();
        String expectedJavaIntegrity = reproducibilityService.computeIntegrityHash(origExp, origExp.getConfiguration());
        assertEquals(expectedJavaIntegrity, origHash);

        ReproductionResultDTO repro = restTemplate.postForEntity(
                "/api/v1/experiments/" + origId + "/reproduce", null, ReproductionResultDTO.class).getBody();
        assertNotNull(repro);
        assertTrue(repro.isDeterministicMatch());
        assertTrue(repro.isHashVerified());
        assertEquals(origHash, repro.getOriginalIntegrityHash());
        assertEquals(origHash, repro.getReproductionIntegrityHash());
        assertEquals(origDigest, repro.getOriginalResultDigest());
        assertEquals(origDigest, repro.getReproductionResultDigest());
    }

    @Test
    @Order(10)
    @DisplayName("E2E: Identical config matches both SHA-256 digests; different seed changes both; tampered DB hashes are rejected")
    void testSeedSensitivityAndTamperRejection() throws Exception {
        CreateExperimentRequest reqA = new CreateExperimentRequest();
        reqA.setName("Seed Sensitivity A");
        reqA.setProblemType(ProblemType.KNAPSACK_01);
        reqA.setStrategyId("value_density_descending");
        reqA.setOracleId("dp_exact");
        reqA.setMode(SearchMode.PROFILE);
        reqA.setStrategy(SearchStrategy.RANDOMIZED);
        reqA.setRandomSeed(111111L);
        reqA.setMaxCandidates(80L);
        reqA.setMaxTimeMs(5000L);
        reqA.setSearchSpace(objectMapper.readTree("""
            {
                "item_count": { "min": 4, "max": 6 },
                "weight_range": { "min": 1, "max": 12 },
                "value_range": { "min": 5, "max": 35 },
                "capacity_range": { "min": 10, "max": 20 }
            }
        """));

        String idA1 = restTemplate.postForEntity("/api/v1/experiments", reqA, ExperimentSummaryDTO.class)
                .getBody().getId();
        ExecutionResultDTO runA1 = restTemplate.postForEntity(
                "/api/v1/experiments/" + idA1 + "/run", null, ExecutionResultDTO.class).getBody();

        String idA2 = restTemplate.postForEntity("/api/v1/experiments", reqA, ExperimentSummaryDTO.class)
                .getBody().getId();
        ExecutionResultDTO runA2 = restTemplate.postForEntity(
                "/api/v1/experiments/" + idA2 + "/run", null, ExecutionResultDTO.class).getBody();

        assertEquals(runA1.getSearchResult().getIntegrityHash(), runA2.getSearchResult().getIntegrityHash());
        assertEquals(runA1.getSearchResult().getResultDigest(), runA2.getSearchResult().getResultDigest());

        reqA.setRandomSeed(222222L);
        String idB = restTemplate.postForEntity("/api/v1/experiments", reqA, ExperimentSummaryDTO.class)
                .getBody().getId();
        ExecutionResultDTO runB = restTemplate.postForEntity(
                "/api/v1/experiments/" + idB + "/run", null, ExecutionResultDTO.class).getBody();

        assertNotEquals(runA1.getSearchResult().getIntegrityHash(), runB.getSearchResult().getIntegrityHash());
        assertNotEquals(runA1.getSearchResult().getResultDigest(), runB.getSearchResult().getResultDigest());

        String validHash = runA1.getSearchResult().getIntegrityHash();
        String tamperedHash = (validHash.startsWith("0") ? "1" : "0") + validHash.substring(1);
        jdbcTemplate.update("UPDATE experiment_executions SET integrity_hash = ? WHERE experiment_id = ?",
                tamperedHash, idA1);

        ReproductionResultDTO tamperedIntegrityRepro = restTemplate.postForEntity(
                "/api/v1/experiments/" + idA1 + "/reproduce", null, ReproductionResultDTO.class).getBody();
        assertNotNull(tamperedIntegrityRepro);
        assertFalse(tamperedIntegrityRepro.isHashVerified());
        assertFalse(tamperedIntegrityRepro.isDeterministicMatch());

        String validDigest = runA2.getSearchResult().getResultDigest();
        String tamperedDigest = (validDigest.startsWith("a") ? "b" : "a") + validDigest.substring(1);
        jdbcTemplate.update("UPDATE experiment_executions SET result_digest = ? WHERE experiment_id = ?",
                tamperedDigest, idA2);

        ReproductionResultDTO tamperedDigestRepro = restTemplate.postForEntity(
                "/api/v1/experiments/" + idA2 + "/reproduce", null, ReproductionResultDTO.class).getBody();
        assertNotNull(tamperedDigestRepro);
        assertFalse(tamperedDigestRepro.isHashVerified());
        assertFalse(tamperedDigestRepro.isDeterministicMatch());
    }

    @Test
    @Order(11)
    @DisplayName("E2E: Early-stop ANY mode reports PARTIAL coverage with accurate evaluated fraction")
    void testEarlyStopAnyModeReportsPartialCoverage() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Early Stop Partial Coverage");
        req.setProblemType(ProblemType.COIN_CHANGE);
        req.setStrategyId("largest_denomination_first");
        req.setOracleId("dp_exact");
        req.setMode(SearchMode.ANY);
        req.setStrategy(SearchStrategy.EXHAUSTIVE);
        req.setMaxCandidates(200L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "denomination_count": { "min": 3, "max": 3 },
                "denomination_range": { "min": 1, "max": 8 },
                "target_range": { "min": 5, "max": 12 }
            }
        """));

        String expId = restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class)
                .getBody().getId();
        ExecutionResultDTO runRes = restTemplate.postForEntity(
                "/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class).getBody();

        assertNotNull(runRes);
        assertEquals(ExperimentStatus.COMPLETED, runRes.getStatus());
        var sr = runRes.getSearchResult();
        assertEquals("PARTIAL", sr.getCoverage());
        assertEquals(448L, sr.getSpaceSize());
        assertTrue(sr.getEvaluated() > 0L && sr.getEvaluated() < 448L);
        assertEquals((double) sr.getEvaluated() / 448.0, sr.getCoverageFraction(), 1e-9);
    }

    @Test
    @Order(12)
    @DisplayName("E2E: Query enum binding, pagination/sortBy bounds, DTO validation, and static traversal protections")
    void testApiContractAndSecurityHardening() throws Exception {
        // 1. snake_case ProblemType query parameter binds to HTTP 200 (not HTTP 500)
        ResponseEntity<String> listValid = restTemplate.getForEntity(
                "/api/v1/experiments?problemType=coin_change&size=10", String.class);
        assertEquals(HttpStatus.OK, listValid.getStatusCode());

        // 2. Invalid ProblemType, oversized page size, and unknown sortBy return HTTP 400 (never 500)
        assertEquals(HttpStatus.BAD_REQUEST, restTemplate.getForEntity(
                "/api/v1/experiments?problemType=not_a_problem", ErrorResponseDTO.class).getStatusCode());
        assertEquals(HttpStatus.BAD_REQUEST, restTemplate.getForEntity(
                "/api/v1/experiments?size=1000", ErrorResponseDTO.class).getStatusCode());
        assertEquals(HttpStatus.BAD_REQUEST, restTemplate.getForEntity(
                "/api/v1/experiments?sortBy=nonExistentField", ErrorResponseDTO.class).getStatusCode());

        // 3. Oversized name (> 255) and negative random_seed rejected with HTTP 400 (not 500 DB error)
        CreateExperimentRequest oversizedName = new CreateExperimentRequest();
        oversizedName.setName("A".repeat(260));
        oversizedName.setProblemType(ProblemType.COIN_CHANGE);
        oversizedName.setSearchSpace(objectMapper.readTree("{\"denomination_count\":{\"min\":3,\"max\":3}}"));
        assertEquals(HttpStatus.BAD_REQUEST, restTemplate.postForEntity(
                "/api/v1/experiments", oversizedName, ErrorResponseDTO.class).getStatusCode());

        CreateExperimentRequest negSeed = new CreateExperimentRequest();
        negSeed.setName("Neg Seed");
        negSeed.setProblemType(ProblemType.COIN_CHANGE);
        negSeed.setRandomSeed(-1L);
        negSeed.setSearchSpace(objectMapper.readTree("{\"denomination_count\":{\"min\":3,\"max\":3}}"));
        assertEquals(HttpStatus.BAD_REQUEST, restTemplate.postForEntity(
                "/api/v1/experiments", negSeed, ErrorResponseDTO.class).getStatusCode());

        // 4. Static path traversal cannot read classpath:/application.properties
        ResponseEntity<String> traversalRes = restTemplate.getForEntity(
                "/../application.properties", String.class);
        String travBody = traversalRes.getBody() != null ? traversalRes.getBody() : "";
        assertFalse(travBody.contains("spring.datasource.url"));
    }

    @Test
    @Order(13)
    @DisplayName("E2E: Minimized counterexample forensics, items, objectives, and explanation strictly match minimal witness")
    void testMinimizedForensicsAndExplanationMatchMinimalWitness() throws Exception {
        CreateExperimentRequest req = new CreateExperimentRequest();
        req.setName("Minimized Forensics Consistency Test");
        req.setProblemType(ProblemType.KNAPSACK_01);
        req.setStrategyId("value_density_descending");
        req.setOracleId("dp_exact");
        req.setMode(SearchMode.ANY);
        req.setStrategy(SearchStrategy.EXHAUSTIVE);
        req.setRandomSeed(42L);
        req.setMaxCandidates(500L);
        req.setMaxTimeMs(5000L);
        req.setSearchSpace(objectMapper.readTree("""
            {
                "item_count": { "min": 4, "max": 4 },
                "weight_range": { "min": 1, "max": 8 },
                "value_range": { "min": 5, "max": 30 },
                "capacity_range": { "min": 6, "max": 10 }
            }
        """));

        String expId = restTemplate.postForEntity("/api/v1/experiments", req, ExperimentSummaryDTO.class)
                .getBody().getId();
        ExecutionResultDTO runRes = restTemplate.postForEntity(
                "/api/v1/experiments/" + expId + "/run", null, ExecutionResultDTO.class).getBody();
        assertNotNull(runRes);
        assertEquals(ExperimentStatus.COMPLETED, runRes.getStatus());

        ResponseEntity<CounterexampleDTO> cxRes = restTemplate.getForEntity(
                "/api/v1/experiments/" + expId + "/counterexamples", CounterexampleDTO.class);
        assertEquals(HttpStatus.OK, cxRes.getStatusCode());
        CounterexampleDTO cx = cxRes.getBody();

        ResponseEntity<ForensicReportDTO> frRes = restTemplate.getForEntity(
                "/api/v1/experiments/" + expId + "/forensics", ForensicReportDTO.class);
        assertEquals(HttpStatus.OK, frRes.getStatusCode());
        ForensicReportDTO fr = frRes.getBody();

        ResponseEntity<ExplanationResponseDTO> explRes = restTemplate.getForEntity(
                "/api/v1/experiments/" + expId + "/explanation", ExplanationResponseDTO.class);
        assertEquals(HttpStatus.OK, explRes.getStatusCode());
        ExplanationResponseDTO expl = explRes.getBody();

        assertNotNull(cx);
        assertNotNull(fr);
        assertNotNull(expl);
        assertTrue(cx.getReductionSteps() >= 0);
        assertEquals(cx.getMinimalInstance(), fr.getInstanceData());
        assertEquals(cx.getFinalVerification().getGreedyValue(), fr.getGreedyObjective(), 1e-6);
        assertEquals(cx.getFinalVerification().getOptimalValue(), fr.getOptimalObjective(), 1e-6);
        assertEquals("EXACT", fr.getOracleConfidence());
        assertEquals("OPTIMALITY_FAILURE", fr.getVerificationStatus());
        assertNotNull(fr.getGreedyItemsSelected());
        assertNotNull(fr.getOracleItemsSelected());
        assertNotNull(fr.getGreedySolution());
        assertNotNull(fr.getOptimalSolution());
        assertNotNull(fr.getGreedyTrace());
        int minimalItemCount = cx.getMinimalInstance().get("items").size();
        assertEquals(minimalItemCount, fr.getGreedyTrace().getSteps().size());
        assertTrue(expl.getExplanation().contains(String.valueOf(fr.getOptimalObjective().intValue()))
                || expl.getExplanation().contains(String.valueOf(fr.getOptimalObjective())));
    }
}
