# Greedy Breaker: Algorithmic Counterexample Discovery, Certification & Forensic Auditing Workbench

> **"Greedy Breaker doesn't just find where greedy algorithms fail. It certifies when they cannot fail, measures how badly they fail, and audits real systems (cash machines, currencies, schedulers) that rely on them."**

---

## 1. Quick Start (`start.sh` & `stop.sh`)

Docker is the supported runtime on Windows hosts because Windows Smart App Control blocks unsigned freshly built C++ `.exe` binaries and native `.node` addons. Every core workflow runs completely offline — AI explanations are **disabled by default** and require no API keys.

### Start the Full Stack
- **Linux / macOS:**
  ```bash
  ./start.sh
  ```
- **Windows (Git Bash or WSL with Docker Desktop running):**
  ```bash
  bash start.sh
  ```
- **Supported `./start.sh` flags:**
  - `--no-build` — reuse the existing Docker image (skip container rebuild for fast restarts)
  - `--open` — open `http://localhost:8080` in your default browser once healthy
  - `-h`, `--help` — show usage summary
- **Endpoints once healthy** (polls up to `240s`):
  - **Workbench UI:** [`http://localhost:8080`](http://localhost:8080)
  - **Health Probe:** `http://localhost:8080/api/v1/health` returns `{"status":"UP","engine":"UP","database":"UP"}`

### Stop & Clean Up
- **Stop containers (preserves stored H2 experiment volume `greedybreaker_db`):**
  ```bash
  ./stop.sh            # bash stop.sh on Windows
  ```
- **Stop containers and wipe stored database volume:**
  ```bash
  ./stop.sh --purge    # prompts for confirmation; add --yes to skip prompt
  ```
  - `-h`, `--help` — print `./stop.sh` options.

### Full Linux Verification Suite (Docker / Native Linux)
- **Windows (isolated GCC 14 + JDK 21 + Node 22 containers):**
  ```powershell
  powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1
  # Optional target scope: -Target all | engine | backend | frontend
  ```
- **Linux / macOS:**
  ```bash
  bash scripts/test-linux.sh          # optional argument: all | engine | backend | frontend
  ```

---

## 2. Visual Workbench Tour

All screenshots below were captured directly from headless Chrome rendering the running Docker workbench at `http://localhost:8080`.

### Overview Dashboard (`/` — `HomePage`)
Shows live database telemetry across all **7 Combinatorial Problem Families**, SHA-256 experiment counts, and one-click workflows into Search, Replay Forensics, Problem Catalogue, and Theory Certifiers.

![Greedy Breaker Overview Dashboard showing 7 problem families, live experiment telemetry, and quick-start workflows](docs/screenshots/home-workbench.png)

### Interactive Divergence Replay & Minimization (`/experiments/:id?tab=forensics` — `ReplayPlayer`)
Scrubs through every greedy decision step on the delta-minimized witness (`exp-4f2d5e9b`, Bin Packing `[5, 4, 4, 3, 2, 2]` @ `C=10`), jumping straight to **Step 6** where First Fit Decreasing opens Bin 3 (`Gap: 1`, `50.0%` worse than `held_karp_exact`), with side-by-side Witness Exports (`JSON` / `LaTeX` / `GoogleTest`) in the Counterexample tab.

![ReplayPlayer stepped to critical divergence point 6 comparing greedy 3 bins against exact optimal 2 bins](docs/screenshots/replay-and-export.png)

### Algorithmic Theory Certifier (`/certifier` — `CertifierPage`)
Executes exact Kozen-Zaks bounded coin canonicality checks (`O(K * (c_{n-1} + c_n))` across `[1, c_{n-1} + c_n - 1]`) and $2^E$ ($n \le 12$) Edmonds-Rado Matroid Exchange verification with constructive failing weight proofs.

![Coin-System Certifier showing NON_CANONICAL verdict on {1, 3, 4} with Kozen-Zaks bound 7 and witness 6](docs/screenshots/theory-certifier.png)

### Cash Machine & World Currency Lab (`/cash-machine` — `CashMachineLabPage`)
Audits real currency denomination systems in [`data/currencies.json`](data/currencies.json) (all 7 entries verified `2026-11-30` against Federal Reserve, ECB, RBI, Bank of England, Royal Mint, and Bank of Japan references), repairs non-canonical coin sets, and simulates finite ATM cassette depletion via bounded binary-split DP + seeded Monte Carlo runs.

![Cash Machine and Currency System Lab showing Kozen-Zaks audit summary and central-bank verification badges](docs/screenshots/cash-machine-lab.png)

### Ratio Hunter & Empirical Complexity Lab (`/labs` — `LabsPage`)
Separates observed finite-$N$ OLS power-law scaling (`Median ± IQR` whiskers across configurable warm-ups, repetitions, and SplitMix64-seeded ladders) cleanly from theoretical Big-$O$ bounds and explicit container/parameter caveats.

![Empirical Complexity Lab contrasting finite-N OLS scaling N^0.89 and N^1.62 with theoretical Big-O bounds and Median ± IQR log-log chart](docs/screenshots/labs-charts.png)

---

## 3. Epistemic Rigor & Verification Discipline

Greedy Breaker strictly labels what each output mathematically establishes versus what it observes empirically so no metric overclaims:

| Epistemic Tier | What It Guarantees | Where Used in Greedy Breaker |
| :--- | :--- | :--- |
| **1. Formal Mathematical Theorems** | Unconditional truth across all valid inputs meeting the theorem's hypotheses | Kozen-Zaks Canonical Bound (`Kozen & Zaks 1994`), Edmonds-Rado Matroid Theorem (`Edmonds 1971; Rado 1957`), Fractional Knapsack LP Strong Duality, Earliest-Finish-Time Exchange Optimality, Huffman Optimality |
| **2. Exact Bounded Decision / Oracle (`EXACT`)** | Exhaustive verification over the entire theorem interval or combinatorial space inside documented ceilings | `CoinCertifier` ($K \le 25, c_K \le 50{,}000$), `MatroidCertifier` ($n \le 12$), `subset_dp_exact` ($N \le 14$ Huffman, $U \le 20$ Set Cover), `held_karp_exact` ($N \le 16$ Bin Packing), `knapsack_01` scaled DP (`W_scaled <= 250,000`, `5M` cells), and finite-space search `EXHAUSTIVE` (`exhausted_space && !limits && !early_stop`) |
| **3. Proven Approximation & Safe Fallback (`APPROXIMATION`)** | Theoretical worst-case bounds or explicit non-exact fallback above exact DP/BFS ceilings | `knapsack_01::density_or_best_item` ($1/2$-approx: $\mathrm{OPT} \le 2G$), `set_cover` ($H_U$-approx), `bin_packing` asymptotic bounds, `shannon_fano` ($< H + 2$ bits), and `OracleConfidence::APPROXIMATION` emitting `INCONCLUSIVE_NON_EXACT_ORACLE` |
| **4. Empirical Observation (`SAMPLED` / `PARTIAL`)** | Finite-budget observations, optimization lower bounds, and container-timed scaling fits | `SAMPLED` / `PARTIAL` search outcomes, `RatioHunter` worst-ratio lower bounds, `ComplexityLab` median/IQR log-log OLS fits, and `atm_audit` Monte Carlo depletion statistics |

---

## 4. Seven Problem Families & Independent Exact Oracles

Every problem module in [`engine/src/problems/`](engine/src/problems/) pairs greedy selection rules against at least one **completely independent exact oracle**. No exact oracle ever invokes or reuses the greedy strategy under test.

| Problem Family | Greedy Strategies | Independent Exact Oracle(s) | Exact Domain / Bound & Key Witness |
| :--- | :--- | :--- | :--- |
| **Coin Change** ([`coin_change.cpp`](engine/src/problems/coin_change.cpp)) | `largest_denomination_first` *(optimal iff Kozen-Zaks canonical)* | `dp_exact` ($O(KT)$ unbounded DP) & `bfs_exact` ($O(KT)$ BFS) | Exact for integer $T \ge 1$; `{1, 3, 4}` @ `6` fails (`3` vs `2` coins); `GBP_PRE_1971` @ `48` fails (`[30,12,6]` vs `[24,24]`) |
| **0/1 Knapsack** ([`knapsack_01.cpp`](engine/src/problems/knapsack_01.cpp)) | `value_density_descending`, `max_value_first`, `min_weight_first`, `density_or_best_item` *(1/2-approx)* | `dp_exact` (exact scaled 2D DP / $N \le 16$ fallback) & `exhaustive_exact` ($N \le 20$) | Scaled DP exact for `W_scaled <= 250,000`, `cells <= 5,000,000` (`APPROXIMATION` beyond); plain density fails unboundedly, while `density_or_best_item` guarantees $\mathrm{OPT} \le 2G$ |
| **Fractional Knapsack** ([`fractional_knapsack.cpp`](engine/src/problems/fractional_knapsack.cpp)) | `value_density_descending` *(mathematically optimal)*, `max_value_first`, `min_weight_first` | `continuous_lp_exact` ($O(N)$ weighted-median Lagrangian + LP duality) | Uses `select_kth_by_ratio` + 128-bit integer cross-multiplication (`U128`) without sorting; certifies `value_density_descending` via primal-dual equality while breaking weight/value rules |
| **Activity Selection** ([`activity_selection.cpp`](engine/src/problems/activity_selection.cpp)) | `earliest_finish_time` *(optimal)*, `shortest_interval`, `earliest_start_time` | `dp_exact` ($O(N \log N)$ predecessor DP) & `exhaustive_exact` ($O(2^N)$) | Single-cursor sequential `shortest_interval` / `earliest_start_time` (`act.start >= last_finish`) suffers unbounded gaps (`4.0x` on 5 intervals); `earliest_finish_time` stays optimal |
| **Huffman Coding** ([`huffman_coding.cpp`](engine/src/problems/huffman_coding.cpp)) | `standard_huffman` *(optimal)*, `shannon_fano` *(top-down split)* | `subset_dp_exact` ($O(3^N)$ optimal prefix-tree subset DP) | Exact strictly for $N \le 14$ symbols (`APPROXIMATION` above `14`); `shannon_fano` fails optimality on `{36, 18, 16, 15, 15}` (`230` vs `228` weighted bits) |
| **Set Cover** ([`set_cover.cpp`](engine/src/problems/set_cover.cpp)) | `max_newly_covered` *($H_U$-approx)* | `subset_dp_exact` ($O(M \cdot 2^U)$ shortest-path BFS) & `exhaustive_exact` ($2^M$) | Exact BFS strictly for universe $U \le 20$ (`APPROXIMATION` above `20`); breaks overlapping subsets on 6 elements (`3` vs `2` subsets) |
| **Bin Packing** ([`bin_packing.cpp`](engine/src/problems/bin_packing.cpp)) | `first_fit_decreasing`, `best_fit_decreasing`, `first_fit`, `next_fit` | `held_karp_exact` ($O(N \cdot 2^N)$ `(bins, load)` subset DP) & `exhaustive_exact` ($N \le 10$) | Exact DP strictly for $N \le 16$ items (`APPROXIMATION` above `16`); `[5, 4, 4, 3, 2, 2]` @ `C=10` breaks NF, FF, FFD, and BFD simultaneously (`3` vs `2` bins) |

---

## 5. Architecture & End-to-End Execution Flow (`C++20 -> Spring Boot -> React`)

Greedy Breaker separates numerical verification (stateless C++20 subprocess) from orchestration, integrity verification, and persistence (Spring Boot + H2 JPA) and interactive visualization (React 19 + pure-SVG SPA):

```mermaid
flowchart LR
    UI["React 19 + TS + Vite SPA\n(10 Views · Pure SVG · Exporters)"]
    API["Spring Boot 3.3.4 / Java 21\n(/api/v1 REST + @Valid)"]
    SUP["EngineProcessSupervisor\n(stdin/stdout · Wall-Clock Timeout)"]
    REPRO["ReproducibilityService\n(SHA-256 Hash + Digest Cross-Check)"]
    DB["H2 / JPA Store\n(6 Normalized Tables)"]
    CLI["C++20 greedybreaker_cli\n(command_router · schema 2.0)"]
    ENG["Solvers + Oracles + Search\n-> Minimizer -> Forensics"]
    LAB["Certifiers + ATM DP\n+ Ratio Hunter + Complexity Lab"]

    UI -- "HTTPS/HTTP JSON" --> API
    API -- "Validated Config" --> SUP
    API -- "Verify Integrity & Digest" --> REPRO
    SUP -- "stdin JSON + EOF" --> CLI
    CLI -- "search command" --> ENG
    CLI -- "certify / audit / lab" --> LAB
    ENG -- "stdout JSON + SHA-256" --> SUP
    LAB -- "stdout JSON" --> SUP
    SUP -- "Parsed DTO" --> REPRO
    REPRO -- "Verified Persist" --> DB
    DB -- "DTOs & Traces" --> UI
```

### Concrete Execution Lifecycle
1. **Frontend Workbench ([`frontend/src/App.tsx`](frontend/src/App.tsx)):** Exposes 10 routed views across 11 explicit `<Route>` paths (`/`, `/experiments`, `/experiments/new`, `/experiments/:id`, `/certifier`, `/cash-machine`, `/labs`, `/atlas`, `/problems`, `/problems/:problemId`, `/docs`) backed by pure-SVG charts (`ReplayPlayer`, Log-Log Q1–Q3 whiskers, Ratio trajectories, ATM Monte Carlo depletion) and zero native binary dependencies.
2. **REST & Bean Validation ([`backend/.../controller/`](backend/src/main/java/com/greedybreaker/controller/)):** Validates request ranges via `@Valid` and `ExperimentValidator` before computing the initial canonical SHA-256 `integrity_hash`. All `/api/v1` endpoints are additive and backward compatible.
3. **Process Supervision ([`EngineProcessSupervisor.java`](backend/src/main/java/com/greedybreaker/service/EngineProcessSupervisor.java)):** Resolves the engine executable via `GREEDYBREAKER_ENGINE_PATH`, writes canonical `"schema_version": "2.0"` JSON over child `stdin` (closing `stdin` immediately), drains `stdout`/`stderr` concurrently to avoid pipe deadlocks, and enforces wall-clock timeouts with `destroyForcibly()`.
4. **C++20 Authoritative Execution ([`command_router.cpp`](engine/src/cli/command_router.cpp)):**
   - For `"search"`: deterministic candidate generation (`EXHAUSTIVE`, seeded `RANDOMIZED`, `GUIDED`, `HYBRID`) -> dual execution (`Greedy` vs independent `ExactOracle`) -> `CounterexampleMinimizer` (iterative single-element deletion across all 7 families + `target`/denomination/`capacity` decrements where applicable) -> `ForensicAnalyzer` (post-minimization step-by-step divergence trace) -> C++ FIPS 180-4 SHA-256 digests (`integrity_hash`, `result_digest`) -> honest `SearchCoverage` (`EXHAUSTIVE` only on complete unclipped sweep, else `PARTIAL` or `SAMPLED`).
   - For standalone commands (`"certify_coin"`, `"coin_audit"`, `"repair_coin"`, `"atm_audit"`, `"certify_matroid"`, `"ratio_hunt"`, `"complexity_lab"`): executes Kozen-Zaks DP, Edmonds-Rado bitmask axiom proofs, binary-split bounded ATM DP, SplitMix64 hill-climbing, or warmed median/IQR scaling ladders.
5. **Cryptographic Content Audit ([`ReproducibilityService.java`](backend/src/main/java/com/greedybreaker/service/ReproducibilityService.java)):** Recomputes UTF-8 sorted-key canonical JSON SHA-256 digests on the JVM side and rejects any mismatch from the engine before committing to the 6 H2 JPA tables (`experiments`, `experiment_configurations`, `experiment_executions`, `counterexamples`, `forensic_reports`, `reproducibility_tokens`). `/experiments/{id}/reproduce` creates a linked child run via `parent_experiment_id` and re-verifies byte-identical outputs.

---

## 6. Feature, Status & Test Evidence Matrix

| Feature / Capability | Status | Verification Evidence |
| :--- | :--- | :--- |
| **7 Greedy Problem Families & Independent Exact Oracles** | Verified | `engine/src/problems/*.cpp`, `ctest` `84/84` (`3,500–5,000` randomized brute-force cross-checks per family) |
| **Honest Coverage (`EXHAUSTIVE` / `PARTIAL` / `SAMPLED`)** | Verified | `search_engine.cpp`, `ExperimentEndToEndIntegrationTest`, `ExperimentServiceIntegrityTest` |
| **Delta Minimization, Replay Forensics & SHA-256 Audit** | Verified | `minimizer.cpp`, `forensics.cpp`, `sha256.cpp`, `ReproducibilityServiceTest`, `ExperimentServiceIntegrityTest` |
| **Throughput Parity (`pre-P0.1` vs `HEAD`)** | Verified | [`docs/PROGRESS.md`](docs/PROGRESS.md) (`knapsack_01`: `90,284` vs `89,170` inst/s; `coin_change`: `186,409` vs `150,478` inst/s) |
| **One-Command Docker Lifecycle (`start.sh` / `stop.sh`)** | Verified | [`Dockerfile`](Dockerfile), [`docker-compose.yml`](docker-compose.yml), [`start.sh`](start.sh), [`stop.sh`](stop.sh), [`HealthControllerTest`](backend/src/test/java/com/greedybreaker/integration/HealthControllerTest.java) |
| **Workbench UI & Pure-SVG Visualizations** | Verified | [`index.css`](frontend/src/index.css), [`Navigation.tsx`](frontend/src/components/Navigation.tsx), [`ReplayPlayer.tsx`](frontend/src/components/ReplayPlayer.tsx), `workbenchUi.test.tsx`, live captures in [`docs/screenshots/`](docs/screenshots/) |
| **Theory Certifiers (Kozen-Zaks & Edmonds-Rado Matroids)** | Verified | [`coin_certifier.cpp`](engine/src/certifiers/coin_certifier.cpp), [`matroid_certifier.cpp`](engine/src/certifiers/matroid_certifier.cpp), [`test_certifiers.cpp`](engine/tests/unit/test_certifiers.cpp) (`20,000` coin checks), `CertifierControllerTest` |
| **Cash Machine & World Currency Lab (`2026-11-30` Audit)** | Verified | [`data/currencies.json`](data/currencies.json) (`needs_verification: false`, central-bank citations), [`atm_simulator.cpp`](engine/src/certifiers/atm_simulator.cpp), [`test_atm_currency.cpp`](engine/tests/unit/test_atm_currency.cpp), `AtmAndCurrencyControllerTest` |
| **Ratio Hunter, Knapsack `1/2`-Approx & Upgraded Complexity Lab** | Verified | [`labs.cpp`](engine/src/labs/labs.cpp) (configurable warm-up, repetitions, Median/IQR, SplitMix64, env metadata), [`test_labs.cpp`](engine/tests/unit/test_labs.cpp), `LabControllerTest`, `labs.test.tsx` |
| **Witness Exporters (`JSON`/`LaTeX`/`GoogleTest`) & Failure Atlas** | Verified | [`counterexampleExport.ts`](frontend/src/utils/counterexampleExport.ts), [`FailureAtlasPage.tsx`](frontend/src/pages/FailureAtlasPage.tsx), `tier7AtlasExport.test.tsx` |
| **Feature-Flagged AI Explainer (`advait2811` / Hardened)** | Verified (Off Default) | [`ChatController.java`](backend/src/main/java/com/greedybreaker/chat/ChatController.java), `ChatService`, `ChatFeatureFlagTest`, `ChatEnabledMockE2ETest`, `explanationPanel.test.tsx` |
| **GitHub Actions CI Workflow (`.github/workflows/ci.yml`)** | Updated (Awaiting Fresh CI Run) | [`.github/workflows/ci.yml`](.github/workflows/ci.yml) updated to use runner-installed `mvn -B test` after `mvnw` fetch failure on run `46572822926`; awaits fresh remote run on push |
| **Stretch Scope (Whitelist DSL / Weighted Interval & TSP)** | Not Implemented | Deliberately omitted cleanly — documented in [`docs/DEVIATIONS.md`](docs/DEVIATIONS.md) |

---

## 7. Known Limitations & Scope Boundaries

Full technical boundaries are catalogued in [`docs/DEVIATIONS.md`](docs/DEVIATIONS.md):
- **Exact Oracle Ceilings:** Above $N = 14$ (Huffman `subset_dp_exact`), $U = 20$ (Set Cover BFS), $N = 16$ (Bin Packing `held_karp_exact`), or Knapsack scaled DP bounds (`W_scaled <= 250,000`, `5,000,000` cells with $N > 16$), oracles emit `OracleConfidence::APPROXIMATION` and `core::verify()` sets `INCONCLUSIVE_NON_EXACT_ORACLE` rather than falsely claiming counterexamples.
- **Certifier Ceilings:** Kozen-Zaks checks $K \le 25$, $c_K \le 50{,}000$ directly (Pearson's $O(K^3)$ algorithm is omitted); `MatroidCertifier` operates on explicit bitmask families up to $n \le 12$ ($4{,}096$ subsets).
- **Minimization Scope:** `CounterexampleMinimizer` establishes **1-minimality** under iterative single-element deletion plus parameter decrements (`coin_change` target/denominations and knapsack `capacity`), rather than global Kolmogorov minimization of item weights/frequencies/timestamps.
- **Repair & ATM Simulation Models:** `repair_coin` searches single integer additions $d \in [2, \min(c_{K-1}+c_K, 250)]$; `atm_audit` Monte Carlo simulates $1..8$ uniform random withdrawals over the grid rather than empirical bank-transaction datasets.
- **Empirical Non-Proofs:** `NO_COUNTEREXAMPLE` under `PARTIAL`/`SAMPLED`, `ratio_hunt` worst ratios, and `complexity_lab` OLS slopes (affected by container scheduling, caches, JVM IPC, and auxiliary parameter coupling $W=12N$, $T=\max(60, 25N)$) never constitute mathematical proofs.
- **Checksums & Windows Runtime:** SHA-256 `integrity_hash`/`result_digest` provide deterministic canonical content verification rather than keyed HMACs or asymmetric signatures; Docker/Linux is required where Windows Smart App Control blocks unsigned `.exe`/`.node` binaries.

---

## 8. Verified Test Baseline & Documentation

| Layer | Runner (`scripts/test-linux.ps1` / `.sh`) | Verified Result | Details |
| :--- | :--- | :--- | :--- |
| **C++20 Engine** | `ctest --output-on-failure` | **84 / 84 passing** | Includes `3,500–5,000` randomized brute-force checks per family, `20,000` Kozen-Zaks checks, Matroid witnesses, verified currency audit, repair/ATM MC, `1/2`-approx, Complexity Lab, & security/math hardening tests (`5.83 s`) |
| **Spring Boot Backend** | `./mvnw -B test` | **57 / 57 passing** | `0` failures, `0` errors, `0` skipped across `/api/v1` endpoints, live engine runs on all 7 families, certifiers, currencies, ATM, labs, SHA-256 tamper rejection, subprocess/input hardening, health, & AI flags (`20.285 s`) |
| **React Frontend** | `oxlint` · `vitest --run` · `tsc -b && vite build` | **0 lint / 28 / 28 tests** | `8` Vitest files green (`1.82 s`), `0` warnings/`0` errors across `36` files (`204 ms`), clean Vite bundle (`514 ms`) |

- **Algorithmic Theory & Epistemic Reference:** [`docs/THEORY.md`](docs/THEORY.md)
- **Verified Paper & Benchmark Facts:** [`docs/PAPER_FACTS.md`](docs/PAPER_FACTS.md)
- **Known Bounds & Deviations:** [`docs/DEVIATIONS.md`](docs/DEVIATIONS.md)
- **Complete Technical Code Audit:** [`CODE_REPORT.md`](CODE_REPORT.md)
- **Viva & 5-Minute Live Demo Script:** [`docs/VIVA_GUIDE.md`](docs/VIVA_GUIDE.md)
- **Tiered Development Progress Log:** [`docs/PROGRESS.md`](docs/PROGRESS.md)

### Optional AI Explanations (Disabled by Default)
Set `GREEDYBREAKER_CHAT_ENABLED=true`, `GEMINI_API_KEY`, and `GEMINI_MODEL` in your environment before starting Spring Boot ([`backend/.env.example`](backend/.env.example), [`docker-compose.yml`](docker-compose.yml)). Only structured stored metrics inside `<<<STORED_ENGINE_DATA>>>` plus validated user questions reach the provider; responses always display **`AI-generated explanation, not a proof`**.
*(Attribution: initial Gemini explainer/widget by [`advait2811`](https://github.com/advait2811), hardened on `extraordinary-v3`.)*
