# GreedyBreaker — Comprehensive Code & Architecture Report

> **Audit Basis:** Prepared from direct code inspection, verified data/theory audits, and Linux Docker test execution on branch `extraordinary-v3` across the C++20 engine, Spring Boot 3.3 / Java 21 backend, React 19 / TypeScript workbench, infrastructure definitions, and documentation.

---

## 1. Repository Map & Measured Line Counts

| Module | Roots Scanned | Files | Total Lines |
| :--- | :--- | :---: | :---: |
| **Engine Core & CLI (`engine`)** | `engine/include/`, `engine/src/`, `engine/CMakeLists.txt` | 47 | 8,184 |
| **Engine GoogleTest Suite (`engine_tests`)** | `engine/tests/` | 16 | 2,023 |
| **Backend Source (`backend`)** | `backend/src/main/`, `backend/pom.xml` | 75 | 5,005 |
| **Backend Tests (`backend_tests`)** | `backend/src/test/` | 22 | 2,167 |
| **Frontend Workbench (`frontend`)** | `frontend/src/` | 36 | 9,855 |
| **Docs (`docs`)** | `docs/`, `README.md`, `CODE_REPORT.md` (excluding PNGs in `docs/screenshots/`) | 27 | 5,131 |

### Complete Directory Layout (Excluding `build-*`, `target*`, `node_modules`, `dist`, `.git`)
- **Root / CI / Infra:**
  - `start.sh` & `stop.sh`: Single-command Docker stack startup (`--no-build`, `--open`, `--help`, healthcheck polling `/api/v1/health`) and shutdown (`--purge`, `--yes` for optional volume removal).
  - `Dockerfile`: Multi-stage production container (Stage 1: static `gcc:14` C++20 engine `-DBUILD_TESTING=OFF`; Stage 2: `node:22-bookworm-slim` frontend -> `static/`; Stage 3: `maven:3.9` jar; Stage 4: `eclipse-temurin:21-jre` running as `uid=1001 greedybreaker`, packaging `data/` into `/app/reference-data`).
  - `docker-compose.yml`: Single-command orchestration on port `8080`, `GREEDYBREAKER_ENGINE_PATH=/app/bin/greedybreaker_cli`, H2 persistent named volume `greedybreaker_db:/app/data`.
  - `.github/workflows/ci.yml`: 3-job GitHub Actions CI definition (`engine`, `backend`, `frontend`, chat disabled) — updated to invoke runner-installed `mvn -B test` after `mvnw` wrapper download failure on run `46572822926`; awaits fresh remote run on push.
  - `scripts/Dockerfile.engine-dev`, `scripts/test-linux.sh`, `scripts/test-linux.ps1`: Isolated Linux verification runners avoiding Windows Smart App Control blocks on unsigned `.exe`/`.node`.
  - `data/currencies.json`: 7 curated coin/note presets (`USD`, `EUR`, `INR`, `GBP`, `JPY`, `GBP_PRE_1971`, `SYNTH_134`), all verified `2026-11-30` (`"needs_verification": false`) with primary `source_name`, `reference_url`, `verification_date`, and `exclusions`.
  - `docs/`: `THEORY.md`, `PAPER_FACTS.md`, `DEVIATIONS.md`, `VIVA_GUIDE.md`, `PROGRESS.md`, `V2_CORE_VALIDATION_REPORT.md`, `screenshots/` (5 live-captured PNGs), plus `archive/prototype-phase1-3/`.
- **Engine (`engine/`):**
  - `core/`: `types.hpp/.cpp`, `error.hpp`, `solution.hpp`, `trace.hpp`, `verification_result.hpp/.cpp`, `sha256.hpp/.cpp`, `problem_interface.hpp`, `serialization/json_adapters.hpp`.
  - `problems/`: `coin_change`, `knapsack_01`, `fractional_knapsack`, `activity_selection`, `huffman_coding`, `set_cover`, `bin_packing` (`.hpp` + `.cpp` each).
  - `search/`: `search_config.hpp/.cpp`, `search_space.hpp/.cpp`, `search_result.hpp`, `search_engine.hpp/.cpp`.
  - `minimization/`, `forensics/`: `minimizer.hpp/.cpp`, `forensics.hpp/.cpp`.
  - `certifiers/`, `labs/`: `certifiers.hpp`, `coin_certifier.cpp`, `matroid_certifier.cpp`, `atm_simulator.cpp`, `labs.hpp`, `labs.cpp`.
  - `cli/`: `command_router.hpp/.cpp`, `main.cpp`.
  - `tests/unit/`: `test_verification_result`, `test_serialization`, `test_coin_change`, `test_knapsack_01`, `test_fractional_knapsack`, `test_activity_selection`, `test_huffman_coding`, `test_set_cover`, `test_bin_packing`, `test_search_engine`, `test_minimization`, `test_forensics`, `test_certifiers`, `test_atm_currency`, `test_labs` (84 total GoogleTests).
- **Backend (`backend/src/main/java/com/greedybreaker/`):**
  - `config/`: `EngineProperties`, `ChatProperties`, `JacksonConfig`, `SpaWebConfig`.
  - `controller/`: `ExperimentController`, `ProblemController`, `CertifierController`, `AtmAndCurrencyController`, `LabController`, `HealthController`.
  - `chat/`: `ChatController`, `ChatService`, `ChatContextBuilder`, `ChatRateLimiter`, `ExplanationProvider`, `GeminiProvider`, `TemplateProvider`, `GroundedExperimentContext`.
  - `model/` & `model/enums/`: `Experiment`, `ExperimentConfiguration`, `ExperimentExecution`, `Counterexample`, `ForensicReportEntity`, `ReproducibilityTokenEntity`; `ExperimentStatus`, `ProblemType`, `SearchCoverage`, `SearchMode`, `SearchStrategy`, `VerificationStatus`.
  - `service/`, `validation/`, `exception/`: `ExperimentService`, `EngineProcessSupervisor`, `ReproducibilityService`, `ProblemRegistryService`, `CurrencyCatalogService`, `ExperimentValidator`, `GlobalExceptionHandler`.
- **Frontend (`frontend/src/`):**
  - `pages/`: `HomePage`, `ExperimentsPage`, `NewExperimentPage`, `ExperimentDetailPage`, `CertifierPage`, `CashMachineLabPage`, `LabsPage`, `FailureAtlasPage`, `ProblemsPage`, `DocsPage`.
  - `components/` & `contexts/` & `utils/`: `Navigation` (`AppShell`), `ReplayPlayer`, `ExplanationPanel`, `StatusBadge`, `Shared`, `ThemeProvider`, `ToastProvider`, `ThemeContext`, `ToastContext`, `counterexampleExport`, `format`, `api`, `types`.

---

## 2. Engine (C++20)

### Problem Families, Greedy Heuristics & Independent Exact Oracles
Every exact oracle lives in `engine/src/problems/*.cpp` and never invokes or shares decision logic with the greedy strategy under test:
1. **`coin_change` (`coin_change.cpp`):**
   - Greedy: `largest_denomination_first` ($O(K + \text{coins})$).
   - Oracles: `dp_exact` (unbounded min-coin DP, $O(KT)$) and `bfs_exact` (shortest-path BFS cross-check).
2. **`knapsack_01` (`knapsack_01.cpp`):**
   - Greedy: `value_density_descending`, `max_value_first`, `min_weight_first`, and 1/2-approx `density_or_best_item` (`max(density pass, best single feasible item)`).
   - Oracles: `dp_exact` (exact integer/scaled DP over `kExactScaleCandidates` up to `kMaxExactDpCapacity = 250,000` / `kMaxExactDpCells = 5,000,000`, falling back to $O(2^N)$ `exhaustive_exact` for `N <= 16`; beyond exact bounds marks `OracleConfidence::APPROXIMATION`).
3. **`fractional_knapsack` (`fractional_knapsack.cpp`):**
   - Greedy: `value_density_descending` (mathematically optimal), `max_value_first`, `min_weight_first`.
   - Oracle: `continuous_lp_exact` ($O(N)$ weighted-median Lagrangian multiplier search + LP duality bound check, zero sorting).
4. **`activity_selection` (`activity_selection.cpp`):**
   - Greedy: `earliest_finish_time` (optimal), `shortest_interval`, `earliest_start_time`.
   - Oracles: `dp_exact` ($O(N \log N)$ binary-search predecessor interval DP) and `exhaustive_exact` ($O(2^N)$, `N <= 20`).
5. **`huffman_coding` (`huffman_coding.cpp`):**
   - Greedy: `standard_huffman` (optimal two-minimum merge), `shannon_fano` (top-down cumulative split).
   - Oracle: `subset_dp_exact` ($O(3^N)$ bitmask subset prefix-tree DP capped at `N <= 14`; above 14 marks `APPROXIMATION`).
6. **`set_cover` (`set_cover.cpp`):**
   - Greedy: `max_newly_covered` (stepwise maximum uncovered gain).
   - Oracles: `subset_dp_exact` (universe-bitmask shortest-path BFS, $O(M \cdot 2^U)$ for `U <= 20`; `> 20` marks `APPROXIMATION`) and `exhaustive_exact` ($2^M$, cross-checked over 3,500 random cases).
7. **`bin_packing` (`bin_packing.cpp`):**
   - Greedy: `next_fit`, `first_fit`, `first_fit_decreasing`, `best_fit_decreasing`.
   - Oracles: `held_karp_exact` (lexicographic `(bins, last_load)` subset DP $O(N \cdot 2^N)$ for `N <= 16`; `> 16` marks `APPROXIMATION`) and `exhaustive_exact` ($N \le 10$, cross-checked over 3,500 random cases).

### Search Strategies, Minimizer & Forensics
- **Generators (`search_engine.cpp`):** `EXHAUSTIVE` streams unique bounded candidates deterministically without materializing full search spaces; `RANDOMIZED` uses seeded `std::mt19937_64`; `GUIDED` probes domain traps (`{1,3,4}`, density traps, bridge intervals, Shannon-Fano imbalance, Chvatal 3-set cover, `{5,4,4,3,2,2}` @ `C=10` bin packing) plus clustered sampling; `HYBRID` partitions up to 1/3 exhaustive, then guided, then randomized.
- **Coverage Truthfulness:** `coverage = EXHAUSTIVE` (`coverage_ratio = 1.0`) ONLY when `exhausted_space && !time_limit_hit && !candidate_limit_hit && !early_stopped_any`. Stopping early in `EXHAUSTIVE` yields `PARTIAL`; `RANDOMIZED`/`GUIDED`/`HYBRID` yield `SAMPLED` (`RANDOMIZED_SAMPLE` supported as legacy alias).
- **Delta-Debugging (`minimizer.cpp`):** Iteratively deletes redundant elements from candidate instances across all 7 families (plus `target`/denomination shrinking in `coin_change` and `capacity` shrinking in `knapsack_01`/integer `fractional_knapsack`) while strictly verifying `core::verify(objective, greedy, oracle).is_counterexample`, yielding a verified **1-minimal** witness under those reductions.
- **Forensics (`forensics.cpp`):** Analyzes the **minimized** instance, capturing `DecisionStep` traces and locating `divergence_step_index` where the greedy sequence departs from the optimal selection/packing.

### Certifiers, Cash Machine & Empirical Labs
- **Coin Canonicality (`coin_certifier.cpp`):** Verifies greedy vs unbounded DP strictly across $[1, c_{n-1} + c_n - 1]$ (`kMaxCoinDenomination = 50,000`; $O(K \cdot (c_{n-1}+c_n))$ Kozen-Zaks theorem).
- **Matroid Axiom Verifier (`matroid_certifier.cpp`):** Validates Non-Empty, Hereditary, and Exchange axioms over bitmask $2^E$ ($n \le 12$, presets `uniform`, `partition`, `graphic_k4`, `path3_matchings`), generating constructive weights `k+2` on $A$ and `k+1` on $B \setminus A$ when Exchange fails.
- **Bounded ATM & Repair (`atm_simulator.cpp`):** `repair_coin_system` searches single coin additions $d \in [2, \min(c_{n-1}+c_n, 250)]$; `audit_bounded_atm` runs binary-split bounded 0/1 DP (`<= 12` cassettes, counts `<= 200`, amounts `<= 50,000`, grid `<= 250`) and seeded Monte Carlo depletion (`<= 200` trials).
- **Ratio Hunter & Complexity Lab (`labs.cpp`):** Seeded random-restart hill-climbing (`ratio_hunt`, `n <= 14`, `restarts <= 16`, `steps <= 200`) and reproducible log-log scaling ladders (`complexity_lab`, Huffman `N <= 12`) with configurable `warmup_iterations` (`[0, 20]`, default `3`), `repeats` (`[3, 30]`, default `7`), `timeout_ms` (`[1, 25000]`), ascending `sizes` (`2..10` pts), SplitMix64 per-size seeding, R-7 `Q1`/median/`Q3`/IQR statistics, `reliable_regression` checks (`points >= 4 && R^2 >= 0.80`), SHA-256 `config_digest`, and runtime CPU/OS/compiler/anti-optimization metadata.

### Engine CLI Protocol (`schema_version: "2.0"`)
`command_router.cpp` dispatches `"command"` over stdin/stdout JSON:
- `"search"` (default when `"command"` is omitted for backward compatibility)
- `"certify_coin"`, `"coin_audit"`, `"repair_coin"`, `"atm_audit"`, `"certify_matroid"`, `"ratio_hunt"`, `"complexity_lab"`.
Unknown commands / schema versions return non-zero exit + structured error JSON (`UNKNOWN_COMMAND`, `UNSUPPORTED_SCHEMA_VERSION`, `INVALID_CONFIGURATION`).

---

## 3. Backend (Spring Boot 3.3 / Java 21)

### REST Endpoints (`/api/v1`)
- `ExperimentController` (`/api/v1/experiments`):
  - `POST /api/v1/experiments` (create, `201`), `POST /{id}/validate` (`200` or `422`), `POST /{id}/run` (`200`), `GET /{id}`, `GET /{id}/status`, `GET /{id}/result`, `GET /{id}/counterexamples`, `GET /{id}/forensics`, `GET /{id}/explanation` (always-on deterministic explainer), `POST /{id}/reproduce` (`201`), `GET /api/v1/experiments` (paginated filter).
- `ProblemController`: `GET /api/v1/problems` (returns all 7 families), `GET /api/v1/problems/{problemId}`.
- `CertifierController`: `POST /api/v1/certify/coin-system` (`@Max(50000)`), `POST /api/v1/certify/matroid`.
- `AtmAndCurrencyController`: `GET /api/v1/currencies/audit`, `POST /api/v1/currencies/repair`, `POST /api/v1/atm/audit`.
- `LabController`: `POST /api/v1/labs/ratio-hunt`, `POST /api/v1/labs/complexity`.
- `HealthController`: `GET /api/v1/health` and `/health` (`status`, `engine`, `database`, HTTP `200`/`503`).
- `ChatController`: `GET /api/v1/chat/status` (`{enabled, providerConfigured}`), `POST /api/v1/chat` (`503` when `greedybreaker.chat.enabled=false`).

### JPA Schema (`spring.jpa.hibernate.ddl-auto=update`)
Six tables in H2 (PostgreSQL compatibility mode `MODE=PostgreSQL;DATABASE_TO_LOWER=TRUE`):
1. `experiments` (`id`, `name`, `description`, `problem_type`, `status`, `parent_experiment_id`, `created_at`, `updated_at`)
2. `experiment_configurations` (`experiment_id` PK/FK, `strategy_id`, `oracle_id`, `mode`, `strategy`, `random_seed`, `max_candidates`, `max_time_ms`, `search_space_json`)
3. `experiment_executions` (`id`, `experiment_id` FK, `status`, `has_counterexample`, `instances_evaluated`, `counterexamples_found`, `failure_rate`, `worst_gap`, `average_gap`, `elapsed_time_ms`, `coverage`, `coverage_ratio`, `states_evaluated`, `execution_time_ns`, `status_code`, `status_message`, `raw_result_json`, `integrity_hash`, `result_digest`, `started_at`, `completed_at`)
4. `counterexamples` (`id`, `execution_id` FK, `original_instance_json`, `minimal_instance_json`, greedy/optimal values, gaps, reductions, `verification_status`)
5. `forensic_reports` (`id`, `execution_id` FK, `divergence_step_index`, `critical_greedy_action`, `optimal_alternative_action`, `causal_consequence`, `evidence_confidence`, `trace_steps_json`)
6. `reproducibility_tokens` (`id`, `execution_id` FK, `token_json`)

### Process Supervision, Integrity & Security
- `EngineProcessSupervisor`: Cross-platform binary discovery via `GREEDYBREAKER_ENGINE_PATH` / `EngineProperties`, stdin closure, async stdout/stderr draining, hard wall-clock timeouts (`Process#destroyForcibly()`).
- `ReproducibilityService`: FIPS 180-4 SHA-256 (`MessageDigest`) over canonical UTF-8 sorted JSON matching C++ `sha256.cpp`. `ExperimentService` verifies both `integrity_hash` and `result_digest` on `runExperiment` and `reproduceExperiment`, rejecting tampering via `EngineExecutionException`. Note: unkeyed deterministic checksum, not a secret-keyed HMAC.
- API safety: `server.error.include-message=never` prevents leaking stack traces; `GlobalExceptionHandler` preserves HTTP `ResponseStatusException` statuses.
- AI Chat isolation: Disabled by default (`greedybreaker.chat.enabled=false`), `GEMINI_API_KEY` env-only, `ChatRateLimiter` (10 req/min/IP), `ChatContextBuilder` excludes free-text user titles/descriptions from `<<<STORED_ENGINE_DATA>>>`.

---

## 4. Frontend (React 19 + TypeScript 6 + Vite 8)

- **Design System & Shell (`index.css`, `Navigation.tsx`, `Shared.tsx`):** Zero external icon/binary packages; pure-CSS tokens with Light/Dark `ThemeProvider` and `ToastProvider`. Includes interactive **`ReplayPlayer.tsx`** with SVG objective comparison bars and step-by-step scrubbing.
- **10 Routed Views (`App.tsx`):** Home Dashboard (`/`), Experiments List (`/experiments`), 4-step Guided Wizard (`/experiments/new` with `?problem=&strategy=`), Result Workbench (`/experiments/:id` with `?tab=` and JSON/LaTeX/GoogleTest exporters), Theory Certifier (`/certifier`), Cash Machine Lab (`/cash-machine` + Monte Carlo SVG chart), Ratio & Complexity Lab (`/labs` + trajectory & log-log SVG charts), Failure Atlas (`/atlas`), Problem Catalog (`/problems`, `/problems/:problemId`), and Documentation (`/docs`).

---

## 5. Known Limits, Deviations & Verification Summary

- **Latest Verified Linux Suite (`scripts\test-linux.ps1`):** `84/84` engine CTest pass (`5.83 s`), `57/57` backend Maven tests pass (`0` failures, `0` errors, `0` skipped, `20.285 s`), `oxlint` `0` warnings / `0` errors (`36` files, `204 ms`), `28/28` frontend Vitest pass (`8` files, `1.82 s`), `tsc -b && vite build` clean (`514 ms`).
- **Honest Operational Ceilings (`docs/DEVIATIONS.md`):**
  - Coin Certifier bounded at `<= 50,000` (Kozen-Zaks check; Pearson $O(n^3)$ omitted).
  - Exact oracle size caps (`U <= 20` Set Cover, `N <= 16` Bin Packing, `N <= 14` Huffman, `n <= 12` Matroid); larger inputs report `APPROXIMATION` / `INCONCLUSIVE_NON_EXACT_ORACLE` or validation `400/422`.
  - `data/currencies.json` all 7 records verified on `2026-11-30` (`"needs_verification": false`) with primary central-bank/mint/archival sources and explicit exclusions.
  - Updated `.github/workflows/ci.yml` (switching backend from `./mvnw` to runner-installed `mvn -B test` after wrapper download failure on run `46572822926`) awaits a fresh remote CI run after push; custom Whitelist DSL & Weighted Interval/TSP stretch items were not implemented.
