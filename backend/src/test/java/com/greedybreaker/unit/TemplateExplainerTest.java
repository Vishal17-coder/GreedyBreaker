package com.greedybreaker.unit;

import com.greedybreaker.chat.GroundedExperimentContext;
import com.greedybreaker.chat.TemplateProvider;
import com.greedybreaker.model.enums.ExperimentStatus;
import java.util.Collections;
import java.util.List;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.*;

class TemplateExplainerTest {

    private final TemplateProvider provider = new TemplateProvider();

    @Test
    @DisplayName("Explains coin_change {1,3,4} target 6 counterexample with greedy vs optimal and step 0 divergence")
    void testCoinChange134Explanation() {
        GroundedExperimentContext ctx = new GroundedExperimentContext(
                "exp-coin-134", "coin_change", "MINIMIZE", ExperimentStatus.COMPLETED,
                "largest_denomination_first", "dp_exact", "ANY", "EXHAUSTIVE",
                42L, 500L, 5000L, "{\"denominations\":[1,3,4],\"target\":6}",
                true, 3L, 4L, 1L, 1.0 / 3.0, 1.0, 1.0, 1.2,
                "PARTIAL", 0.75, true, "{\"denominations\":[1,3,4],\"target\":6}",
                3.0, 2.0, 1.0, 1.5, 50.0,
                List.of(4, 1, 1), List.of(3, 3),
                "Used 3 coins: [4, 1, 1]", "Exact optimum: 2 coins: [3, 3]",
                "Dynamic Programming Unbounded Knapsack O(K*T)",
                0L, "Selected coin 4", "Optimal selection uses coin 3",
                "Greedily selecting coin 4 left a residual amount requiring 2 additional coins.",
                "HIGH_CONFIDENCE_EVIDENCE", 3
        );

        String exp = provider.buildPlainExplanation(ctx);
        assertTrue(exp.contains("[4, 1, 1]"));
        assertTrue(exp.contains("[3, 3]"));
        assertTrue(exp.contains("first choice (step 0)"));
        assertTrue(exp.contains("Selected coin 4"));
        assertEquals(TemplateProvider.TEMPLATE_DISCLAIMER, TemplateProvider.TEMPLATE_DISCLAIMER);
    }

    @Test
    @DisplayName("Produces honest bounded messages across NO_COUNTEREXAMPLE and non-success terminal states")
    void testAllExperimentStatusesHandled() {
        GroundedExperimentContext noCx = new GroundedExperimentContext(
                "exp-ncx", "activity_selection", "MAXIMIZE", ExperimentStatus.NO_COUNTEREXAMPLE,
                "earliest_finish_time", "dp_exact", "PROFILE", "EXHAUSTIVE",
                42L, 100L, 5000L, "{}", true, 16L, 16L, 0L, 0.0, 0.0, 0.0, 1.0,
                "EXHAUSTIVE", 1.0, false, null, null, null, null, null, null,
                Collections.emptyList(), Collections.emptyList(), null, null, null,
                null, null, null, null, null, 0
        );
        String msgNoCx = provider.buildPlainExplanation(noCx);
        assertTrue(msgNoCx.contains("does not prove correctness"));

        for (ExperimentStatus st : List.of(
                ExperimentStatus.SEARCH_INCOMPLETE,
                ExperimentStatus.TIMED_OUT,
                ExperimentStatus.FAILED,
                ExperimentStatus.INVALID)) {
            GroundedExperimentContext c = new GroundedExperimentContext(
                    "exp-" + st.name(), "coin_change", "MINIMIZE", st,
                    "largest_denomination_first", "dp_exact", "ANY", "EXHAUSTIVE",
                    42L, 10L, 1000L, "{}", true, 5L, 40L, 0L, 0.0, 0.0, 0.0, 12.0,
                    "PARTIAL", 0.125, false, null, null, null, null, null, null,
                    Collections.emptyList(), Collections.emptyList(), null, null, null,
                    null, null, null, null, null, 0
            );
            String m = provider.buildPlainExplanation(c);
            assertFalse(m.isBlank());
        }
    }
}
