# Greedy Breaker: Discovery, Certification & Forensic Auditing for Greedy Algorithms

> **"Greedy Breaker doesn't just find where greedy algorithms fail. It certifies when they cannot fail, measures how badly they fail, and audits real systems (cash machines, currencies, schedulers) that rely on them."**

---

## 1. Run the Project (Quick Start)

Docker is the supported runtime on Windows machines because Windows Smart App Control blocks unsigned freshly built C++ `.exe` binaries and native `.node` addons.

- **Windows (Git Bash or WSL with Docker Desktop running):**
  ```bash
  bash start.sh
  ```
- **Linux / macOS:**
  ```bash
  ./start.sh
  ```
- **App URL & Readiness Check:** Open **`http://localhost:8080`** (health endpoint `http://localhost:8080/api/v1/health` returns `{"status":"UP","engine":"UP","database":"UP"}`).
- **Stop (keeps stored experiments):** `./stop.sh` (`bash stop.sh` on Windows)
- **Stop & Wipe Database Volume:** `./stop.sh --purge` (pass `--yes` to skip prompt)
- **Zero API keys or network access required:** AI chat (`GREEDYBREAKER_CHAT_ENABLED`) defaults to `false`. Deterministic explanations and all algorithmic tools work completely offline.

### Running Full Linux Verification Locally (Docker)
*(Recommended on Windows hosts with Smart App Control / WDAC blocking unsigned `.exe` binaries)*:
```powershell
powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1
```
Linux/macOS hosts:
```bash
bash scripts/test-linux.sh
```

---

## 2. Visual Workbench Tour (Screenshot Placeholders)

- `![Home Workbench Dashboard — 7 Problem Families & Quick Starts](docs/screenshots/home-workbench.png)` *(placeholder — capture live from `http://localhost:8080/`)*
- `![Minimal Counterexample, Forensics ReplayPlayer & Witness Export](docs/screenshots/replay-and-export.png)` *(placeholder — capture from `/experiments/{id}?tab=forensics`)*
- `![Cash Machine & World Currency Audit Lab (Currencies, Repair, ATM Monte Carlo)](docs/screenshots/cash-machine-lab.png)` *(placeholder — capture from `/cash-machine`)*
- `![Ratio Hunter 1/2-Approx Comparison & Complexity Log-Log Plot](docs/screenshots/labs-charts.png)` *(placeholder — capture from `/labs`)*

---

## 3. Core Capabilities

- **7 Combinatorial Problem Families + Independent Exact Oracles:** Dual-execution against exact mathematical algorithms that never share code with or call the greedy heuristic under test (`dp_exact` / `bfs_exact`, Scaled/2D Knapsack DP, $O(N)$ Weighted-Median LP Duality, $O(N \log N)$ Interval DP, $O(3^N)$ Huffman Subset DP, $O(M \cdot 2^U)$ Set Cover BFS, $O(N \cdot 2^N)$ Bin Packing Subset DP).
- **Theory Certifiers (`/certifier`):**
  - **Coin System Canonicality:** Exact Kozen-Zaks verification across $[1, c_{n-1} + c_n - 1]$ (`<= 50,000`).
  - **Matroid Axiom Verifier:** Exact $2^E$ ($n \le 12$) checks of Non-Empty, Hereditary, and Steinitz Exchange axioms with constructive counterexample weighting `w(e) = k+2 / k+1` (`Edmonds-Rado`).
- **Cash Machine & World Currency Lab (`/cash-machine`):** Audits curated currencies (`data/currencies.json` with `"needs_verification": true`), repairs non-canonical coin sets (`{1,3,4} -> +2`), and simulates depleted ATM cassettes via exact binary-split bounded DP + seeded Monte Carlo customer depletion.
- **Ratio Hunter & Empirical Complexity Lab (`/labs`):** Seeded random-restart hill-climbing contrasting unbounded `knapsack_01` density greedy vs `density_or_best_item` (`<= 2.0x` $1/2$-approximation), plus batch-timed doubling-$N$ median/IQR log-log OLS slopes with explicit caveats.
- **Failure Atlas & Witness Exports (`/atlas`, `/experiments/:id`):** Searchable canonical failure compendium with deep links and 1-click export of minimal witnesses to JSON, LaTeX, or standalone GoogleTest C++.
- **Honest Coverage, Delta Minimization, Replay & SHA-256 Integrity:** Reports `EXHAUSTIVE`, `PARTIAL`, or `SAMPLED`; shrinks counterexamples to 1-minimal form; captures step-by-step divergence; cross-verifies FIPS 180-4 SHA-256 `integrity_hash` & `result_digest` between C++ and Java.

---

## 4. Supported Problem Families

| Problem Family | Greedy Strategies | Independent Exact Oracle | Counterexample Discovery |
| :--- | :--- | :--- | :--- |
| **Coin Change** | `largest_denomination_first` | `dp_exact` ($O(KT)$ DP) / `bfs_exact` | Non-canonical coin systems (e.g. `{1,3,4}` @ `6`, pre-1971 GBP @ `48`) |
| **0/1 Knapsack** | `value_density_descending`, `density_or_best_item` (1/2-Approx), `max_value_first`, `min_weight_first` | `dp_exact` ($O(NW)$ / scaled DP) / `exhaustive_exact` | Capacity stranding traps; `1/2`-approx single-item rescue |
| **Fractional Knapsack** | `value_density_descending` (Optimal), `max_value_first`, `min_weight_first` | `continuous_lp_exact` ($O(N)$ Weighted-Median Lagrangian + LP Duality) | Breaks non-density rules; certifies density rule via LP duality |
| **Activity Selection** | `earliest_finish_time` (Optimal), `shortest_interval`, `earliest_start_time` | `dp_exact` ($O(N \log N)$ DP) / `exhaustive_exact` | Breaks `shortest_interval` & `earliest_start_time`; verifies EFT |
| **Huffman Coding** | `standard_huffman` (Optimal), `shannon_fano` | `subset_dp_exact` ($O(3^N)$ Subset DP, $N \le 14$) | Breaks top-down `shannon_fano`; verifies bottom-up Huffman |
| **Set Cover** | `max_newly_covered` | `subset_dp_exact` ($O(M \cdot 2^U)$ BFS, $U \le 20$) / `exhaustive_exact` | Chvatal overlapping traps (`3` vs `2` subsets on 6 elements) |
| **Bin Packing** | `first_fit_decreasing`, `best_fit_decreasing`, `first_fit`, `next_fit` | `held_karp_exact` ($O(N \cdot 2^N)$ Subset DP, $N \le 16$) / `exhaustive_exact` | Breaks FFD/BFD/FF/NF on `[5,4,4,3,2,2]` @ `C=10` (`3` vs `2` bins) |

---

## 5. Architecture

```text
React 19 + TypeScript + Vite UI (10 Pages, ReplayPlayer, Pure-SVG Charts, Theme & Toasts)
         │  REST / JSON (/api/v1 — strictly backward-compatible & additive)
Spring Boot 3.3.4 / Java 21 Backend (JPA + H2, Process Supervisor, Validator, SHA-256 Audit)
         │  Stdin/Stdout JSON Protocol (schema_version "2.0")
C++20 Authoritative Engine (7 Problem Families, Oracles, Certifiers, Labs, Minimizer, Forensics)
```

---

## 6. Feature, Status & Evidence Matrix

| Feature / Capability | Status | Evidence (Code / Tests / Reports) |
| :--- | :--- | :--- |
| **7 Greedy Problem Families & Independent Exact Oracles** | Verified | `engine/src/problems/*.cpp`, `ctest` 79/79 (`5,000`/`3,500`-instance randomized brute-force checks) |
| **Honest Coverage (`EXHAUSTIVE` / `PARTIAL` / `SAMPLED`)** | Verified | `search_engine.cpp`, `ExperimentEndToEndIntegrationTest`, `ExperimentServiceIntegrityTest` |
| **Delta Minimization, Replay Forensics & SHA-256 Digest Audit** | Verified | `minimizer.cpp`, `forensics.cpp`, `sha256.cpp`, `ReproducibilityServiceTest`, `ExperimentServiceIntegrityTest` |
| **Throughput Parity (`pre-P0.1` vs `HEAD`)** | Verified | `docs/PROGRESS.md` (`knapsack_01`: `90,284` vs `89,170` inst/s; `coin_change`: `186,409` vs `150,478` inst/s) |
| **One-Command Docker Demo & Readiness Check** | Verified | `Dockerfile`, `docker-compose.yml`, `HealthController.java`, `SpaWebConfig.java`, `HealthControllerTest` |
| **Research Workbench UI + Pure-SVG Visualizations** | Verified | `frontend/src/index.css`, `Navigation.tsx`, `ReplayPlayer.tsx`, `Shared.tsx`, `workbenchUi.test.tsx` |
| **Theory Certifiers (Kozen-Zaks & Edmonds-Rado Matroids)** | Verified | `coin_certifier.cpp`, `matroid_certifier.cpp`, `CertifierPage.tsx`, `test_certifiers.cpp` (`20,000` checks), `CertifierControllerTest` |
| **Cash Machine & World Currency Lab** | Verified | `data/currencies.json` (`needs_verification: true`), `atm_simulator.cpp`, `AtmAndCurrencyController.java`, `CashMachineLabPage.tsx`, `test_atm_currency.cpp`, `AtmAndCurrencyControllerTest` |
| **Ratio Hunter, Knapsack 1/2-Approx & Complexity Lab** | Verified | `labs.cpp`, `knapsack_01.cpp`, `LabController.java`, `LabsPage.tsx`, `test_labs.cpp`, `LabControllerTest`, `labs.test.tsx` |
| **Witness Exporters (JSON/LaTeX/GoogleTest) & Failure Atlas** | Verified | `counterexampleExport.ts`, `FailureAtlasPage.tsx`, `tier7AtlasExport.test.tsx` |
| **Feature-Flagged AI Explainer (`advait2811` / H1–H10)** | Verified (Off Default) | `ChatController.java`, `ChatService.java`, `ChatFeatureFlagTest`, `ChatEnabledMockE2ETest`, `explanationPanel.test.tsx` |
| **GitHub Actions CI Workflow (`.github/workflows/ci.yml`)** | Authored (Not Yet Run on GH) | `.github/workflows/ci.yml` mirrors `scripts/test-linux.sh`; awaiting remote push to GitHub Actions |
| **Stretch Scope (Whitelist DSL / Weighted Interval & TSP)** | Not Implemented | Deliberately omitted cleanly — documented in `docs/DEVIATIONS.md` |

---

## 7. Verified Test Counts (Linux Container Baseline)

- **C++20 Engine (`ctest`):** **79 / 79 tests passing** (including `3,500–5,000` randomized brute-force oracle cross-checks per family, `20,000` Kozen-Zaks checks, Matroid exchange witnesses, Currency repair/ATM Monte Carlo, 1/2-approx & Ratio Hunter/Complexity Lab tests).
- **Spring Boot Backend (`./mvnw test`):** **52 / 52 unit & E2E integration tests passing** (`0` failures, `0` errors, `0` skipped — covering all `/api/v1` endpoints, live engine execution across all 7 families, `/certify/*`, `/currencies/*`, `/atm/audit`, `/labs/*`, SHA-256 tamper rejection, `/reproduce`, health probe, and AI feature flags).
- **React Frontend (`oxlint`, `vitest --run`, `tsc -b && vite build`):** **25 / 25 tests passing** across 8 test files, **0 lint warnings / 0 errors** (36 files), clean TypeScript & Vite production build.

---

## 8. Documentation & Limitations

- **Theory & Proofs:** [`docs/THEORY.md`](docs/THEORY.md) *(draft — to be reviewed by the author)*
- **Viva & 5-Min Demo Guide:** [`docs/VIVA_GUIDE.md`](docs/VIVA_GUIDE.md)
- **Progress Log & Benchmarks:** [`docs/PROGRESS.md`](docs/PROGRESS.md)
- **Honest Bounds & Deviations:** [`docs/DEVIATIONS.md`](docs/DEVIATIONS.md)
- **Complete Technical Audit:** [`CODE_REPORT.md`](CODE_REPORT.md)

### Optional AI Explanations (Disabled by Default)
Set `GREEDYBREAKER_CHAT_ENABLED=true`, `GEMINI_API_KEY`, and `GEMINI_MODEL` in environment before launching Spring Boot (`backend/.env.example`, `docker-compose.yml`). Only structured stored metrics inside `<<<STORED_ENGINE_DATA>>>` plus validated user questions reach the provider; all LLM responses are badged **`AI-generated explanation, not a proof`**.
*(Attribution: initial Gemini explainer/widget by [`advait2811`](https://github.com/advait2811), hardened on `extraordinary-v3`.)*
