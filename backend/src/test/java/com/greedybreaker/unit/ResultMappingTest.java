package com.greedybreaker.unit;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.dto.engine.EngineOutputDTO;
import com.greedybreaker.model.enums.SearchCoverage;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.*;

class ResultMappingTest {

    private final ObjectMapper mapper = new ObjectMapper();

    @Test
    @DisplayName("Engine JSON output deserializes correctly into EngineOutputDTO")
    void testEngineOutputDeserialization() throws Exception {
        String json = """
        {
          "search_result": {
            "instances_evaluated": 15,
            "counterexamples_found": 1,
            "has_counterexample": true,
            "status_code": 0,
            "worst_gap": 6.0,
            "average_gap": 6.0,
            "best_greedy": {
              "feasible": true,
              "objective_value": 85.0,
              "solution_description": "Total value: 85"
            },
            "best_oracle": {
              "confidence": "EXACT",
              "optimal_value": 91.0,
              "solution_description": "Exact optimum: 91"
            },
            "best_verification": {
              "status": "OPTIMALITY_FAILURE",
              "is_counterexample": true,
              "greedy_value": 85.0,
              "optimal_value": 91.0,
              "absolute_gap": 6.0
            }
          },
          "minimization_result": {
            "reduction_steps": 2,
            "reduction_percent": 24.9,
            "minimality_status": "Smallest verified counterexample under the configured ordering"
          },
          "forensic_report": {
            "problem_type": "knapsack_01",
            "divergence_step_index": 1,
            "critical_greedy_action": "Selected Item 4",
            "evidence_confidence": "HIGH_CONFIDENCE_EVIDENCE"
          }
        }
        """;

        EngineOutputDTO output = mapper.readValue(json, EngineOutputDTO.class);
        assertNotNull(output);
        assertNotNull(output.getSearchResult());
        assertTrue(output.getSearchResult().isHasCounterexample());
        assertEquals(15, output.getSearchResult().getInstancesEvaluated());
        assertEquals(85.0, output.getSearchResult().getBestGreedy().getObjectiveValue());
        assertEquals(91.0, output.getSearchResult().getBestOracle().getOptimalValue());
        assertEquals(6.0, output.getSearchResult().getBestVerification().getAbsoluteGap());

        assertNotNull(output.getMinimizationResult());
        assertEquals(2, output.getMinimizationResult().getReductionSteps());
        assertEquals("Smallest verified counterexample under the configured ordering",
                output.getMinimizationResult().getMinimalityStatus());

        assertNotNull(output.getForensicReport());
        assertEquals(1, output.getForensicReport().getDivergenceStepIndex());
        assertEquals("Selected Item 4", output.getForensicReport().getCriticalGreedyAction());
    }

    @Test
    @SuppressWarnings("deprecation")
    @DisplayName("Legacy RANDOMIZED_SAMPLE JSON and DB enum values remain backward compatible")
    void testLegacyCoverageDeserialization() throws Exception {
        assertEquals(SearchCoverage.SAMPLED, mapper.readValue("\"RANDOMIZED_SAMPLE\"", SearchCoverage.class));
        assertEquals(SearchCoverage.SAMPLED, mapper.readValue("\"SAMPLED\"", SearchCoverage.class));
        assertEquals(SearchCoverage.PARTIAL, mapper.readValue("\"PARTIAL\"", SearchCoverage.class));
        assertEquals(SearchCoverage.EXHAUSTIVE, mapper.readValue("\"EXHAUSTIVE\"", SearchCoverage.class));
        assertEquals(SearchCoverage.SAMPLED, SearchCoverage.fromString("RANDOMIZED_SAMPLE"));
        // Hibernate @Enumerated(EnumType.STRING) compatibility with old DB rows
        assertEquals(SearchCoverage.RANDOMIZED_SAMPLE, SearchCoverage.valueOf("RANDOMIZED_SAMPLE"));

        String legacySearchJson = """
        {
          "search_result": {
            "instances_evaluated": 200,
            "estimated_space_size": 1000,
            "coverage": "RANDOMIZED_SAMPLE",
            "coverage_ratio": 0.2,
            "has_counterexample": false,
            "status_code": 1
          }
        }
        """;
        EngineOutputDTO dto = mapper.readValue(legacySearchJson, EngineOutputDTO.class);
        assertEquals(SearchCoverage.SAMPLED, SearchCoverage.fromString(dto.getSearchResult().getCoverage()));
    }

    @Test
    @DisplayName("Minimized forensic_report payload fields map cleanly to EngineForensicReport")
    void testMinimizedForensicReportDeserialization() throws Exception {
        String json = """
        {
          "forensic_report": {
            "problem_type": "coin_change",
            "instance_data": { "denominations": [2, 7], "target": 8 },
            "greedy_strategy": "largest_denomination_first",
            "greedy_feasible": false,
            "greedy_solution": "Infeasible: stalled with remaining target 1",
            "greedy_objective": null,
            "greedy_items_selected": [],
            "optimal_method": "Dynamic Programming (Exact)",
            "oracle_confidence": "EXACT",
            "optimal_solution": "Used 4 coins: [2, 2, 2, 2]",
            "optimal_objective": 4.0,
            "oracle_items_selected": [2, 2, 2, 2],
            "verification_status": "FEASIBILITY_FAILURE",
            "absolute_gap": null,
            "relative_gap": null,
            "failure_percent": 100.0,
            "divergence_step_index": 0,
            "critical_greedy_action": "Selected coin 7",
            "optimal_alternative_action": "Optimal selection uses coin 2",
            "causal_consequence": "Dead-end on remainder 1",
            "evidence_confidence": "HIGH_CONFIDENCE_EVIDENCE",
            "minimality_status": "1-minimal verified"
          }
        }
        """;
        EngineOutputDTO dto = mapper.readValue(json, EngineOutputDTO.class);
        EngineOutputDTO.EngineForensicReport fr = dto.getForensicReport();
        assertNotNull(fr);
        assertEquals(Boolean.FALSE, fr.getGreedyFeasible());
        assertEquals("FEASIBILITY_FAILURE", fr.getVerificationStatus());
        assertEquals("EXACT", fr.getOracleConfidence());
        assertEquals(4.0, fr.getOptimalObjective());
        assertTrue(fr.getGreedyItemsSelected().isEmpty());
        assertEquals(4, fr.getOracleItemsSelected().size());
        assertEquals("Selected coin 7", fr.getCriticalGreedyAction());
        assertEquals(2, fr.getInstanceData().get("denominations").get(0).asInt());
    }
}
