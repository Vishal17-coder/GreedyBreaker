# Greedy Breaker: Automated Counterexample Discovery for Greedy Algorithms

> **Greedy Breaker doesn't just find where greedy algorithms fail — it certifies when they cannot fail within bounded spaces, measures how badly they fail, and minimizes witnesses for deterministic forensic explanation.**

---

## 1. Project Overview

Greedy algorithms make locally optimal choices at each decision step in hopes of finding a global optimum. While greedy methods achieve optimal solutions on problem structures admitting matroid or optimal substructure properties, heuristic adaptations to non-matroid problems frequently produce suboptimal solutions or unfeasible outcomes.

**Greedy Breaker** is an algorithmic research workbench that systematically explores parameter spaces, verifies heuristic decisions against **independent exact mathematical oracles**, minimizes discovered counterexamples via delta-reduction, and performs forensic divergence analysis on the **minimized witness** to locate the exact step where greedy strategies fail.

---

## 2. Core Research Question

> **When does a greedy strategy fail, why does it fail, and how can we prove and reproduce that failure?**

Greedy Breaker produces verifiable counterexample witnesses, disclosed coverage metrics (`EXHAUSTIVE`, `PARTIAL`, `SAMPLED`), and deterministic execution records rather than heuristic guesses.

---

## 3. Key Capabilities

- **Automated Counterexample Discovery:** Streaming `EXHAUSTIVE` enumeration, uniform `RANDOMIZED` sampling, `GUIDED` domain trap injection, and staged `HYBRID` search across configurable combinatorial bounds.
- **Independent Exact Oracles:** Dual-execution against exact algorithms that never share implementation or delegate to the greedy strategy under test (`$O(KT)$` DP & BFS for Coin Change, scaled/2D DP for 0/1 Knapsack, `$O(N \log N)$` Interval DP for Activity Selection, linear-time weighted-median Lagrangian + LP duality certificate for Fractional Knapsack, and `$O(3^N)$` bitmask subset DP for Huffman Coding).
- **Delta-Debugging Minimization:** Iterative 1-minimal element deletion across Coin Change, 0/1 Knapsack, Activity Selection, Fractional Knapsack, and Huffman Coding while strictly re-verifying the optimality failure at every step.
- **Algorithmic Forensics on the Minimal Witness:** Captures every greedy decision step and identifies the exact critical divergence index on the minimized counterexample instance.
- **Deterministic Reproducibility & SHA-256 Audit Hashes:** Every experiment computes FIPS 180-4 SHA-256 `integrity_hash` (canonical config + bounds + seed) and `result_digest` (metrics + minimal witness) in both C++ and Java (`MessageDigest`), verifying replay equivalence across parent-child runs.

---

## 4. Supported Problem Families

| Problem Family | Greedy Strategies | Independent Exact Oracle | Counterexample Discovery |
| :--- | :--- | :--- | :--- |
| **Coin Change** | `largest_denomination_first` | `dp_exact` (`$O(KT)$` DP) / `bfs_exact` (BFS) | Canonical non-matroid currency systems (e.g., `[1, 3, 4]`, target `6`) |
| **0/1 Knapsack** | `value_density_descending`, `density_or_best_item` (1/2-Approx), `max_value_first`, `min_weight_first` | `dp_exact` (`$O(NW)$` / scaled exact DP) / `exhaustive_exact` (`$N \le 20$`) | Capacity stranding under discrete 0/1 constraints; 1/2-approx single-item rescue |
| **Fractional Knapsack** | `value_density_descending` (Optimal), `max_value_first`, `min_weight_first` | `continuous_lp_exact` (Weighted-Median Lagrangian + LP Duality `$O(N)$`) | Breaks `min_weight_first` & `max_value_first`; certifies `value_density_descending` via dual certificate |
| **Activity Selection** | `earliest_finish_time` (Optimal), `shortest_interval`, `earliest_start_time` | `dp_exact` (`$O(N \log N)$` binary-search DP) / `exhaustive_exact` | Breaks `shortest_interval` & `earliest_start_time`; verifies `earliest_finish_time` |
| **Huffman Coding** | `standard_huffman` (Optimal), `shannon_fano` | `subset_dp_exact` (`$O(3^N)$` bitmask subset DP, `$N \le 14$`) | Breaks top-down `shannon_fano`; verifies bottom-up `standard_huffman` |
| **Set Cover** | `max_newly_covered` | `subset_dp_exact` (`$O(M \cdot 2^U)$` BFS, `$U \le 20$`) / `exhaustive_exact` | Overlapping greedy cover traps (e.g. Chvatal `3`-set `6`-element witness: `3` vs `2`) |
| **Bin Packing** | `first_fit_decreasing`, `best_fit_decreasing`, `first_fit`, `next_fit` | `held_karp_exact` (`$O(N \cdot 2^N)$` subset DP, `$N \le 16$`) / `exhaustive_exact` | Slack exhaustion under greedy decreasing rules (e.g. `[5,4,4,3,2,2]` at `C=10`: `3` vs `2` bins) |

---

## 5. Architecture

Greedy Breaker enforces a strict three-tier decoupled architecture:

```
┌─────────────────────────────────────────────────────────────┐
│  React 19 + TypeScript + Vite UI (Research Workbench)       │
│  - 4-Step Guided Experiment Wizard & Problem Catalog Detail │
│  - Result Workbench: Minimal Witness Hero, Forensics, Audit │
│  - Explicit Partial/Timeout/Failure Handling & Replay UI    │
└──────────────────────────────┬──────────────────────────────┘
                               │ JSON REST API (/api/v1)
┌──────────────────────────────▼──────────────────────────────┐
│  Spring Boot 3.3.4 Production Backend                       │
│  - Experiment State Machine (CREATED → RUNNING → Terminal)  │
│  - C++ Engine Process Supervisor (Pipe draining & timeouts) │
│  - Bounds Validation, Coverage & SHA-256 Digest Verification│
│  - JPA / H2 Storage (PostgreSQL compatible schema)          │
└──────────────────────────────┬──────────────────────────────┘
                               │ CLI Stdin/Stdout JSON Protocol
┌──────────────────────────────▼──────────────────────────────┐
│  Authoritative C++20 Discovery & Forensics Engine           │
│  - Streaming Exhaustive, Randomized, Guided & Hybrid Search │
│  - Independent Exact Oracles + Honest Approximation Fallback │
│  - Delta-Debugging Minimizer + Minimal-Witness Forensics    │
│  - FIPS 180-4 SHA-256 Integrity & Result Hashing            │
└─────────────────────────────────────────────────────────────┘
```

---

## 6. Technology Stack

- **Algorithmic Engine:** C++20, CMake 3.20+, Ninja / GCC 14 / Clang, GoogleTest, `nlohmann/json`.
- **Backend API:** Java 21 (LTS), Spring Boot 3.3.4, Apache Maven Wrapper (`mvnw` / `mvnw.cmd`), Spring Data JPA, H2 Database.
- **Frontend Workbench:** React 19, TypeScript 6, Vite 8, Vitest + React Testing Library, `oxlint`, React Router 7.

---

## 7. Search Modes & Honest Coverage Reporting

1. **Search Strategies (`EXHAUSTIVE`, `RANDOMIZED`, `GUIDED`, `HYBRID`):**
   - `EXHAUSTIVE` streams every distinct candidate across the configured bounds until either the space is exhausted or a budget/timeout/early-stop limit terminates search.
   - `RANDOMIZED` draws seeded uniform samples using `std::mt19937_64`.
   - `GUIDED` evaluates domain-specific structural traps and boundary-clustered regions.
   - `HYBRID` partitions the candidate budget across `EXHAUSTIVE` (up to 1/3), `GUIDED`, and `RANDOMIZED`.
2. **Disclosed Coverage (`coverage`, `space_size`, `evaluated`, `coverage_fraction`):**
   - `EXHAUSTIVE`: reported **only** when streaming enumeration visits every candidate in the space without early stop, cap hit, or timeout (`coverage_fraction = 1.0`).
   - `PARTIAL`: reported when an `EXHAUSTIVE` run stops early due to `max_candidates` (`SEARCH_INCOMPLETE`), `ANY`-mode early exit, or `max_time_ms` (`TIMED_OUT`).
   - `SAMPLED`: reported for `RANDOMIZED`, `GUIDED`, and non-exhausted `HYBRID` runs (`RANDOMIZED_SAMPLE` is preserved as a deprecated read alias).

---

## 8. Reproducibility & Deterministic Hashing

- Every run computes two FIPS 180-4 SHA-256 digests over canonical sorted-key JSON:
  - `integrity_hash`: hashes `{bounds, engine_version, limit, mode, oracle_id, problem, schema_version, seed, strategy, strategy_id}` (excluding transient `experiment_id`).
  - `result_digest`: hashes `{average_gap, counterexample_count, instances_evaluated, minimal_instance, worst_gap}`.
- Both the C++20 engine and Spring Boot backend (`java.security.MessageDigest`) independently compute and verify `integrity_hash`.
- Clicking **Reproduce Experiment** creates a linked child experiment (`parent_experiment_id`), re-executes with the exact stored seed and parameters, and verifies metric equality plus `hash_verified` equality across `integrity_hash` and `result_digest`.

---

## 9. Build, Run & Test Instructions

### One-Command Docker Demo (Quick Start)

Run the full C++20 engine + Spring Boot backend + bundled React workbench in a single non-root container (`port 8080`, persistent H2 database volume, healthcheck enabled, AI off by default):

```bash
docker compose up --build
```

Then open **http://localhost:8080** in your browser (healthcheck: `http://localhost:8080/api/v1/health`).

### Official Development Test Suite: Docker / Linux Containers

> **Windows Smart App Control Notice:** Windows 11 machines with Smart App Control (`VerifiedAndReputablePolicyState`) enabled block execution of freshly built unsigned `.exe` binaries (`greedybreaker_cli.exe`, `greedybreaker_tests.exe`) and native `.node` addons (such as `oxlint`'s Windows binary). Running via **Docker Desktop (Linux containers)** or **WSL2 Ubuntu** avoids host application-control blocks without altering Windows security settings and keeps separate Linux build outputs (`engine/build-linux/`) cleanly isolated from Windows folders. `engine/scripts/sign_binary.ps1` is strictly optional and Windows-only; nothing in the build or test pipeline depends on it.

Run the complete verified suite (C++ Engine build + CTest, Spring Boot backend Maven tests, Frontend `tsc` + `oxlint` + `vitest` + `vite build`):

```powershell
# From Windows PowerShell (uses Docker Desktop Linux containers)
powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1
```

Or selectively target one tier:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1 -Target engine
powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1 -Target backend
powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1 -Target frontend
```

### Native Linux / macOS / WSL2 Development

#### 1. Build & Test C++ Engine
```bash
cmake -G Ninja -S engine -B engine/build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build engine/build-linux
ctest --test-dir engine/build-linux --output-on-failure
```

#### 2. Test & Run Spring Boot Backend
Set `GREEDYBREAKER_ENGINE_PATH` (or leave unset if `engine/build-linux/bin/greedybreaker_cli` exists at default relative location):
```bash
cd backend
export GREEDYBREAKER_ENGINE_PATH="$(pwd)/../engine/build-linux/bin/greedybreaker_cli"
./mvnw test
./mvnw spring-boot:run
```
*Backend listens on `http://localhost:8080` (`/api/v1`).*

#### 3. Test & Run React Frontend
```bash
cd frontend
npm ci
npx tsc --noEmit
npm run lint
npm test -- --run
npm run build
npm run dev
```
*Frontend runs on `http://localhost:5173` and proxies `/api` to `http://localhost:8080`.*

---

## 10. Feature, Status & Evidence Matrix

| Feature / Capability | Status | Evidence (Code / Tests / Reports) |
| :--- | :--- | :--- |
| **5 Greedy Families & Independent Oracles** | Verified | `engine/src/problems/*.cpp`, `ctest` 53/53 (`5,000`-instance randomized brute-force checks) |
| **Honest Coverage (`EXHAUSTIVE` / `PARTIAL` / `SAMPLED`) & Legacy Alias** | Verified | `engine/src/search/search_engine.cpp`, `ExperimentEndToEndIntegrationTest#testCappedExhaustiveReportsPartialCoverage`, `#testEarlyStopAnyModeReportsPartialCoverage`, `ExperimentServiceIntegrityTest` |
| **Delta-Debugging Minimization & Minimal-Witness Forensics** | Verified | `engine/src/minimization/minimizer.cpp`, `engine/src/forensics/forensics.cpp`, `MinimizationTest`, `ForensicsTest` |
| **FIPS 180-4 SHA-256 Digests, `/reproduce` & Tamper Rejection** | Verified | `engine/src/core/sha256.cpp`, `ReproducibilityService.java`, `ExperimentService.java`, `ReproducibilityServiceTest`, `ExperimentServiceIntegrityTest`, `ExperimentEndToEndIntegrationTest` |
| **Pre-P0.1 vs `HEAD` Throughput Parity** | Verified | `docs/PROGRESS.md` (`knapsack_01`: `90,284` vs `89,170` inst/s; `coin_change`: `186,409` vs `150,478` inst/s) |
| **Deterministic Explanations + Feature-Flagged AI (`advait2811` / H1–H10)** | Verified | `GET /api/v1/experiments/{id}/explanation`, `ChatFeatureFlagTest`, `ChatEnabledMockE2ETest`, `explanationPanel.test.tsx`, `docs/CHATBOT_INTEGRATION_REPORT.md` |
| **One-Command Docker Demo & Health Check** | Verified | `Dockerfile`, `docker-compose.yml`, `HealthController.java`, `SpaWebConfig.java`, `HealthControllerTest`, live `docker compose up --build` (`uid=1001`, `exp-4648ff8d`) |
| **Research Workbench UI (Light/Dark, Shell, Replay Player & SVG Charts)** | Verified | `frontend/src/index.css`, `ThemeProvider.tsx`, `Navigation.tsx`, `ReplayPlayer.tsx`, `Shared.tsx`, `oxlint` (`0/0`), `vitest` (`15/15`), `vite build` |
| **Theory Certifiers (Kozen-Zaks Coin Systems & Edmonds-Rado Matroids)** | Verified | `coin_certifier.cpp`, `matroid_certifier.cpp`, `CertifierController.java`, `CertifierPage.tsx`, `test_certifiers.cpp` (`20,000` random systems), `CertifierControllerTest`, `certifier.test.tsx` |
| **Cash Machine & World Currency Lab (Currencies, Repair, Bounded ATM DP & MC)** | Verified | `data/currencies.json` (`needs_verification: true`), `atm_simulator.cpp`, `CurrencyCatalogService.java`, `AtmAndCurrencyController.java`, `CashMachineLabPage.tsx`, `test_atm_currency.cpp`, `AtmAndCurrencyControllerTest`, `cashMachineLab.test.tsx` |
| **Ratio Hunter & Empirical Complexity Lab + Knapsack 1/2-Approx** | Verified | `labs.cpp`, `knapsack_01.cpp` (`density_or_best_item`), `LabController.java`, `LabsPage.tsx`, `test_labs.cpp`, `LabControllerTest`, `labs.test.tsx` |
| **Set Cover & Bin Packing Families (Full Pipeline + E2E)** | Verified | `set_cover.cpp`, `bin_packing.cpp`, `test_set_cover.cpp` (`3,500` cross-checks), `test_bin_packing.cpp` (`3,500` cross-checks), `Tier6FamiliesE2ETest`, `tier6Families.test.tsx` |

## 11. Current Verified Test Counts (Linux Container Baseline)

- **C++20 Engine (`ctest`):** 79 / 79 tests passing (`5,000`-instance / `3,500`-instance randomized brute-force cross-checks across all 7 families, 20,000-system Kozen-Zaks cross-check, Matroid axiom/witness verifier, currency audit/repair & bounded ATM Monte Carlo tests, 1/2-approx & ratio-hunter/complexity tests, command router protocol, SHA-256 NIST vectors, minimizer, and minimal-witness forensics).
- **Spring Boot Backend (`./mvnw test`):** 52 / 52 unit & E2E integration tests passing (live engine subprocess execution across all 7 families, `/api/v1/certify/*`, `/api/v1/currencies/*`, `/api/v1/atm/audit`, `/api/v1/labs/*`, health readiness, SHA-256 tamper rejection, `/reproduce`, legacy `RANDOMIZED_SAMPLE` compatibility, deterministic explainer, prompt-safety isolation, and offline `MockProvider` E2E).
- **React Frontend (`vitest --run`, `oxlint`, `tsc`, `vite build`):** 22 / 22 component/route/replay/certifier/cash-machine/labs/wizard tests passing, 0 lint warnings/errors, clean production bundle.

---

## 12. AI Explanations (Optional)

- **Off by Default (`greedybreaker.chat.enabled=false`):** The entire platform, C++ engine, backend, and frontend build and run cleanly with zero AI keys and zero external network access. Every experiment page still shows an always-on **Deterministic explanation** generated directly from stored counterexample and forensic records (`GET /api/v1/experiments/{id}/explanation`).
- **What Leaves Your Machine When Enabled:** Only when `GREEDYBREAKER_CHAT_ENABLED=true` and `GEMINI_API_KEY` is provided in the backend environment does `"Ask AI to elaborate"` send data over HTTPS to Google's Gemini API (`generativelanguage.googleapis.com`). Prompts contain strictly:
  1. A fixed server-side instruction forbidding verdicts, invented instances, or proof claims.
  2. A bounded `<<<STORED_ENGINE_DATA>>>` block containing only structured stored engine metrics (`problem_type`, `strategy_id`, `oracle_id`, `search_space`, evaluation counts, `minimal_instance`, greedy vs optimal values/picks, forensic divergence step). Free-text experiment `name`/`description` fields and client-supplied context strings are **never** forwarded.
  3. Up to 10 validated user questions (max 1,000 characters each; `role: "user"` only; per-IP rate limit of 10 requests/minute).
- **How to Enable:** Set backend environment variables before launching Spring Boot:
  ```bash
  export GREEDYBREAKER_CHAT_ENABLED=true
  export GEMINI_API_KEY="your-key-here"
  export GEMINI_MODEL="gemini-2.5-flash" # see backend/.env.example
  ```
  If the upstream provider fails, times out, or lacks a key, `ChatService` automatically falls back to the offline deterministic `TemplateProvider`. LLM replies are visibly badged **`AI-generated explanation, not a proof`**, and template replies are badged **`Deterministic explanation`**.
- **Attribution:** Original Gemini chatbot integration (`ChatController`, `ChatService`, initial chat widget) contributed by [`advait2811`](https://github.com/advait2811) (PR #1 / `origin/feature/chatbot`), hardened into the `integrate/chatbot` integration.

---

## 13. Limitations & Known Deviations

See [`docs/DEVIATIONS.md`](docs/DEVIATIONS.md) for a full log of algorithmic bounds, scope boundaries (including bounded empirical search, Huffman $N \le 14$ subset DP ceiling, and element-deletion minimization), and platform notes.

---

## 14. Project Structure

```text
GreedyBreaker/
├── data/                         # Verified-schema reference datasets (currencies.json, needs_verification: true)
├── engine/                       # C++20 Algorithmic Engine
│   ├── include/greedybreaker/    # Headers (core, sha256, problems [7 families], search, forensics, minimization, certifiers, labs)
│   ├── src/                      # Implementations & CLI entrypoint
│   └── tests/                    # GoogleTest suite (79 tests)
├── backend/                      # Spring Boot 3.3.4 Backend
│   ├── mvnw, mvnw.cmd            # Portable Apache Maven Wrapper
│   ├── src/main/java/            # Controllers, Services, Chat/Explainers, Entities, Repositories, DTOs
│   └── src/test/java/            # Unit & E2E Integration tests (52 tests)
├── frontend/                     # React 19 + TypeScript + Vite Workbench
│   ├── src/pages/                # Home, Experiments, NewExperiment, Detail, Certifier, CashMachineLab, Labs, Problems, Docs
│   ├── src/components/           # Navigation, ReplayPlayer, StatusBadge, ExplanationPanel, Shared
│   └── src/test/                 # Vitest + React Testing Library suite (22 tests)
├── scripts/                      # Cross-platform Linux Docker build/test runners
└── docs/                         # Specifications, deviations, and phase verification reports
```
