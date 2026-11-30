package com.greedybreaker.unit;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.greedybreaker.model.Experiment;
import com.greedybreaker.model.ExperimentConfiguration;
import com.greedybreaker.model.enums.ProblemType;
import com.greedybreaker.model.enums.SearchMode;
import com.greedybreaker.model.enums.SearchStrategy;
import com.greedybreaker.service.ProblemRegistryService;
import com.greedybreaker.service.ReproducibilityService;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.*;

class ReproducibilityServiceTest {

    private final ObjectMapper mapper = new ObjectMapper();
    private final ReproducibilityService service = new ReproducibilityService(mapper, new ProblemRegistryService());

    @Test
    @DisplayName("SHA-256 produces NIST CAVP vectors and canonical JSON ignores key order")
    void testNistVectorsAndCanonicalJson() throws Exception {
        assertEquals("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
                ReproducibilityService.sha256Hex(""));
        assertEquals("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
                ReproducibilityService.sha256Hex("abc"));
        assertEquals("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
                ReproducibilityService.sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"));

        JsonNode a = mapper.readTree("{\"b\":10.0,\"a\":{\"y\":1.5000,\"x\":-0.0}}");
        JsonNode b = mapper.readTree("{\"a\":{\"x\":0,\"y\":1.5},\"b\":10}");
        assertEquals("{\"a\":{\"x\":0,\"y\":1.5},\"b\":10}", service.canonicalJson(a));
        assertEquals(service.canonicalJson(a), service.canonicalJson(b));
    }

    @Test
    @DisplayName("Integrity hash excludes experiment_id and changes when seed or bounds change")
    void testIntegrityHashStabilityAndSensitivity() throws Exception {
        Experiment exp1 = new Experiment("exp-111", "Exp 1", ProblemType.COIN_CHANGE);
        ExperimentConfiguration cfg1 = new ExperimentConfiguration();
        cfg1.setStrategyId("default");
        cfg1.setOracleId("default");
        cfg1.setMode(SearchMode.ANY);
        cfg1.setStrategy(SearchStrategy.RANDOMIZED);
        cfg1.setRandomSeed(42L);
        cfg1.setMaxCandidates(500L);
        cfg1.setSearchSpaceJson("{\"target_range\":{\"max\":20,\"min\":1},\"denomination_count\":{\"min\":3,\"max\":3}}");

        Experiment exp2 = new Experiment("exp-222", "Exp 2", ProblemType.COIN_CHANGE);
        ExperimentConfiguration cfg2 = new ExperimentConfiguration();
        cfg2.setStrategyId("largest_denomination_first");
        cfg2.setOracleId("dp_exact");
        cfg2.setMode(SearchMode.ANY);
        cfg2.setStrategy(SearchStrategy.RANDOMIZED);
        cfg2.setRandomSeed(42L);
        cfg2.setMaxCandidates(500L);
        cfg2.setSearchSpaceJson("{\"denomination_count\":{\"min\":3,\"max\":3},\"target_range\":{\"min\":1,\"max\":20}}");

        String h1 = service.computeIntegrityHash(exp1, cfg1);
        String h2 = service.computeIntegrityHash(exp2, cfg2);
        assertEquals(64, h1.length());
        assertEquals(h1, h2);

        cfg2.setRandomSeed(43L);
        String h3 = service.computeIntegrityHash(exp2, cfg2);
        assertNotEquals(h1, h3);

        String d1 = service.computeResultDigest(50L, 2L, 1.5, 1.25, null);
        String d2 = service.computeResultDigest(50L, 2L, 1.5, 1.25, null);
        String d3 = service.computeResultDigest(51L, 2L, 1.5, 1.25, null);
        assertEquals(64, d1.length());
        assertEquals(d1, d2);
        assertNotEquals(d1, d3);

        // Non-finite +inf gaps serialize as JSON null in C++ (e.g. FEASIBILITY_FAILURE)
        JsonNode minInst = mapper.readTree("{\"denominations\":[2,7],\"target\":8}");
        String dNull = service.computeResultDigest(50L, 9L, null, null, minInst);
        assertEquals("9287eb317010927740d830e8668a361cc3cde10e54bee3518fe396c7d516b15a", dNull);
    }
}
