# Phase 0 Verification Report — Truth, Correctness, and Cross-Platform Baseline

**Branch:** `extraordinary-v3`  
**Phase Gate Status:** PASSED (53/53 Engine, 25/25 Backend, 8/8 Frontend + `oxlint` + `tsc` + `vite build` on Linux Docker)  
**Environment:** Windows 11 host (with Windows Smart App Control active) building and testing inside Linux Docker containers (`greedybreaker/engine-dev:local` / `gcc:14.4.0` + `cmake 3.31` + `ninja`, `maven:3.9-eclipse-temurin-21`, `node:22-bookworm-slim`).

---

## 1. Summary of Completed Phase 0 Tasks

| Task / Review | Commit | Summary of Changes |
| :--- | :--- | :--- |
| **P0.1** | `e369885` | Replaced fake/self-referential oracles: Huffman `$O(3^N)$` bitmask subset DP (`$N \le 14$`); Fractional Knapsack `$O(N)$` deterministic weighted-median Lagrangian + 128-bit cross-multiplication + LP duality certificate; Activity Selection `$O(N \log N)$` binary-search predecessor DP; `verify()` skips counterexample when both greedy & oracle are infeasible; fixed `notes` mutation after `push_back`. |
| **P0.2** | `7eedaa6` | Implemented streaming `EXHAUSTIVE`, `GUIDED`, and `HYBRID` candidate search across all 5 problem families; wired `oracle_id` & `strategy_id` validation/dispatch; renamed sampled coverage to `SAMPLED` with `EXHAUSTIVE` vs `PARTIAL` vs `SAMPLED` honesty and `space_size`/`evaluated`/`coverage_fraction` aliases. |
| **P0.6** | `065968e` | Removed hard-coded Windows `.exe` engine path; `EngineProperties` checks `GREEDYBREAKER_ENGINE_PATH` override and resolves OS-specific binary paths (`engine/build-linux/bin/greedybreaker_cli` on Linux/macOS); added cross-platform Apache Maven Wrapper (`backend/mvnw`, `mvnw.cmd`); added Docker Linux test suite scripts (`scripts/test-linux.sh`, `scripts/test-linux.ps1`, `scripts/Dockerfile.engine-dev`). |
| **P0.3** | `2d4be3e` | `main.cpp` now passes `min_res.minimal_instance` into `ForensicAnalyzer::analyze_instance`; added `minimize_fractional_knapsack` and explicit `UNSUPPORTED` status in `CounterexampleMinimizer`. |
| **Review 4a–4c** | `d27877a` | **4a:** Replaced `$2^N$` (`N <= 25`) fractional Knapsack fallback with common-denominator scaled exact 1D DP (`scale in {1..10000}`, `W_scaled <= 250,000`, `<= 5M` cells), brute-force fallback restricted to `$N \le 16$` (explicit `exhaustive_exact <= 20`), and honest `APPROXIMATION` fallback beyond limits. **4b:** Preserved `RANDOMIZED_SAMPLE` as a deprecated alias on JSON/DB reads in C++, Java (`@Deprecated` JPA enum constant + `fromString -> SAMPLED`), and TS types/UI. **4c:** Verified cap hit, early stop (`ANY`), and timeout coverage code paths; fixed Java `ExperimentService` status mapping for `TIMED_OUT` (5), `INVALID` (4), and `FAILED` (3/6); added safe `uint64_t` cardinality clamping. |
| **P0.4** | `7a0f3c8` | Implemented standard-library FIPS 180-4 SHA-256 + canonical sorted-key JSON in C++ (`sha256.hpp/.cpp`) and Java `MessageDigest` (`ReproducibilityService.java`); computes & verifies `integrity_hash` (config without `experiment_id`) and `result_digest` (metrics + minimal witness) in `/run` and `/reproduce`. Zero "cryptographic" or "signature" claims. |
| **P0.5** | `73a9b1b` | Wired `/problems/:problemId` route (`ProblemDetailPage`); fixed `ActivitySelectionSearchSpace` TypeScript fields (`activity_count`, `time_range`, `duration_range`) and `time_range.min = 0` input handling; fixed `OverviewTab` to render `minimal_instance` and eliminated infinite loading spinners across `SEARCH_INCOMPLETE`, `TIMED_OUT`, `FAILED`, `INVALID`, `CANCELLED` in `OverviewTab`, `CounterexampleTab`, and `ForensicsTab`; displayed `integrity_hash` / `result_digest` in `ReproducibilityTab`; added Vitest + React Testing Library (`happy-dom`, pure JS). |
| **P0.7** | `HEAD` | Aligned `README.md` with actual algorithms, SHA-256 reproducibility hashes, Docker/WSL Linux official build instructions, and Smart App Control notes; created `docs/DEVIATIONS.md` and `docs/PHASE0_REPORT.md`. |

---

## 2. Review Item Benchmarks & Checks (4a, 4b, 4c)

### 4a. Knapsack Oracle Throughput Benchmark (`greedybreaker_cli` / `libgreedybreaker_core.a`, Release Build on Linux Docker)

1. **Fixed Search Config A (`knapsack_01`, `value_density_descending`, `dp_exact`, `RANDOMIZED`, `PROFILE`, `seed=42`, `max_candidates=5000`, integer weights/capacities):**
   - **Before P0.1 (`e369885~1`):** `evaluated=5000`, `median_engine_ms=75.17 ms`, **`throughput=66,518.9 inst/s`**, `cx=1603`
   - **After P0.1 (`2d4be3e`):** `evaluated=5000`, `median_engine_ms=75.90 ms`, **`throughput=65,875.7 inst/s`**, `cx=1603`
   - **After 4a Scaled 1D DP (`d27877a`):** `evaluated=5000`, `median_engine_ms=57.26 ms`, **`throughput=87,314.9 inst/s`**, `cx=1603`

2. **Fractional-Weight Knapsack Microbenchmark (`N=22`, `capacity=25.5`, `weight_i = 0.25 * ((i % 7) + 1)`, exact optimal `599.5`):**
   - **P0.1 (`2^22` Subset Fallback):** `5` reps in `1,151.93 ms` (`230.387 ms/inst`), **`4.34 inst/s`**
   - **After 4a Scaled Exact DP (`scale=4`):** `2,000` reps in `3.82753 ms` (`0.001914 ms/inst`), **`522,530 inst/s`** (~120,000× speedup)

### 4b. `SearchCoverage` Legacy Alias (`RANDOMIZED_SAMPLE` -> `SAMPLED`) Verification
- **C++ (`search_config.cpp`):** `SearchResult::from_json` maps `"RANDOMIZED_SAMPLE"` to `SearchCoverage::SAMPLED` (`SerializationTest.SearchResultLegacyCoverageAliasDeserializesToSampled`).
- **Java (`SearchCoverage.java`):** `@Deprecated RANDOMIZED_SAMPLE` enum constant retained for Hibernate `@Enumerated(EnumType.STRING)` compatibility with legacy DB rows (`ExperimentEndToEndIntegrationTest#testLegacyDatabaseCoverageRowDeserializes`), while `@JsonCreator fromString("RANDOMIZED_SAMPLE")` resolves to `SearchCoverage.SAMPLED` (`ResultMappingTest#testLegacyCoverageDeserialization`).
- **Frontend (`types.ts`, `ExperimentDetailPage.tsx`):** `SearchCoverage` includes `'RANDOMIZED_SAMPLE'` alias and renders sampled descriptions accurately.

### 4c. Coverage Path Verification
Verified by `SearchEngineTest.CoverageCodePathsCapHitEarlyStopAndTimeout` and `ExperimentEndToEndIntegrationTest#testCappedExhaustiveReportsPartialCoverage`:
- Candidate cap hit (`EXHAUSTIVE`, `space_size=40`, `max_candidates=10`/`2`) -> `status=SEARCH_INCOMPLETE`, `coverage=PARTIAL`, `space_size=40`, `evaluated=10`/`2`, `coverage_fraction=0.25`/`0.05`.
- Early stop (`ANY` mode before full scan) -> `status=SUCCESS`, `coverage=PARTIAL`, `evaluated < space_size`, `coverage_fraction = evaluated / space_size`.
- Timeout (`max_time_ms=0`) -> `EXHAUSTIVE` sets `TIMED_OUT` + `PARTIAL`; `RANDOMIZED` sets `TIMED_OUT` + `SAMPLED`.

---

## 3. Real Phase 0 Gate Test Outputs (`scripts/test-linux.ps1 -Target all`)

### 3.1 C++20 Engine (`ctest --test-dir engine/build-linux --output-on-failure`)

```text
      Start  1: VerificationResultTest.MinimizationOptimalMatch
 1/53 Test  #1: VerificationResultTest.MinimizationOptimalMatch .............................................   Passed    0.01 sec
      Start  2: VerificationResultTest.MinimizationOptimalityFailureExact
 2/53 Test  #2: VerificationResultTest.MinimizationOptimalityFailureExact ...................................   Passed    0.01 sec
      Start  3: VerificationResultTest.MinimizationNonExactOracleDoesNotCertifyCounterexample
 3/53 Test  #3: VerificationResultTest.MinimizationNonExactOracleDoesNotCertifyCounterexample ...............   Passed    0.01 sec
      Start  4: VerificationResultTest.MaximizationOptimalMatch
 4/53 Test  #4: VerificationResultTest.MaximizationOptimalMatch .............................................   Passed    0.01 sec
      Start  5: VerificationResultTest.MaximizationOptimalityFailureExact
 5/53 Test  #5: VerificationResultTest.MaximizationOptimalityFailureExact ...................................   Passed    0.01 sec
      Start  6: VerificationResultTest.FeasibilityFailure
 6/53 Test  #6: VerificationResultTest.FeasibilityFailure ...................................................   Passed    0.01 sec
      Start  7: VerificationResultTest.BothGreedyAndOracleInfeasibleIsNotCounterexample
 7/53 Test  #7: VerificationResultTest.BothGreedyAndOracleInfeasibleIsNotCounterexample .....................   Passed    0.01 sec
      Start  8: SerializationTest.ObjectiveDirectionRoundtrip
 8/53 Test  #8: SerializationTest.ObjectiveDirectionRoundtrip ...............................................   Passed    0.01 sec
      Start  9: SerializationTest.DecisionTraceRoundtrip
 9/53 Test  #9: SerializationTest.DecisionTraceRoundtrip ....................................................   Passed    0.01 sec
      Start 10: SerializationTest.VerificationResultRoundtrip
10/53 Test #10: SerializationTest.VerificationResultRoundtrip ...............................................   Passed    0.01 sec
      Start 11: SerializationTest.SearchResultLegacyCoverageAliasDeserializesToSampled
11/53 Test #11: SerializationTest.SearchResultLegacyCoverageAliasDeserializesToSampled ......................   Passed    0.01 sec
      Start 12: SerializationTest.Sha256MatchesNistTestVectorsAndCanonicalizesJson
12/53 Test #12: SerializationTest.Sha256MatchesNistTestVectorsAndCanonicalizesJson ..........................   Passed    0.01 sec
      Start 13: CoinChangeTest.CanonicalFailureDiscovered
13/53 Test #13: CoinChangeTest.CanonicalFailureDiscovered ...................................................   Passed    0.01 sec
      Start 14: CoinChangeTest.CanonicalOptimalInstance
14/53 Test #14: CoinChangeTest.CanonicalOptimalInstance .....................................................   Passed    0.03 sec
      Start 15: CoinChangeTest.DecisionTraceValidation
15/53 Test #15: CoinChangeTest.DecisionTraceValidation ......................................................   Passed    0.01 sec
      Start 16: CoinChangeTest.OracleCrossValidationDPvsBFS
16/53 Test #16: CoinChangeTest.OracleCrossValidationDPvsBFS .................................................   Passed    0.01 sec
      Start 17: CoinChangeTest.InfeasibleForBothGreedyAndOracleIsNotCounterexample
17/53 Test #17: CoinChangeTest.InfeasibleForBothGreedyAndOracleIsNotCounterexample ..........................   Passed    0.01 sec
      Start 18: CoinChangeTest.DpAndBfsMatchBruteForceOver5000RandomInstances
18/53 Test #18: CoinChangeTest.DpAndBfsMatchBruteForceOver5000RandomInstances ...............................   Passed    0.02 sec
      Start 19: Knapsack01Test.CanonicalRatioFailureDiscovered
19/53 Test #19: Knapsack01Test.CanonicalRatioFailureDiscovered ..............................................   Passed    0.01 sec
      Start 20: Knapsack01Test.OptimalInstanceMatches
20/53 Test #20: Knapsack01Test.OptimalInstanceMatches .......................................................   Passed    0.01 sec
      Start 21: Knapsack01Test.CrossValidationDPvsExhaustive
21/53 Test #21: Knapsack01Test.CrossValidationDPvsExhaustive ................................................   Passed    0.01 sec
      Start 22: Knapsack01Test.MutationSanityStrategiesAndFractionalWeightExactness
22/53 Test #22: Knapsack01Test.MutationSanityStrategiesAndFractionalWeightExactness .........................   Passed    0.01 sec
      Start 23: Knapsack01Test.DpMatchesBruteForceOver5000RandomInstances
23/53 Test #23: Knapsack01Test.DpMatchesBruteForceOver5000RandomInstances ...................................   Passed    0.05 sec
      Start 24: Knapsack01Test.FractionalWeightN22UsesExactScaledDpNotBruteForce
24/53 Test #24: Knapsack01Test.FractionalWeightN22UsesExactScaledDpNotBruteForce ............................   Passed    0.01 sec
      Start 25: Knapsack01Test.NonScalableFractionalNOver16ReportsApproximationHonestly
25/53 Test #25: Knapsack01Test.NonScalableFractionalNOver16ReportsApproximationHonestly .....................   Passed    0.01 sec
      Start 26: ActivitySelectionTest.EarliestFinishTimeIsProvablyOptimal
26/53 Test #26: ActivitySelectionTest.EarliestFinishTimeIsProvablyOptimal ...................................   Passed    0.14 sec
      Start 27: ActivitySelectionTest.ShortestIntervalFailsAndIsDiscovered
27/53 Test #27: ActivitySelectionTest.ShortestIntervalFailsAndIsDiscovered ..................................   Passed    0.01 sec
      Start 28: ActivitySelectionTest.CrossValidationDPvsExhaustive
28/53 Test #28: ActivitySelectionTest.CrossValidationDPvsExhaustive .........................................   Passed    0.02 sec
      Start 29: ActivitySelectionTest.EarliestStartTimeFailsAndDpMatchesBruteForceOver5000Instances
29/53 Test #29: ActivitySelectionTest.EarliestStartTimeFailsAndDpMatchesBruteForceOver5000Instances .........   Passed    0.12 sec
      Start 30: FractionalKnapsackTest.ValueDensityIsOptimalAndContrasts01
30/53 Test #30: FractionalKnapsackTest.ValueDensityIsOptimalAndContrasts01 ..................................   Passed    0.03 sec
      Start 31: FractionalKnapsackTest.MinWeightHeuristicFailsAndIsDiscovered
31/53 Test #31: FractionalKnapsackTest.MinWeightHeuristicFailsAndIsDiscovered ...............................   Passed    0.03 sec
      Start 32: FractionalKnapsackTest.MaxValueHeuristicFailsAndExactCrossMultiplicationSeparatesNearTies
32/53 Test #32: FractionalKnapsackTest.MaxValueHeuristicFailsAndExactCrossMultiplicationSeparatesNearTies ...   Passed    0.03 sec
      Start 33: FractionalKnapsackTest.WeightedMedianAndDualityCertificateMatchReferenceOver5000Instances
33/53 Test #33: FractionalKnapsackTest.WeightedMedianAndDualityCertificateMatchReferenceOver5000Instances ...   Passed    0.04 sec
      Start 34: HuffmanCodingTest.StandardHuffmanMatchesExactOptimum
34/53 Test #34: HuffmanCodingTest.StandardHuffmanMatchesExactOptimum ........................................   Passed    0.02 sec
      Start 35: HuffmanCodingTest.ShannonFanoHeuristicFailsAndIsDiscovered
35/53 Test #35: HuffmanCodingTest.ShannonFanoHeuristicFailsAndIsDiscovered ..................................   Passed    0.03 sec
      Start 36: HuffmanCodingTest.SubsetDPMatchesBruteForceOver5000RandomInstances
36/53 Test #36: HuffmanCodingTest.SubsetDPMatchesBruteForceOver5000RandomInstances ..........................   Passed    0.02 sec
      Start 37: HuffmanCodingTest.SubsetDPRejectsAboveLimitWithoutDelegatingToGreedy
37/53 Test #37: HuffmanCodingTest.SubsetDPRejectsAboveLimitWithoutDelegatingToGreedy ........................   Passed    0.03 sec
      Start 38: SearchEngineTest.CoinChangeExhaustiveDiscovery
38/53 Test #38: SearchEngineTest.CoinChangeExhaustiveDiscovery ..............................................   Passed    0.03 sec
      Start 39: SearchEngineTest.CoinChangeProfileMode
39/53 Test #39: SearchEngineTest.CoinChangeProfileMode ......................................................   Passed    0.01 sec
      Start 40: SearchEngineTest.Knapsack01DiscoversFailureWhileFractionalFindsZero
40/53 Test #40: SearchEngineTest.Knapsack01DiscoversFailureWhileFractionalFindsZero .........................   Passed    0.01 sec
      Start 41: SearchEngineTest.ActivitySelectionInvarianceTest
41/53 Test #41: SearchEngineTest.ActivitySelectionInvarianceTest ............................................   Passed    0.01 sec
      Start 42: SearchEngineTest.ReproducibilityWithIdenticalSeed
42/53 Test #42: SearchEngineTest.ReproducibilityWithIdenticalSeed ...........................................   Passed    0.02 sec
      Start 43: SearchEngineTest.RespectsOracleIdAndRejectsUnknownIds
43/53 Test #43: SearchEngineTest.RespectsOracleIdAndRejectsUnknownIds .......................................   Passed    0.05 sec
      Start 44: SearchEngineTest.TrueExhaustiveAndHonestPartialCoverageAcrossFamilies
44/53 Test #44: SearchEngineTest.TrueExhaustiveAndHonestPartialCoverageAcrossFamilies .......................   Passed    0.06 sec
      Start 45: SearchEngineTest.GuidedAndHybridWorkAcrossAllFamilies
45/53 Test #45: SearchEngineTest.GuidedAndHybridWorkAcrossAllFamilies .......................................   Passed    0.03 sec
      Start 46: SearchEngineTest.CoverageCodePathsCapHitEarlyStopAndTimeout
46/53 Test #46: SearchEngineTest.CoverageCodePathsCapHitEarlyStopAndTimeout .................................   Passed    0.01 sec
      Start 47: MinimizationTest.CoinChangeReducesRedundantDenominations
47/53 Test #47: MinimizationTest.CoinChangeReducesRedundantDenominations ....................................   Passed    0.01 sec
      Start 48: MinimizationTest.Knapsack01ReducesNonEssentialItems
48/53 Test #48: MinimizationTest.Knapsack01ReducesNonEssentialItems .........................................   Passed    0.03 sec
      Start 49: MinimizationTest.FractionalKnapsackReducesNonEssentialItems
49/53 Test #49: MinimizationTest.FractionalKnapsackReducesNonEssentialItems .................................   Passed    0.01 sec
      Start 50: MinimizationTest.UnsupportedProblemReturnsExplicitUnsupportedStatus
50/53 Test #50: MinimizationTest.UnsupportedProblemReturnsExplicitUnsupportedStatus .........................   Passed    0.01 sec
      Start 51: ForensicsTest.CoinChangeDivergenceIdentified
51/53 Test #51: ForensicsTest.CoinChangeDivergenceIdentified ................................................   Passed    0.01 sec
      Start 52: ForensicsTest.Knapsack01DivergenceIdentified
52/53 Test #52: ForensicsTest.Knapsack01DivergenceIdentified ................................................   Passed    0.01 sec
      Start 53: ForensicsTest.ForensicReportMatchesMinimizedInstanceNotUnminimizedCandidate
53/53 Test #53: ForensicsTest.ForensicReportMatchesMinimizedInstanceNotUnminimizedCandidate .................   Passed    0.02 sec

100% tests passed, 0 tests failed out of 53

Total Test time (real) =   2.09 sec
```

### 3.2 Spring Boot Backend (`GREEDYBREAKER_ENGINE_PATH=.../engine/build-linux/bin/greedybreaker_cli ./mvnw -B test`)

```text
[INFO] Tests run: 9, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 6.069 s -- in com.greedybreaker.integration.ExperimentEndToEndIntegrationTest
[INFO] Running com.greedybreaker.unit.ResultMappingTest
[INFO] Tests run: 2, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 0.030 s -- in com.greedybreaker.unit.ResultMappingTest
[INFO] Running com.greedybreaker.unit.ExperimentStatusTransitionTest
[INFO] Tests run: 2, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 0.006 s -- in com.greedybreaker.unit.ExperimentStatusTransitionTest
[INFO] Running com.greedybreaker.unit.ReproducibilityServiceTest
[INFO] Tests run: 2, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 0.011 s -- in com.greedybreaker.unit.ReproducibilityServiceTest
[INFO] Running com.greedybreaker.unit.ExperimentValidatorTest
[INFO] Tests run: 5, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 0.016 s -- in com.greedybreaker.unit.ExperimentValidatorTest
[INFO] Running com.greedybreaker.unit.ErrorMappingTest
[INFO] Tests run: 3, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 0.005 s -- in com.greedybreaker.unit.ErrorMappingTest
[INFO] Running com.greedybreaker.unit.EnginePropertiesTest
[INFO] Tests run: 2, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 0.026 s -- in com.greedybreaker.unit.EnginePropertiesTest
[INFO]
[INFO] Results:
[INFO]
[INFO] Tests run: 25, Failures: 0, Errors: 0, Skipped: 0
[INFO]
[INFO] ------------------------------------------------------------------------
[INFO] BUILD SUCCESS
[INFO] ------------------------------------------------------------------------
[INFO] Total time:  12.357 s
```

### 3.3 React + TypeScript Frontend (`npx tsc --noEmit && npm run lint && npm test -- --run && npm run build`)

```text
> frontend@0.0.0 lint
> oxlint

Found 0 warnings and 0 errors.
Finished in 138ms on 18 files with 116 rules using 18 threads.

> frontend@0.0.0 test
> vitest --run


 RUN  v5.1.2 /workspace/frontend

 ✓ src/test/p05.test.tsx (8 tests) 267ms

 Test Files  1 passed (1)
      Tests  8 passed (8)
   Start at  08:30:09
   Duration  1.05s (tests 29%, transform 27%, environment 23%, setup 12%, import 10%)


> frontend@0.0.0 build
> tsc -b && vite build

vite v8.3.2 building client environment for production...
transforming...
✓ 36 modules transformed.
rendering chunks...
computing gzip size...
dist/index.html                   0.99 kB │ gzip:   0.53 kB
dist/assets/index-C8qdBR3O.css   18.47 kB │ gzip:   3.86 kB
dist/assets/index-pN0LXnaf.js   357.17 kB │ gzip: 103.09 kB

✓ built in 809ms
```

---

## 4. Deviations & Open Issues

- **Deviations:** Full list documented in [`docs/DEVIATIONS.md`](DEVIATIONS.md) (Huffman $N \le 14$ ceiling, Knapsack $W_{\text{scaled}} \le 250{,}000$ exact ceiling, 1-minimal element-removal minimization, unkeyed SHA-256 integrity digests).
- **Open Issues / Next Phase:**
  - Windows Smart App Control prevents unsigned local `.exe` and `.node` runs on this Windows host; Docker Linux containers (`scripts/test-linux.ps1`) are used as the verified build/test toolchain.
  - Ready for **Phase 1** (Docker multi-stage `Dockerfile` + `docker-compose.yml`, GitHub Actions CI workflow, `/actuator/health`, CLI `schema_version` / `--command` subcommands).
