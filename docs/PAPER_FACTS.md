# Greedy Breaker — Verified Paper & Report Facts

All measurements, hashes, test results, and counterexamples in this document were captured directly from real command executions and live Linux Docker container API responses on branch `extraordinary-v3`. No mock, synthetic-only, or extrapolated values are included.

---

## (a) Hardware, Software & Git Baseline

| Component | Measured Value |
| :--- | :--- |
| **Host OS** | `Windows-10-10.0.26300-SP0` (running Linux Docker Desktop containers for official engine, backend, and frontend verification) |
| **CPU** | `Intel(R) Core(TM) Ultra 5 125H` (14 physical cores, 18 logical processors) |
| **Docker Engine** | Server `29.8.2` (`CPUs=18`, `MemBytes=8119709696`, ~7.56 GiB) |
| **C++ Engine Toolchain** | GNU `g++ 14.4.0` (`/usr/local/bin/c++`), `CMAKE_CXX_STANDARD=20` (`REQUIRED=ON`, `EXTENSIONS=OFF`), `Release` (`-O3 -DNDEBUG -Wall -Wextra -Wpedantic`) |
| **Java / Spring Boot** | `Java 21.0.12.1` (`maven:3.9-eclipse-temurin-21` test container), Spring Boot `3.3.4`, Maven Surefire `3.2.5` |
| **Frontend Toolchain** | `Node v22.23.5` (`node:22-bookworm-slim`), `oxlint`, `vitest v5.1.2`, `tsc -b`, `vite v8.3.2` |
| **API Benchmark Commit** | `36b661261a0833ed01325a9cd5fa3fd19dd73794` (`extraordinary-v3`, prior to `start.sh`/`stop.sh`, backend bugfix, and `PAPER_FACTS.md` commits) |

---

## (b) Supported Problem Families (`GET /api/v1/problems`)

Source: [ProblemRegistryService.java](../backend/src/main/java/com/greedybreaker/service/ProblemRegistryService.java) and live `GET /api/v1/problems` response (`7` families).

| Problem ID | Name | Objective | Greedy Strategies (`*` = default) | Exact Oracles (`*` = default, confidence) |
| :--- | :--- | :--- | :--- | :--- |
| `coin_change` | Coin Change (Fewest Coins) | `MINIMIZE` | `largest_denomination_first`* (Largest Denomination First) | `dp_exact`* (Dynamic Programming Unbounded Knapsack $O(K \cdot T)$, `EXACT`), `bfs_exact` (Breadth-First Search Exact Shortest Path, `EXACT`) |
| `knapsack_01` | 0/1 Knapsack Problem | `MAXIMIZE` | `value_density_descending`* (Value Density Descending $v_i / w_i$), `density_or_best_item` (Density Descending or Best Single Item 1/2-Approx), `max_value_first` (Max Value First), `min_weight_first` (Min Weight First) | `dp_exact`* (Dynamic Programming 2D Table $O(N \cdot W)$, `EXACT`), `exhaustive_exact` (Exhaustive Subset Search $O(2^N)$, `EXACT`) |
| `activity_selection` | Activity Selection Problem | `MAXIMIZE` | `earliest_finish_time`* (Earliest Finish Time), `shortest_interval` (Shortest Interval Duration), `earliest_start_time` (Earliest Start Time) | `dp_exact`* (Interval Scheduling DP $O(N \log N)$, `EXACT`), `exhaustive_exact` (Exhaustive Compatibility Search $O(2^N)$, `EXACT`) |
| `fractional_knapsack` | Fractional Knapsack Problem | `MAXIMIZE` | `value_density_descending`* (Value Density Descending), `max_value_first` (Max Value First), `min_weight_first` (Min Weight First) | `continuous_lp_exact`* (Weighted-Median Lagrangian + LP Duality $O(N)$, `EXACT`) |
| `huffman_coding` | Optimal Prefix Code (Huffman Coding) | `MINIMIZE` | `standard_huffman`* (Standard Two-Lowest Frequency Merge), `shannon_fano` (Shannon-Fano Top-Down Cumulative Split) | `subset_dp_exact`* (Exact Minimum-Cost Prefix Tree Subset DP $O(3^N)$, $N \le 14$, `EXACT`) |
| `set_cover` | Set Cover Problem | `MINIMIZE` | `max_newly_covered`* (Max Newly Covered Elements) | `subset_dp_exact`* (Universe Bitmask Shortest-Path BFS $O(M \cdot 2^U)$, $U \le 20$, `EXACT`), `exhaustive_exact` (Exhaustive $2^M$ Subset Enumeration, `EXACT`) |
| `bin_packing` | Bin Packing Problem | `MINIMIZE` | `first_fit_decreasing`* (FFD), `best_fit_decreasing` (BFD), `first_fit` (Online), `next_fit` (Online) | `held_karp_exact`* (Exact Subset DP $O(N \cdot 2^N)$, $N \le 16$, `EXACT`), `exhaustive_exact` (Exhaustive Partition Search $N \le 10$, `EXACT`) |

---

## (c) Module Line Counts

Measured across source trees excluding build/dependency/VCS artifacts via PowerShell:

```powershell
$mods = [ordered]@{ engine=@('engine\include','engine\src','engine\CMakeLists.txt'); engine_tests=@('engine\tests'); backend=@('backend\src\main','backend\pom.xml'); backend_tests=@('backend\src\test'); frontend=@('frontend\src'); docs=@('docs','README.md','CODE_REPORT.md') }
foreach ($k in $mods.Keys) { $files = Get-ChildItem -Path $mods[$k] -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.FullName -notmatch '\\(build|build-linux|build-win|target|target-linux|node_modules|\.git|dist|screenshots)(\\|$)' }; $lines = ($files | Get-Content | Measure-Object -Line).Lines; Write-Output "$k : $($files.Count) files, $lines lines" }
```

| Module | Scope | Files | Total Lines |
| :--- | :--- | ---: | ---: |
| `engine` | `engine/include`, `engine/src`, `engine/CMakeLists.txt` | 47 | 8,184 |
| `engine_tests` | `engine/tests` | 16 | 2,023 |
| `backend` | `backend/src/main`, `backend/pom.xml` | 75 | 5,005 |
| `backend_tests` | `backend/src/test` | 22 | 2,167 |
| `frontend` | `frontend/src` | 36 | 9,855 |
| `docs` | `docs`, `README.md`, `CODE_REPORT.md` (excl. screenshots) | 27 | 5,131 |

---

## (d) Full Linux Verification Suite (`scripts/test-linux.ps1`)

Executed cleanly in Docker (`engine-dev`, `maven:3.9-eclipse-temurin-21`, `node:22-bookworm-slim`) after all code and security hardening changes on `extraordinary-v3`:

| Layer | Command | Result | Elapsed / Details |
| :--- | :--- | :--- | :--- |
| **C++ Engine** | `ctest --output-on-failure` | **84 / 84 passed** (`0 failed`) | `Total Test time (real) = 5.83 sec` |
| **Spring Boot Backend** | `./mvnw -B test` (vs Linux engine binary) | **57 / 57 passed** (`0 failed, 0 errors, 0 skipped`) | `Total time: 20.285 s` |
| **Frontend Lint** | `oxlint` | **0 warnings, 0 errors** | `204ms` across `36` files (`116` rules, `18` threads) |
| **Frontend Tests** | `vitest --run` | **8 / 8 files, 28 / 28 tests passed** | `Duration 1.82s` |
| **Frontend Build** | `tsc -b && vite build` | **0 errors** | `47 modules transformed`, `built in 514ms`, JS bundle `424.56 kB` (`gzip: 121.67 kB`) |

---

## (e) Independent Oracle, Minimization, SHA-256 & Integrity Test Evidence

### Randomized Brute-Force / Reference Cross-Checks
- `coin_change`: `CoinChangeTest.DpAndBfsMatchBruteForceOver5000RandomInstances` (`5,000` random instances) — [test_coin_change.cpp](../engine/tests/unit/test_coin_change.cpp#L115-L121)
- `knapsack_01`: `Knapsack01Test.DpMatchesBruteForceOver5000RandomInstances` (`5,000` random instances) — [test_knapsack_01.cpp](../engine/tests/unit/test_knapsack_01.cpp#L113-L120)
- `activity_selection`: `ActivitySelectionTest.EarliestStartTimeFailsAndDpMatchesBruteForceOver5000Instances` (`5,000` random instances) — [test_activity_selection.cpp](../engine/tests/unit/test_activity_selection.cpp#L84-L102)
- `fractional_knapsack`: `FractionalKnapsackTest.WeightedMedianAndDualityCertificateMatchReferenceOver5000Instances` (`5,000` random instances) — [test_fractional_knapsack.cpp](../engine/tests/unit/test_fractional_knapsack.cpp#L121-L128)
- `huffman_coding`: `HuffmanCodingTest.SubsetDPMatchesBruteForceOver5000RandomInstances` (`5,000` random instances) — [test_huffman_coding.cpp](../engine/tests/unit/test_huffman_coding.cpp#L107-L119)
- `set_cover`: `SetCoverTest.CrossChecks3500RandomInstancesAgainstExhaustiveSubsetOracle` (`3,500` random instances) — [test_set_cover.cpp](../engine/tests/unit/test_set_cover.cpp#L78-L80)
- `bin_packing`: `BinPackingTest.CrossChecks3500RandomInstancesAgainstExhaustivePartitionOracle` (`3,500` random instances) — [test_bin_packing.cpp](../engine/tests/unit/test_bin_packing.cpp#L55-L57)
- `coin_certifier`: `CoinCertifierTest.Randomized20000SystemsMatchExactReferenceUpToTwiceBound` (`20,000` random coin systems checked up to $2\times$ Kozen-Zaks bound) — [test_certifiers.cpp](../engine/tests/unit/test_certifiers.cpp#L89-L91)
- `knapsack_01` (`density_or_best_item` 1/2-approx): `LabsTest.KnapsackDensityOrBestItemOverridesSingleHugeItemAndNeverExceedsTwo` (`1,000` random instances) — [test_labs.cpp](../engine/tests/unit/test_labs.cpp#L31)

### Minimization Mutation & End-to-End Minimality Checks
- `MinimizationTest.CoinChangeReducesRedundantDenominations`, `Knapsack01ReducesNonEssentialItems`, `FractionalKnapsackReducesNonEssentialItems`, `UnsupportedProblemReturnsExplicitUnsupportedStatus` — [test_minimization.cpp](../engine/tests/unit/test_minimization.cpp#L28-L78)
- `SetCoverTest.SearchMinimizerAndForensicsWorkEndToEnd` & `BinPackingTest.SearchMinimizerAndForensicsWorkEndToEnd` — [test_set_cover.cpp](../engine/tests/unit/test_set_cover.cpp#L105-L128), [test_bin_packing.cpp](../engine/tests/unit/test_bin_packing.cpp#L74-L97)
- `ForensicsTest.ForensicReportMatchesMinimizedInstanceNotUnminimizedCandidate` — [test_forensics.cpp](../engine/tests/unit/test_forensics.cpp#L64-L74)

### SHA-256 NIST Vectors & Tamper-Rejection Checks
- **C++ Canonical JSON + FIPS 180-4 NIST CAVP Vectors:** `SerializationTest.Sha256MatchesNistTestVectorsAndCanonicalizesJson` — [test_serialization.cpp](../engine/tests/unit/test_serialization.cpp#L98-L107)
- **Java Canonical JSON + FIPS 180-4 NIST CAVP Vectors (including `null` gap handling for `FEASIBILITY_FAILURE`):** `ReproducibilityServiceTest#testNistVectorsAndCanonicalJson` & `#testIntegrityHashStabilityAndSensitivity` — [ReproducibilityServiceTest.java](../backend/src/test/java/com/greedybreaker/unit/ReproducibilityServiceTest.java#L24-L40)
- **Backend Tamper Rejection:** `ExperimentServiceIntegrityTest#rejectsTamperedEngineIntegrityHash`, `#rejectsTamperedEngineResultDigest` ([ExperimentServiceIntegrityTest.java](../backend/src/test/java/com/greedybreaker/unit/ExperimentServiceIntegrityTest.java#L102-L119)) and `ExperimentEndToEndIntegrationTest#testSha256IntegrityHashAndReproductionVerification`, `#testSeedSensitivityAndTamperRejection` ([ExperimentEndToEndIntegrationTest.java](../backend/src/test/java/com/greedybreaker/integration/ExperimentEndToEndIntegrationTest.java#L356-L406))

---

## (f) Theory Certifiers & Currency Audit Results

### Coin System Certifier (`POST /api/v1/certify/coin-system`)

| Input Denominations | Verdict | Kozen-Zaks Bound ($c_{n-1}+c_n$) | Amounts Checked | Smallest Counterexample | Greedy vs Optimal |
| :--- | :--- | ---: | ---: | ---: | :--- |
| `[1, 3, 4]` | `NON_CANONICAL` | `7` | `6` | `6` | `[4, 1, 1]` (3) vs `[3, 3]` (2) |
| `[1, 5, 10, 25]` | `CANONICAL` | `35` | `34` | `null` | Exact for all $a \in [1, 34]$ |

### Full Currency Audit (`GET /api/v1/currencies/audit`, `stats_checked_range = 2000`; initial T4 snapshot ran with `needs_verification: true` prior to adding `USD` `$2 = 200` and `JPY` `¥2,000 = 2000`; re-verified `2026-11-30` with `needs_verification: false` via `AtmAndCurrencyControllerTest` & `AtmCurrencyTest.VerifiedWorldCurrenciesAndScalingVariantsAuditViaRouter`, yielding identical Kozen-Zaks bounds and verdicts)

| Code | Name | Verdict | Kozen-Zaks Bound | Amounts Checked | Smallest CX | Greedy vs Optimal @ CX | Failed Amounts (`1..2000`) | Avg Extra Coins | Max Extra Coins |
| :--- | :--- | :--- | ---: | ---: | ---: | :--- | ---: | ---: | ---: |
| `USD` | United States Dollar (Cents) | `CANONICAL` | 15,000 | 14,999 | `null` | — | 0 | 0.0000 | 0 |
| `EUR` | Euro (Euro Cents) | `CANONICAL` | 30,000 | 29,999 | `null` | — | 0 | 0.0000 | 0 |
| `INR` | Indian Rupee (Base 1 INR Units) | `CANONICAL` | 700 | 699 | `null` | — | 0 | 0.0000 | 0 |
| `GBP` | Pound Sterling (Pence) | `CANONICAL` | 7,000 | 6,999 | `null` | — | 0 | 0.0000 | 0 |
| `JPY` | Japanese Yen | `CANONICAL` | 15,000 | 14,999 | `null` | — | 0 | 0.0000 | 0 |
| `GBP_PRE_1971` | Pre-Decimal British Coinage (Historical Old Pence) | `NON_CANONICAL` | 90 | 48 | `48` | `[30, 12, 6]` vs `[24, 24]` | 198 | 0.0990 | 1 |
| `SYNTH_134` | Synthetic Textbook Counterexample `{1, 3, 4}` | `NON_CANONICAL` | 7 | 6 | `6` | `[4, 1, 1]` vs `[3, 3]` | 499 | 0.2495 | 1 |

### Matroid Certifier (`POST /api/v1/certify/matroid`, `seed = 42`, `weight_trials = 25`)

| Preset | Verdict | $\|E\|$ ($n$) | $\|\mathcal{I}\|$ | Non-Empty | Hereditary | Exchange | Axiom Violated | Random Trials Matched? | Witness / Counterexample |
| :--- | :--- | ---: | ---: | :---: | :---: | :---: | :--- | :---: | :--- |
| `uniform` | `MATROID` | 4 | 11 | `true` | `true` | `true` | `NONE` | `true` | — |
| `partition` | `MATROID` | 4 | 9 | `true` | `true` | `true` | `NONE` | `true` | — |
| `graphic_k4` | `MATROID` | 6 | 38 | `true` | `true` | `true` | `NONE` | `true` | — |
| `path3_matchings` | `NOT_MATROID` | 3 | 5 | `true` | `true` | `false` | `EXCHANGE` | `false` | `greedy=[1]` (val `3`) vs `optimal=[0, 2]` (val `4`) |

---

## (g) Cash Machine Lab & Currency Repair

### Bounded ATM Direct Audit (`POST /api/v1/atm/audit`)
- **Input:** `denominations = [500, 200, 100]`, `counts = [1, 3, 0]`, `amount = 600`
- **Outcome:** `GREEDY_FAILS_OPTIMAL_EXISTS`
  - `greedy_feasible = false` (`greedy_breakdown = [0, 0, 0]`)
  - `optimal_feasible = true`, `optimal_notes = 3`, `optimal_breakdown = [0, 3, 0]` (`200 x 3 = 600`)

### Bounded ATM Monte Carlo Depletion (`POST /api/v1/atm/audit`)
- **Parameters:** `denominations = [500, 200, 100]`, `counts = [3, 6, 3]`, `min = 100`, `max = 1500`, `step = 100`, `mc_trials = 50`, `seed = 42`
- **Depletion Model:** Per trial, `1..8` uniform random withdrawals sampled from `[min, max]` step grid are applied to the cassette stock before running greedy vs bounded binary-split DP on each target amount.

| Amount | Optimal Feasible Trials (out of 50) | Greedy Failures | Greedy Failure Rate | Avg Extra Notes |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 38 | 0 | 0.0000 | 0.0000 |
| 200 | 42 | 0 | 0.0000 | 0.0000 |
| 300 | 26 | 0 | 0.0000 | 0.0000 |
| 400 | 28 | 0 | 0.0000 | 0.0000 |
| 500 | 20 | 0 | 0.0000 | 0.0000 |
| **600** | **21** | **1** | **0.0476** | **0.0000** |
| 700 | 17 | 0 | 0.0000 | 0.0000 |
| 800 | 13 | 0 | 0.0000 | 0.0000 |
| 900 | 16 | 0 | 0.0000 | 0.0000 |
| 1000 | 11 | 0 | 0.0000 | 0.0000 |
| 1100 | 12 | 0 | 0.0000 | 0.0000 |
| 1200 | 11 | 0 | 0.0000 | 0.0000 |
| 1300 | 11 | 0 | 0.0000 | 0.0000 |
| 1400 | 11 | 0 | 0.0000 | 0.0000 |
| 1500 | 10 | 0 | 0.0000 | 0.0000 |

### Single-Denomination Coin System Repair (`POST /api/v1/currencies/repair`)
- `{1, 3, 4}` -> `status = REPAIRED`, `added_denomination = 2`, `candidates_tested = 1`, `repaired_denominations = [1, 2, 3, 4]`
- `GBP_PRE_1971` (`[1, 3, 6, 12, 24, 30, 60]`) -> `status = REPAIRED`, `added_denomination = 18`, `candidates_tested = 14`, `repaired_denominations = [1, 3, 6, 12, 18, 24, 30, 60]`

---

## (h) Ratio Hunter Lower Bounds (`POST /api/v1/labs/ratio-hunt`, `seed = 42`, `restarts = 6`, `steps = 40`)

| Problem | Strategy | Evals | Best Ratio | Greedy | Optimal | Theoretical Bound Note | Worst Discovered Instance (JSON) |
| :--- | :--- | ---: | ---: | ---: | ---: | :--- | :--- |
| `knapsack_01` | `value_density_descending` | 366 | `9.5455` | 11.0 | 105.0 | Unbounded OPT/Greedy | `{"capacity": 34.0, "items": [{"id": 1, "value": 41.0, "weight": 34.0}, {"id": 2, "value": 11.0, "weight": 2.0}, {"id": 3, "value": 98.0, "weight": 34.0}, {"id": 4, "value": 105.0, "weight": 34.0}]}` |
| `knapsack_01` | `density_or_best_item` | 366 | `1.5000` | 14.0 | 21.0 | $\text{OPT}/\text{Greedy} \le 2.0$ (empirical search is not a proof) | `{"capacity": 19.0, "items": [{"id": 1, "value": 10.0, "weight": 17.0}, {"id": 2, "value": 6.0, "weight": 6.0}, {"id": 3, "value": 14.0, "weight": 16.0}, {"id": 4, "value": 7.0, "weight": 1.0}]}` |
| `knapsack_01` | `max_value_first` | 366 | `2.2584` | 89.0 | 201.0 | Unbounded OPT/Greedy | `{"capacity": 39.0, "items": [{"id": 1, "value": 89.0, "weight": 39.0}, {"id": 2, "value": 73.0, "weight": 3.0}, {"id": 3, "value": 59.0, "weight": 3.0}, {"id": 4, "value": 69.0, "weight": 21.0}]}` |
| `knapsack_01` | `min_weight_first` | 366 | `157.0000` | 1.0 | 157.0 | Unbounded OPT/Greedy | `{"capacity": 18.0, "items": [{"id": 1, "value": 136.0, "weight": 18.0}, {"id": 2, "value": 1.0, "weight": 3.0}, {"id": 3, "value": 157.0, "weight": 18.0}, {"id": 4, "value": 61.0, "weight": 17.0}]}` |
| `coin_change` | `largest_denomination_first` | 255 | `7.5000` | 15.0 | 2.0 | Arbitrarily large Greedy/OPT gap | `{"denominations": [1, 20, 35, 41], "target": 55}` |
| `activity_selection` | `shortest_interval` | 205 | `4.0000` | 1.0 | 4.0 | Unbounded OPT/Greedy gap | `{"activities": [{"duration": 16, "finish_time": 34, "id": 1, "start_time": 18}, {"duration": 6, "finish_time": 16, "id": 2, "start_time": 10}, {"duration": 4, "finish_time": 31, "id": 3, "start_time": 27}, {"duration": 6, "finish_time": 10, "id": 4, "start_time": 4}, {"duration": 5, "finish_time": 24, "id": 5, "start_time": 19}]}` |
| `activity_selection` | `earliest_start_time` | 205 | `3.0000` | 1.0 | 3.0 | Unbounded OPT/Greedy gap | `{"activities": [{"duration": 16, "finish_time": 34, "id": 1, "start_time": 18}, {"duration": 6, "finish_time": 30, "id": 2, "start_time": 24}, {"duration": 3, "finish_time": 36, "id": 3, "start_time": 33}, {"duration": 7, "finish_time": 37, "id": 4, "start_time": 30}, {"duration": 5, "finish_time": 24, "id": 5, "start_time": 19}]}` |
| `activity_selection` | `earliest_finish_time` | 205 | `1.0000` | 4.0 | 4.0 | Optimal matroidal schedule (`ratio = 1.0`) | `{"activities": [{"duration": 5, "finish_time": 11, "id": 1, "start_time": 6}, {"duration": 3, "finish_time": 13, "id": 2, "start_time": 10}, {"duration": 9, "finish_time": 30, "id": 3, "start_time": 21}, {"duration": 5, "finish_time": 21, "id": 4, "start_time": 16}, {"duration": 18, "finish_time": 48, "id": 5, "start_time": 30}]}` |
| `huffman_coding` | `shannon_fano` | 84 | `1.0000` | 153.0 | 153.0 | Can exceed Huffman within requested `n = 5` search budget | `{"symbols": [{"frequency": 5, "id": 1, "symbol": "A"}, {"frequency": 58, "id": 2, "symbol": "B"}, {"frequency": 3, "id": 3, "symbol": "C"}, {"frequency": 3, "id": 4, "symbol": "D"}, {"frequency": 28, "id": 5, "symbol": "E"}]}` |
| `huffman_coding` | `standard_huffman` | 84 | `1.0000` | 153.0 | 153.0 | Optimal prefix-free code (`ratio = 1.0`) | `{"symbols": [{"frequency": 5, "id": 1, "symbol": "A"}, {"frequency": 58, "id": 2, "symbol": "B"}, {"frequency": 3, "id": 3, "symbol": "C"}, {"frequency": 3, "id": 4, "symbol": "D"}, {"frequency": 28, "id": 5, "symbol": "E"}]}` |

---

## (i) Complexity Lab Scaling (`POST /api/v1/labs/complexity` / CLI `complexity_lab`, `warmup_iterations = 3`, `repeats = 7`, `seed = 42`)

Environment reported by C++ kernel: `Intel(R) Core(TM) Ultra 5 125H` (`18` logical CPUs), `Linux 6.6.114.1-microsoft-standard-WSL2` (`containerized: true`), `GNU g++ 14.4.0`, `C++20`, `Release (-O3 -DNDEBUG)`, `std::chrono::steady_clock`.

Engine disclosure returned on every response:
> *"Empirical log-log OLS slopes reflect container CPU scheduling, caches, constant factors, and secondary inputs (e.g. capacity W or target T); they illustrate scaling empirically and are NOT a formal asymptotic proof."*

| Problem | Greedy Strategy vs Exact Oracle | Greedy OLS Slope ($R^2$) | Oracle OLS Slope ($R^2$) | Config Digest Prefix | Median & IQR `(N, g_med_us [iqr], o_med_us [iqr])` |
| :--- | :--- | :---: | :---: | :--- | :--- |
| `knapsack_01` | `value_density_descending` vs `dp_exact` ($W=12N$) | `1.0084` (`0.9894`) | `1.6792` (`0.9982`) | `b87981a54a59f3da` | `(8, 10.86 [0.06], 1.23 [0.04])`, `(16, 25.09 [2.71], 3.21 [0.10])`, `(32, 49.66 [2.89], 10.42 [1.37])`, `(64, 126.65 [24.88], 33.71 [1.46])`, `(128, 194.10 [105.39], 109.16 [0.37])`, `(256, 351.82 [39.74], 405.81 [11.95])` |
| `coin_change` | `largest_denomination_first` vs `dp_exact` ($T=\max(60, 25N)$) | `0.9862` (`0.8064`) | `1.4157` (`0.9705`) | `46a0649d495c6db3` | `(4, 4.91 [0.09], 1.11 [0.01])`, `(6, 9.80 [0.38], 2.07 [0.29])`, `(8, 20.36 [3.82], 4.02 [0.53])`, `(12, 12.98 [2.97], 4.80 [0.14])`, `(16, 22.82 [2.03], 7.44 [0.71])`, `(20, 31.36 [1.29], 12.85 [0.75])` |
| `activity_selection` | `earliest_finish_time` vs `dp_exact` | `0.8783` (`0.9901`) | `0.9686` (`0.9725`) | `692a43b7dea3b487` | `(16, 14.56 [1.06], 0.55 [0.02])`, `(32, 21.12 [2.56], 1.07 [0.04])`, `(64, 53.48 [11.62], 2.12 [0.27])`, `(128, 77.56 [6.86], 2.84 [1.01])`, `(256, 152.00 [30.03], 6.30 [0.21])`, `(512, 293.35 [12.15], 19.70 [5.85])` |
| `fractional_knapsack` | `value_density_descending` vs `continuous_lp_exact` | `1.0175` (`0.9982`) | `1.0926` (`0.9625`) | `887c9a851d8ed358` | `(16, 18.15 [2.88], 7.94 [0.33])`, `(32, 33.40 [3.77], 18.05 [0.69])`, `(64, 75.79 [3.35], 34.86 [1.07])`, `(128, 134.89 [2.83], 57.03 [10.51])`, `(256, 286.91 [5.48], 271.09 [71.53])`, `(512, 620.08 [25.09], 283.92 [21.40])` |
| `huffman_coding` | `shannon_fano` vs `subset_dp_exact` ($O(3^N)$, $N \le 12$) | `1.1786` (`0.9872`) | `7.0575` (`0.9478`) | `671381300b2a9d77` | `(4, 1.21 [0.01], 0.27 [0.01])`, `(6, 2.05 [0.13], 1.06 [0.01])`, `(8, 2.49 [0.01], 9.08 [0.49])`, `(10, 3.50 [0.06], 79.63 [0.44])`, `(12, 4.63 [0.62], 628.87 [14.10])` |

---

## (j) Deterministic Reproducibility & Canonical Digest Verification

Configuration: `coin_change`, `largest_denomination_first`, `dp_exact`, `mode = WORST`, `strategy = RANDOMIZED`, `max_candidates = 50`, `denomination_count = [3, 4]`, `denomination_range = [1, 15]`, `target_range = [4, 20]`.

| Run | Experiment ID | Seed | Evals | CX Found | SHA-256 `integrity_hash` | SHA-256 `result_digest` | Original vs Minimized CX |
| :--- | :--- | ---: | ---: | ---: | :--- | :--- | :--- |
| **Seed 42 Run A** | `exp-d8c619a5` | 42 | 50 | 9 | `909f1b4625d8bfe2bdafb36783e7f5ce1576165df524c6dc630e3d1512d41138` | `9287eb317010927740d830e8668a361cc3cde10e54bee3518fe396c7d516b15a` | `{"denominations":[2,7,8],"target":17}` -> `{"denominations":[2,7],"target":8}` (`FEASIBILITY_FAILURE`, `opt=4.0`, `steps=5`) |
| **Seed 42 Run B** | `exp-611036b5` | 42 | 50 | 9 | `909f1b4625d8bfe2bdafb36783e7f5ce1576165df524c6dc630e3d1512d41138` | `9287eb317010927740d830e8668a361cc3cde10e54bee3518fe396c7d516b15a` | **Byte-identical hashes & witness** |
| **Seed 99** | `exp-15e01648` | 99 | 50 | 17 | `b52d7be8560a37118b11e71a68d685cd9454e45504f7f4df305e5f441b189df2` | `6e63fb689e8ade264a6f6024e3c8705de37e2543278b7517d74cb4cf21d6f31a` | `{"denominations":[5,12,14],"target":20}` -> `{"denominations":[5,11],"target":15}` (`FEASIBILITY_FAILURE`, `opt=3.0`, `steps=5`) |

---

## (k) Real Minimal Counterexamples (All 7 Problem Families)

Every witness below was produced end-to-end via `/api/v1/experiments` -> `/validate` -> `/run` and persisted through backend SHA-256 verification.

| Problem | Exp ID | Strategy / Oracle | Search / Seed / Evals | Min Greedy vs Optimal | Div Step | Critical Greedy Action vs Optimal Alternative | Reduction Steps | Minimal Counterexample Instance (JSON) |
| :--- | :--- | :--- | :--- | :---: | :---: | :--- | ---: | :--- |
| `coin_change` | `exp-4112a6f3` | `largest_denomination_first` / `dp_exact` | `GUIDED` (`42`, `1`) | `3.0` vs `2.0` (`OPTIMALITY_FAILURE`) | 0 | `Selected coin 4` vs `Optimal selection uses coin 3` | 0 | `{"denominations": [1, 3, 4], "target": 6}` |
| `knapsack_01` | `exp-b8edb528` | `value_density_descending` / `dp_exact` | `GUIDED` (`42`, `1`) | `13.0` vs `20.0` (`OPTIMALITY_FAILURE`) | 0 | `Selected Item 1 (v=13.000000, w=2.000000)` vs `Optimal solution excludes item 1 to preserve capacity for higher total value set.` | 3 | `{"capacity": 4.0, "items": [{"id": 1, "value": 13.0, "weight": 2.0}, {"id": 3, "value": 20.0, "weight": 4.0}]}` |
| `fractional_knapsack` | `exp-731f3cf1` | `min_weight_first` / `continuous_lp_exact` | `RANDOMIZED` (`42`, `2`) | `0.3333` vs `3.4` (`OPTIMALITY_FAILURE`) | 0 | `Selected 33.333333% of Item 1 (v=1.000000, w=6.000000)` vs `Prioritize higher value-density items per LP threshold optimality.` | 6 | `{"capacity": 2.0, "items": [{"id": 1, "value": 1.0, "weight": 6.0}, {"id": 3, "value": 17.0, "weight": 10.0}]}` |
| `activity_selection` | `exp-1aef7003` | `shortest_interval` / `dp_exact` | `GUIDED` (`42`, `2`) | `1.0` vs `2.0` (`OPTIMALITY_FAILURE`) | 0 | `Scheduled Activity 4 [4, 6]` vs `Alternative optimal choice set` | 1 | `{"activities": [{"duration": 5, "finish_time": 6, "id": 2, "start_time": 1}, {"duration": 3, "finish_time": 4, "id": 3, "start_time": 1}, {"duration": 2, "finish_time": 6, "id": 4, "start_time": 4}]}` |
| `huffman_coding` | `exp-5782949c` | `shannon_fano` / `subset_dp_exact` | `GUIDED` (`42`, `1`) | `230.0` vs `228.0` (`OPTIMALITY_FAILURE`) | 0 | `Split at index 1 (subset difference 8)` vs `Alternative optimal choice set` | 0 | `{"symbols": [{"frequency": 36, "id": 1, "symbol": "S1"}, {"frequency": 18, "id": 2, "symbol": "S2"}, {"frequency": 16, "id": 3, "symbol": "S3"}, {"frequency": 15, "id": 4, "symbol": "S4"}, {"frequency": 15, "id": 5, "symbol": "S5"}]}` |
| `set_cover` | `exp-1afa4445` | `max_newly_covered` / `subset_dp_exact` | `GUIDED` (`42`, `1`) | `3.0` vs `2.0` (`OPTIMALITY_FAILURE`) | 0 | `Selected Subset 3 (+4 covered)` vs `Choose exact disjoint optimal cover subsets.` | 0 | `{"subsets": [{"elements": [0, 2, 4], "id": 1}, {"elements": [1, 3, 5], "id": 2}, {"elements": [0, 1, 2, 3], "id": 3}], "universe_size": 6}` |
| `bin_packing` | `exp-4f2d5e9b` | `first_fit_decreasing` / `held_karp_exact` | `GUIDED` (`42`, `1`) | `3.0` vs `2.0` (`OPTIMALITY_FAILURE`) | 5 | `Placed Item 6 (size=2) -> Bin 3` vs `Re-partition earlier items cleanly to stay within 2 bins.` | 0 | `{"bin_capacity": 10, "items": [{"id": 1, "size": 5}, {"id": 2, "size": 4}, {"id": 3, "size": 4}, {"id": 4, "size": 3}, {"id": 5, "size": 2}, {"id": 6, "size": 2}]}` |

---

## (l) Known Limitations & Scope Boundaries

Full details are maintained in [DEVIATIONS.md](DEVIATIONS.md). Key verified boundaries:
1. **Exact Oracle Size Ceilings:** `huffman_coding` `subset_dp_exact` is exact for $N \le 14$; `knapsack_01` `dp_exact` scales rational weights within `W_scaled <= 250,000` and `5,000,000` DP cells (falling back to exact subset search for $N \le 16$, or conservative-rounding `APPROXIMATION` above bounds; `exhaustive_exact` capped at $N \le 20$); `set_cover` `subset_dp_exact` is exact for $U \le 20$; `bin_packing` `held_karp_exact` is exact for $N \le 16$ (`exhaustive_exact` $N \le 10$). Above exact bounds, oracles explicitly report `APPROXIMATION` and `core::verify()` never certifies false counterexamples.
2. **Certifier Bounds:** `certify_coin` supports `denominations.size() <= 25` and `max_denomination <= 50,000` via exact Kozen-Zaks bounded DP (Pearson's $O(n^3)$ test is omitted). `certify_matroid` checks explicit bitmask families up to $n \le 12$ ($4,096$ subsets).
3. **Repair & ATM Bounds:** `repair_coin` searches single integer additions $d \in [2, \min(c_{n-1}+c_n, 250)]$. `atm_audit` Monte Carlo simulates `1..8` uniform random draws from the configured amount grid.
4. **Currency Dataset Verification:** All 7 records in [data/currencies.json](../data/currencies.json) were audited on `2026-11-30` against primary central-bank, mint, and archival/literature references (`source_name`, `reference_url`, `verification_date`, `exclusions`, `"needs_verification": false`).
5. **Windows Smart App Control & Digest Semantics:** Unsigned freshly built C++/Node native binaries are blocked on Smart App Control Windows hosts; Docker Linux containers provide the canonical build/test runtime. `integrity_hash` and `result_digest` are unkeyed SHA-256 canonical JSON integrity digests, not asymmetric digital signatures.
6. **CI & Deferred Stretch Items:** [ci.yml](../.github/workflows/ci.yml) was updated to invoke runner-installed `mvn -B test` after remote run `46572822926` failed downloading `apache-maven-3.9.9-bin.zip` via `./mvnw`, and awaits a fresh remote GitHub Actions run after push; custom heuristic DSL and additional TSP/WIS families remain deferred.
