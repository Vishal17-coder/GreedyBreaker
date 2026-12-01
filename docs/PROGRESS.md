# GreedyBreaker Implementation Progress Log

Append-only chronological record of verified milestone tiers on branch `extraordinary-v3`, with real Linux Docker test outputs and microbenchmark measurements.

---

## Tier 0 — Phase 0 Evidence, Benchmark & Tamper-Rejection Verification

- **Summary of Verification & Code Hardening:**
  - Verified [`docs/PHASE0_REPORT.md`](PHASE0_REPORT.md) and [`docs/DEVIATIONS.md`](DEVIATIONS.md) are present and aligned.
  - Benchmarked `greedybreaker_cli` (`Release` Linux build) before P0.1 (`1679bd7`, parent of `e369885`) vs `HEAD` (`8131851`) on fixed `RANDOMIZED` (`seed=42`, `max_candidates=5000`, `dp_exact`) configurations across 5 timed runs:
    - `knapsack_01`: pre-P0.1 `89,170.0` eng inst/s (`56.07 ms`) vs `HEAD` `90,284.3` eng inst/s (`55.38 ms`, **1.01x**) — no slowdown.
    - `coin_change`: pre-P0.1 `150,477.5` eng inst/s (`32.80 ms`, `4935` evals) vs `HEAD` `186,408.9` eng inst/s (`26.82 ms`, `5000` evals, **1.24x faster**).
  - Hardened [`backend/src/main/java/com/greedybreaker/service/ExperimentService.java`](../backend/src/main/java/com/greedybreaker/service/ExperimentService.java) so `runExperiment` actively throws `EngineExecutionException` when engine-emitted `integrity_hash` or `result_digest` mismatches Java recomputation, and `reproduceExperiment` verifies stored `integrityHash` against freshly recomputed `expectedOrigIntegrity` as well as reproduction hashes.
  - Added [`backend/src/test/java/com/greedybreaker/unit/ExperimentServiceIntegrityTest.java`](../backend/src/test/java/com/greedybreaker/unit/ExperimentServiceIntegrityTest.java) and expanded [`ExperimentEndToEndIntegrationTest.java`](../backend/src/test/java/com/greedybreaker/integration/ExperimentEndToEndIntegrationTest.java) & [`ReproducibilityServiceTest.java`](../backend/src/test/java/com/greedybreaker/unit/ReproducibilityServiceTest.java) for `RANDOMIZED_SAMPLE`, `PARTIAL` early-stop (`ANY`), `TIMED_OUT` status mapping, seed sensitivity (`integrity_hash` + `result_digest`), and DB/engine hash tamper rejection.

- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
```text
=== [Linux Engine] Running CTest ===
53/53 Test #53: ForensicsTest.ForensicReportMatchesMinimizedInstanceNotUnminimizedCandidate .................   Passed    0.03 sec
100% tests passed, 0 tests failed out of 53
Total Test time (real) =   2.47 sec

=== [Linux Backend] Running Maven tests against Linux engine binary ===
Tests run: 11, Failures: 0, Errors: 0, Skipped: 0 -- ExperimentEndToEndIntegrationTest
Tests run: 3, Failures: 0, Errors: 0, Skipped: 0 -- ExperimentServiceIntegrityTest
Tests run: 41, Failures: 0, Errors: 0, Skipped: 0
BUILD SUCCESS (Total time: 31.213 s)

=== [Linux Frontend] Running npm ci, typecheck, lint, test, build ===
oxlint: Found 0 warnings and 0 errors (20 files, 207ms)
vitest: Test Files 2 passed (2), Tests 11 passed (11) (1.97s)
vite build: 37 modules transformed, built in 628ms
```

---

## Tier 1 — One-Command Docker Demo & Health Readiness

- **Summary of Changes:**
  - Added multi-stage [`Dockerfile`](../Dockerfile): Stage 1 builds C++20 `greedybreaker_cli` (`gcc:14` + CMake/Ninja, `-DBUILD_TESTING=OFF`, static libgcc/libstdc++); Stage 2 builds React 19 Vite bundle; Stage 3 copies `dist` into `backend/src/main/resources/static` and packages Spring Boot JAR; Stage 4 runs on `eclipse-temurin:21-jre` as non-root `uid=1001(greedybreaker)` with `GREEDYBREAKER_ENGINE_PATH=/app/bin/greedybreaker_cli` and `HEALTHCHECK`.
  - Added [`docker-compose.yml`](../docker-compose.yml) (single service on `8080`, named `greedybreaker_db` volume for `/app/data/greedybreaker`, optional AI env vars commented out) and [`.dockerignore`](../.dockerignore).
  - Added [`HealthController.java`](../backend/src/main/java/com/greedybreaker/controller/HealthController.java) (`GET /api/v1/health` and `/health`), [`SpaWebConfig.java`](../backend/src/main/java/com/greedybreaker/config/SpaWebConfig.java) (SPA history fallback without shadowing `/api/**`), [`HealthControllerTest.java`](../backend/src/test/java/com/greedybreaker/integration/HealthControllerTest.java), and `BUILD_TESTING` CMake option in [`engine/CMakeLists.txt`](../engine/CMakeLists.txt).

- **Live Container Verification (`docker compose up -d --build`):**
  - `docker compose exec -T greedybreaker id` -> `uid=1001(greedybreaker) gid=1001(greedybreaker)`
  - `GET /api/v1/health` -> `{"status":"UP","engine":"UP","database":"UP"}` (`docker compose ps` -> `(healthy)`)
  - `GET /api/v1/problems` -> returned all 5 problem families (`coin_change`, `knapsack_01`, `activity_selection`, `fractional_knapsack`, `huffman_coding`)
  - `POST /api/v1/experiments` (`{1,3,4}`, target `6`) -> `exp-4648ff8d` (`CREATED`) -> `POST /run` -> `COMPLETED`: greedy `[4, 1, 1]` (3.0) vs exact DP `[3, 3]` (2.0), `integrity_hash=21de2de9...`, `result_digest=2de08028...`; verified `GET /` (`200`), `GET /experiments/exp-4648ff8d` (`200`), and DB persistence across `docker compose restart`.

- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
```text
=== [Linux Engine] Running CTest ===
100% tests passed, 0 tests failed out of 53
Total Test time (real) =   3.19 sec

=== [Linux Backend] Running Maven tests against Linux engine binary ===
Tests run: 1, Failures: 0, Errors: 0, Skipped: 0 -- HealthControllerTest
Tests run: 42, Failures: 0, Errors: 0, Skipped: 0
BUILD SUCCESS (Total time: 35.007 s)

=== [Linux Frontend] Running npm ci, typecheck, lint, test, build ===
oxlint: Found 0 warnings and 0 errors (20 files, 208ms)
vitest: Test Files 2 passed (2), Tests 11 passed (11) (1.17s)
vite build: 37 modules transformed, built in 547ms
```

---

## Tier 2 — Research Workbench UI Redesign & Forensic Replay Player

- **Summary of Changes:**
  - Replaced legacy stylesheet and top nav with a responsive CSS-variable design token system supporting light & dark modes (`ThemeProvider.tsx`, `ThemeContext.ts`, `ThemeToggle`, `localStorage` guarded with `try/catch` + `prefers-color-scheme` fallback) and accessible sidebar + sticky topbar shell (`Navigation.tsx`, `AppShell`).
  - Added reusable workbench components in [`Shared.tsx`](../frontend/src/components/Shared.tsx) and [`ToastProvider.tsx`](../frontend/src/components/ToastProvider.tsx): `Card`, `StatTile`, `Badge`, `Tabs`, `DataTable`, `EmptyState`, `ErrorState`, `SkeletonBlock`/`SkeletonCardList`, `ToastProvider`, `CodeBlock` (with copy button), and `InstanceViewer`.
  - Redesigned `HomePage` (live telemetry stats, quick-start cards, SVG family counterexample breakdown chart), `ExperimentsPage` (search + filter + skeleton/mobile cards), `ProblemsPage`/`ProblemDetailPage`, `NewExperimentPage` (4-step wizard with inline range/limit validation + JSON preview), `DocsPage`, and `ExperimentDetailPage`.
  - Built [`ReplayPlayer.tsx`](../frontend/src/components/ReplayPlayer.tsx): interactive play/pause/scrubber timeline highlighting the divergence step, side-by-side greedy vs optimal solution cards, and SVG objective gap chart.
  - Added [`workbenchUi.test.tsx`](../frontend/src/test/workbenchUi.test.tsx) (`4` Vitest tests covering shell, `prefers-color-scheme`/toggle, `HomePage` error/retry, `ReplayPlayer` controls, and `CodeBlock` copy toast).

- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
```text
=== [Linux Engine] Running CTest ===
100% tests passed, 0 tests failed out of 53
Total Test time (real) =   2.62 sec

=== [Linux Backend] Running Maven tests against Linux engine binary ===
Tests run: 42, Failures: 0, Errors: 0, Skipped: 0
BUILD SUCCESS (Total time: 26.909 s)

=== [Linux Frontend] Running npm ci, typecheck, lint, test, build ===
oxlint: Found 0 warnings and 0 errors (26 files, 226ms)
vitest: Test Files 3 passed (3), Tests 15 passed (15) (1.83s)
vite build: 42 modules transformed, built in 414ms
```

---

## Tier 3 — Theory Certifiers (Coin-System Kozen-Zaks & Matroid Edmonds-Rado)

- **Summary of Changes:**
  - **Protocol Upgrade:** Added [`command_router.hpp`](../engine/include/greedybreaker/cli/command_router.hpp) & [`command_router.cpp`](../engine/src/cli/command_router.cpp) supporting `schema_version: "2.0"` and optional `"command"` field (defaults to `"search"`, plus `certify_coin` and `certify_matroid`; unknown commands and invalid schema versions return structured JSON error codes `"UNKNOWN_COMMAND"` / `"UNSUPPORTED_SCHEMA_VERSION"`). Refactored [`EngineProcessSupervisor.java`](../backend/src/main/java/com/greedybreaker/service/EngineProcessSupervisor.java) with shared `runSubprocess(...)` + `executeCommand(...)`.
  - **Coin-System Certifier (`certify_coin`, `POST /api/v1/certify/coin-system`):** Validates unique positive coins containing `1` (`K <= 25`, `max <= 10,000`) and evaluates all targets `1 .. c_{n-1} + c_n - 1` using greedy vs independent unbounded DP (Kozen-Zaks bound). Cross-checked across **20,000** seeded randomized coin systems up to $2 \times (c_{n-1}+c_n)$ in `CoinCertifierTest.Randomized20000SystemsMatchExactReferenceUpToTwiceBound`. (Pearson's $O(n^3)$ test intentionally omitted per scope rule and documented in `docs/DEVIATIONS.md`.)
  - **Matroid Certifier (`certify_matroid`, `POST /api/v1/certify/matroid`):** Bitmask verifier over ground set $n \le 12$ checking Non-Empty, Hereditary, and Exchange axioms with presets (`uniform`, `partition`, `graphic_k4`, `path3_matchings`) plus custom subset families. Certifies `MATROID` across `25` seeded random-weight brute-force trials, or constructs the exact witness weighting (`k+2` on `A`, `k+1` on `B \ A`, `0` elsewhere) and compares greedy vs brute-force values (`3` vs `4` on `path3_matchings`).
  - **Frontend Workbench:** Added [`CertifierPage.tsx`](../frontend/src/pages/CertifierPage.tsx) (`/certifier`, 2 tabs, constructive witness table, and interactive `ReplayPlayer` witness animation) plus [`certifier.test.tsx`](../frontend/src/test/certifier.test.tsx) and [`CertifierControllerTest.java`](../backend/src/test/java/com/greedybreaker/integration/CertifierControllerTest.java).

- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
```text
=== [Linux Engine] Running CTest ===
54/57 ProtocolRouterTest.CommandOmittedDefaultsToSearchExplicitAndUnknownCommandFailCleanly ... Passed 0.02 sec
55/57 CoinCertifierTest.CanonicalAndNonCanonicalSystems ........................................ Passed 0.02 sec
56/57 CoinCertifierTest.Randomized20000SystemsMatchExactReferenceUpToTwiceBound ................ Passed 2.24 sec
57/57 MatroidCertifierTest.PresetsAndConstructiveExchangeWitness ............................... Passed 0.02 sec
100% tests passed, 0 tests failed out of 57 (Total Test time = 4.62 sec)

=== [Linux Backend] Running Maven tests against Linux engine binary ===
Tests run: 2, Failures: 0, Errors: 0, Skipped: 0 -- CertifierControllerTest
Tests run: 44, Failures: 0, Errors: 0, Skipped: 0
BUILD SUCCESS (Total time: 18.313 s)

=== [Linux Frontend] Running npm ci, typecheck, lint, test, build ===
oxlint: Found 0 warnings and 0 errors (28 files, 199ms)
vitest: Test Files 4 passed (4), Tests 17 passed (17) (1.49s)
vite build: 43 modules transformed, built in 926ms
```




## Tier 4 — Cash Machine & World Currency Lab (Verified)

- **Deliverables:**
  - `data/currencies.json`: 7 curated coin/note systems (`USD`, `EUR`, `INR`, `GBP`, `JPY`, `GBP_PRE_1971`, `SYNTH_134`), each carrying explicit `source` provenance and `needs_verification: true`.
  - Engine (`engine/src/certifiers/atm_simulator.cpp`, `engine/src/certifiers/coin_certifier.cpp`, `engine/src/cli/command_router.cpp`): added `coin_audit` (Kozen-Zaks certification + DP extra-coin stats), `repair_coin` (bounded single-coin canonical repair), and `atm_audit` (bounded binary-split DP vs greedy cassette dispenser + seeded MT19937 Monte Carlo depletion trials). Raised coin ceiling `kMaxCoinDenomination` to `50,000` to cover USD/EUR/JPY minor units. Added 6 unit tests in `engine/tests/unit/test_atm_currency.cpp`.
  - Backend (`CurrencyCatalogService`, `AtmAndCurrencyController`, `AtmAuditRequest`, `CurrencyRepairRequest`): added `GET /api/v1/currencies/audit`, `POST /api/v1/currencies/repair`, `POST /api/v1/atm/audit`; updated `Dockerfile` to package `data/` into `/app/reference-data`; added `AtmAndCurrencyControllerTest`.
  - Frontend (`CashMachineLabPage.tsx`, route `/cash-machine`, `HomePage` card): Currency Audit table displaying `source` & `needs_verification`, repair finder (`{1,3,4} -> +2`), ATM cassette editor + `{500x1, 200x3, 100x0} @ 600` worked `ReplayPlayer` witness, and pure-SVG Monte Carlo failure-rate chart. Added `cashMachineLab.test.tsx`.
- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
  - Engine CTest: `63/63 passed` (including `AtmCurrencyTest.*` and `CoinCertifierTest.*`)
  - Backend `mvn test`: `Tests run: 47, Failures: 0, Errors: 0, Skipped: 0` (`BUILD SUCCESS`)
  - Frontend `oxlint`: `Found 0 warnings and 0 errors.` (30 files)
  - Frontend `vitest --run`: `Test Files  5 passed (5)`, `Tests  19 passed (19)`
  - Frontend `tsc -b && vite build`: `built in 516ms` (`44 modules transformed`)

## Tier 5 — Worst-Case Ratio Hunter, Knapsack 1/2-Approx & Empirical Complexity Lab (Verified)

- **Deliverables:**
  - `knapsack_01`: added `density_or_best_item` (1/2-approximation heuristic taking `max(ratio greedy, best single feasible item)`) across `knapsack_01.cpp`, `search_engine.cpp`, and `ProblemRegistryService.java`.
  - Engine (`engine/include/greedybreaker/labs/labs.hpp`, `engine/src/labs/labs.cpp`, `command_router.cpp`): added `ratio_hunt` (seeded hill-climbing with random restarts across `knapsack_01`, `coin_change`, `activity_selection`, `huffman_coding` outputting trajectory & disclaimers) and `complexity_lab` (warmup + adaptive batch median/IQR timing across doubling `N` ladders with log-log OLS slope, `R^2`, and scaling caveats). Added 4 unit tests in `engine/tests/unit/test_labs.cpp`.
  - Backend (`RatioHuntRequest`, `ComplexityLabRequest`, `LabController`): added `POST /api/v1/labs/ratio-hunt` and `POST /api/v1/labs/complexity` with `LabControllerTest`.
  - Frontend (`LabsPage.tsx`, route `/labs`, `HomePage` card): Ratio Hunter tab (including 1-click Plain Density vs 1/2-Approx comparison + trajectory SVG chart + disclaimers) and Complexity Lab tab (pure-SVG log-log scaling chart + median/IQR/doubling-exponent table). Added `labs.test.tsx`.
- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
  - Engine CTest: `67/67 passed` (including `LabsTest.*`)
  - Backend `mvn test`: `Tests run: 49, Failures: 0, Errors: 0, Skipped: 0` (`BUILD SUCCESS`)
  - Frontend `oxlint`: `Found 0 warnings and 0 errors.` (32 files)
  - Frontend `vitest --run`: `Test Files  6 passed (6)`, `Tests  21 passed (21)`
  - Frontend `tsc -b && vite build`: `built in 632ms` (`45 modules transformed`)

## Tier 6 — Set Cover & Bin Packing Families (Verified)

- **Deliverables:**
  - `set_cover` (`engine/include/greedybreaker/problems/set_cover.hpp`, `engine/src/problems/set_cover.cpp`): `max_newly_covered` greedy, independent universe-bitmask shortest-path BFS exact oracle (`O(M * 2^U)` for `U <= 20`, marking `APPROXIMATION` when `U > 20`), exhaustive `2^M` oracle, search generator (`EXHAUSTIVE`, `GUIDED` with Chvatal 3-subset trap, `RANDOMIZED`), delta-debugging subset minimizer, and forensic divergence attribution. Added 6 tests including `3,500` random brute-force cross-checks in `engine/tests/unit/test_set_cover.cpp`.
  - `bin_packing` (`engine/include/greedybreaker/problems/bin_packing.hpp`, `engine/src/problems/bin_packing.cpp`): 4 heuristics (`next_fit`, `first_fit`, `first_fit_decreasing`, `best_fit_decreasing`), independent subset DP oracle (`O(N * 2^N)` for `N <= 16`, marking `APPROXIMATION` above 16), backtracking partition oracle, generator (`EXHAUSTIVE`, `GUIDED` with `{5,4,4,3,2,2}` @ `C=10` trap, `RANDOMIZED`), item delta-minimizer, and forensic divergence. Added 6 tests including `3,500` random brute-force cross-checks in `engine/tests/unit/test_bin_packing.cpp`.
  - Backend (`ProblemType.java`, `ProblemRegistryService.java`, `ExperimentValidator.java`, `Tier6FamiliesE2ETest.java`): registered `set_cover` and `bin_packing` (total 7 problem families), bounds checks, and E2E counterexample + forensics verification.
  - Frontend (`types.ts`, `ExperimentsPage.tsx`, `NewExperimentPage.tsx`, `tier6Families.test.tsx`): full wizard defaults, bounds hints, oracle approximation-limit warnings, filter support, and Vitest verification.
- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
  - Engine CTest: `79/79 passed` (`SetCoverTest.*` + `BinPackingTest.*` passing 3,500 random cross-checks each)
  - Backend `mvn test`: `Tests run: 52, Failures: 0, Errors: 0, Skipped: 0` (`BUILD SUCCESS`)
  - Frontend `oxlint`: `Found 0 warnings and 0 errors.` (33 files)
  - Frontend `vitest --run`: `Test Files  7 passed (7)`, `Tests  22 passed (22)`
  - Frontend `tsc -b && vite build`: `built in 626ms` (`45 modules transformed`)

## Tier 7 — CI Workflow, Minimal Witness Exporters & Failure Atlas (Verified)

- **Deliverables:**
  - `.github/workflows/ci.yml`: GitHub Actions 3-job workflow (`engine` CMake+Ninja+CTest, `backend` JDK 21 `./mvnw -B test` with `GREEDYBREAKER_CHAT_ENABLED=false`, `frontend` Node 22 lint/test/build). **Note:** Authored locally to match verified Docker scripts; not yet triggered on GitHub Actions servers.
  - Witness Exporters (`frontend/src/utils/counterexampleExport.ts`, `ExperimentDetailPage.tsx`): added copyable and downloadable `JSON Witness`, `LaTeX Figure`, and `GoogleTest Regression` (`ForensicAnalyzer::analyze_instance`) tabs inside `CounterexampleTab` + `?tab=` URL query support on `ExperimentDetailPage`.
  - Failure Atlas (`frontend/src/pages/FailureAtlasPage.tsx`, `/atlas`, `Navigation.tsx`, `HomePage.tsx`, `NewExperimentPage.tsx`): curated atlas spanning all 7 problem families (`FAILURE`, `APPROX`, `OPTIMAL`), live counterexample database list, URL permalink filters (`?family=&category=`), and 1-click guided launcher (`/experiments/new?problem=&strategy=`). Added 3 Vitest tests in `frontend/src/test/tier7AtlasExport.test.tsx`.
- **Skipped Stretch Items (explicitly logged):** Custom Whitelist Expression DSL and additional Weighted Interval Scheduling / TSP problem families (left out per priority cutoff; logged in `docs/DEVIATIONS.md`).
- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
  - Engine CTest: `79/79 passed`
  - Backend `mvn test`: `Tests run: 52, Failures: 0, Errors: 0, Skipped: 0` (`BUILD SUCCESS`)
  - Frontend `oxlint`: `Found 0 warnings and 0 errors.` (36 files)
  - Frontend `vitest --run`: `Test Files  8 passed (8)`, `Tests  25 passed (25)`
  - Frontend `tsc -b && vite build`: `built in 1.19s` (`47 modules transformed`)
