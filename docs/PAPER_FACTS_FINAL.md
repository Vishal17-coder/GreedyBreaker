# GreedyBreaker — Final Verified Paper Reference (`PAPER_FACTS_FINAL`)

> **Scope & Ground Truth:** Every architecture fact, version string, commit hash, line count, boundary constant, test count, SHA-256 digest, and benchmark measurement below was directly observed by inspecting the repository and executing live Linux Docker verification suites, `greedybreaker_cli` runs, and Docker Compose API checks on `2026-12-01` **after** the minimized-counterexample forensic consistency fix. Historical baseline figures from [`docs/PAPER_FACTS.md`](PAPER_FACTS.md) (`36b6612`) and pushed `main` (`db2a656`) are explicitly separated wherever they differ.

---

## 1. Template Availability & Evidence Policy

- **External LaTeX `.tex` Manuscript:** **NOT PRESENT IN REPOSITORY.** Searching the workspace and parent directories for `*.tex`, `*.bib`, `*.cls`, or `*.sty` manuscript files returned `0` files (`TemplateProvider.java` and `.github` PR/markdown files are code/repo artifacts). Consequently, exact `.tex` line numbers and literal red `TODO` token counts inside the author's separate `.tex` manuscript are `NOT OBSERVABLE`; every technical, mathematical, experimental, and manual category typically marked by IEEE template `TODO`s is mapped in [`docs/PAPER_READINESS_AUDIT.md`](PAPER_READINESS_AUDIT.md) and [`docs/PAPER_MANUAL_CONFIRMATIONS.md`](PAPER_MANUAL_CONFIRMATIONS.md).
- **Non-Technical / External Items:** Author legal full names, institutional affiliations, funding/grants, collaborator co-authorship consent (`advait2811`), venue copyright notice, and institutional AI-disclosure policy cannot be derived from source control and remain isolated in [`docs/PAPER_MANUAL_CONFIRMATIONS.md`](PAPER_MANUAL_CONFIRMATIONS.md).

---

## 2. Repository State, Lineage & Contributors

| Field | Verified Observation |
| :--- | :--- |
| **Active Branch & `HEAD`** | `main` at `db2a656d205d3a6808601a65e026e08335f199e5` (`2026-12-01`, *"Merge extraordinary-v3 into main"*) |
| **Feature Branch Tip** | `extraordinary-v3` at `9cdcadcf1d8790e923df7b20f61662b960a07b34` (`2026-12-01`) |
| **Commit History Span** | `2026-10-04` (`104f0ff`) through `2026-12-01` (`db2a656`); `49` commits attributed in `git shortlog` |
| **Contributors in Git Log** | `Vishal17-coder <vishalwale17@email.com>` (`47` commits); `advait2811 <advait.ugavekar06@gmail.com>` (`2` commits: `8fab625` on `2026-11-11` and `df32302` on `2026-11-28`, integrated via `--no-ff` merge `45fe0c4` and hardened across commits `H1..H10`) |
| **Uncommitted Working Tree Changes (`git status`)** | `18` modified tracked files (`+1,474 / -66` lines across `engine/`, `backend/`, and `frontend/` covering the pre-existing uncommitted DOM Pipeline Visualizer `/visualizer` edits plus the minimized-forensics fix & regression tests) + untracked DOM Pipeline Visualizer & witness helper (`8` files in `frontend/src/`) + untracked `docs/PAPER_*.md` audit reports (`6` files). Engine/backend/frontend tests and Docker Compose were verified locally; these uncommitted changes have **not** been committed or pushed to GitHub Actions. |
| **Remote GitHub Actions CI Status** | `.github/workflows/ci.yml` (`ubuntu-24.04`) ran runner-installed `mvn -B test` on `db2a656` after `9cdcadc` fixed a prior `./mvnw` download failure (run `46572822926`). Local Docker Linux suite verifies the current working tree (`180 / 180`), while remote CI awaits commit/push when ready. |

---

## 3. Verified Hardware, Container Runtime & Toolchain Versions

### 3.1 Historical Baseline vs. Live Re-Verification Session

| Component | Historical [`PAPER_FACTS.md`](PAPER_FACTS.md) Baseline (`36b6612`) | Live Verified Session (`2026-12-01`, `db2a656` + working tree) |
| :--- | :--- | :--- |
| **Host OS** | `Windows-10-10.0.26300-SP0` | `Microsoft Windows NT 10.0.26300.0` (`Win32NT`) |
| **Host Physical RAM** | *Not explicitly printed (Docker VM ~7.56 GiB)* | `16,766,066,688` bytes (`~15.61 GiB` physical host memory) |
| **Processor** | `Intel(R) Core(TM) Ultra 5 125H` (`14` physical cores, `18` logical WMI) | `Intel(R) Core(TM) Ultra 5 125H` (`18` logical CPUs; WSL2 `lscpu`: `1` socket, `9` cores/socket × `2` threads/core = `18` CPUs) |
| **Docker Engine** | `29.8.2` (`8,119,709,696` bytes VM RAM, `18` CPUs) | `29.10.1` (`8,119,717,888` bytes ≈ `7.56 GiB` VM RAM, `18` CPUs, `x86_64`) |
| **Linux Container OS / Kernel** | Kernel `6.6.114.1-microsoft-standard-WSL2` | `Debian GNU/Linux 13 (trixie)`, Kernel `6.6.114.1-microsoft-standard-WSL2 #1 SMP PREEMPT_DYNAMIC Mon Dec 1 20:46:23 UTC 2025 x86_64` |

### 3.2 Language, Build & Dependency Versions (Directly Measured)

| Layer | Component / Library | Verified Version / Configuration |
| :--- | :--- | :--- |
| **C++ Engine** | Compiler / Standard / Flags | `g++ (GCC) 14.4.0`, `CMAKE_CXX_STANDARD=20` (`REQUIRED=ON`, `EXTENSIONS=OFF`), `Release` (`-O3 -DNDEBUG -Wall -Wextra -Wpedantic`) |
| **C++ Engine** | Build System & Libraries | `CMake 3.31.6`, `Ninja 1.12.1`, `nlohmann/json v3.11.3` (SHA-256 pinned in `CMakeLists.txt`), `GoogleTest v1.14.0` |
| **Backend** | Java / Maven | `OpenJDK 21` (`maven:3.9-eclipse-temurin-21` test container; `eclipse-temurin:21-jre` runtime); `Apache Maven 3.9` |
| **Backend** | Spring Boot Stack | `Spring Boot 3.3.4`, `Hibernate ORM 6.5.3.Final`, `Apache Tomcat 10.1.30`, `Jackson Databind 2.17.2`, `H2 Database 2.2.224`, `JUnit Jupiter 5.10.3`, `Maven Surefire 3.2.5` |
| **Frontend** | Node & Core Tooling | `Node v22` (`node:22-bookworm-slim`), `npm 10.9.9` |
| **Frontend** | Locked NPM Dependencies | `react 19.3.0`, `react-dom 19.3.0`, `react-router-dom 7.18.4`, `typescript 6.0.3`, `vite 8.3.2`, `vitest 5.1.2`, `oxlint 1.86.0`, `happy-dom 21.0.4`, `@testing-library/react 16.3.3` |
| **Production Image** | `greedybreaker-greedybreaker:latest` | `580 MB` final JRE image (`169 MB` content size, `Dockerfile` 4-stage build), non-root `uid=1001(greedybreaker)` |

---

## 4. Codebase & Functional Inventory

### 4.1 Physical File & Line Counts (Excl. `build*`, `target*`, `node_modules`, `.git`, `screenshots`)

| Module | Scope (`len(text.splitlines())`) | Files | Total Physical Lines | Notes |
| :--- | :--- | :---: | :---: | :--- |
| **`engine`** | `engine/include`, `engine/src`, `engine/CMakeLists.txt` (`.hpp/.cpp/.txt`) | `46` | `9,515` | Includes minimized `ForensicReport` fields & divergence handlers |
| **`engine_tests`** | `engine/tests` (`.cpp/.txt`) | `16` | `2,510` | Includes `+2` new `test_forensics.cpp` tests (`CoinChangeInfeasible`, `HuffmanCoding`) |
| **`backend`** | `backend/src/main`, `backend/pom.xml` (`.java/.properties/.xml`) | `75` | `6,546` | Includes nullable `forensic_reports` columns & minimized `ChatContextBuilder` priority |
| **`backend_tests`** | `backend/src/test` (`.java`) | `22` | `2,802` | Includes `+3` new unit/integration tests |
| **`frontend_src`** | `frontend/src` (`.ts/.tsx/.css`, incl. uncommitted `/visualizer` + `witnessResolution.ts`) | `43` | `15,142` | `oxlint` lints `44` JS/TS files (`vite.config.ts` included) |
| **Total Code + Tests** | Engine + Backend + Frontend source & test trees | **`202`** | **`36,515`** | Pre-Visualizer `db2a656` baseline was `196` files / `27,234` non-empty or formatted baseline lines in `PAPER_FACTS.md` |

### 4.2 System Component Inventory

- **7 Combinatorial Problem Families (`ProblemRegistryService` / CLI `search`):**
  `coin_change` (`MINIMIZE`), `knapsack_01` (`MAXIMIZE`), `activity_selection` (`MAXIMIZE`), `fractional_knapsack` (`MAXIMIZE`), `huffman_coding` (`MINIMIZE`), `set_cover` (`MINIMIZE`), `bin_packing` (`MINIMIZE`).
- **18 Greedy Strategies:** `largest_denomination_first` (Coin); `value_density_descending`, `density_or_best_item`, `max_value_first`, `min_weight_first` (0/1 Knapsack); `earliest_finish_time`, `shortest_interval`, `earliest_start_time` (Activity); `value_density_descending`, `max_value_first`, `min_weight_first` (Fractional Knapsack); `standard_huffman`, `shannon_fano` (Huffman); `max_newly_covered` (Set Cover); `first_fit_decreasing`, `best_fit_decreasing`, `first_fit`, `next_fit` (Bin Packing).
- **12 Oracle Implementations (`solve_exact_*`):** `dp_exact` & `bfs_exact` (Coin); `dp_exact` & `exhaustive_exact` (0/1 Knapsack); `dp_exact` & `exhaustive_exact` (Activity); `continuous_lp_exact` (Fractional); `subset_dp_exact` (Huffman); `subset_dp_exact` & `exhaustive_exact` (Set Cover); `held_karp_exact` & `exhaustive_exact` (Bin Packing). *(Note: `bin_packing`'s `"held_karp_exact"` implements exact `(bins_used, last_bin_load)` subset DP in $O(N \cdot 2^N)$, not TSP $O(N^2 2^N)$.)*
- **8 CLI Protocol Commands (`schema_version = "2.0"`):** `search` (default when omitted), `certify_coin`, `certify_matroid`, `coin_audit`, `repair_coin`, `atm_audit`, `ratio_hunt`, `complexity_lab`.
- **23 Spring Boot Controller Handler Methods (`24` URL Paths):** `ExperimentController` (`11`), `AtmAndCurrencyController` (`3`), `CertifierController` (`2`), `LabController` (`2`), `ProblemController` (`2`), `ChatController` (`2`), `HealthController` (`1` method mapping `/api/v1/health` & `/health`).
- **6 JPA/H2 Persistence Tables:** `experiments`, `experiment_configurations`, `experiment_executions`, `counterexamples`, `forensic_reports` *(extended with nullable minimized witness columns)*, `reproducibility_tokens`.
- **12 Explicit React Router Pages:** `/` (`HomePage`), `/visualizer` (`VisualizerPage`, uncommitted), `/experiments`, `/experiments/new`, `/experiments/:id`, `/certifier`, `/cash-machine`, `/labs`, `/atlas`, `/problems`, `/problems/:problemId`, `/docs` (plus catch-all `*` redirect to `/`).
- **9 Curated Entries in Failure Atlas (`/atlas`):** Spanning all `7` problem families (`7` `FAILURE`, `1` `APPROX`, `1` `OPTIMAL`).
- **3 Minimal Witness Export Formats (`counterexampleExport.ts`):** Canonical JSON, IEEE LaTeX `figure`/`tabular` snippet, and standalone GoogleTest C++ unit regression calling `ForensicAnalyzer::analyze_instance(...)`.

---

## 5. Architecture, Epistemic Model & Scope Boundaries

1. **Isolated Subprocess IPC:** `EngineProcessSupervisor` spawns ahead-of-time compiled C++20 `greedybreaker_cli` via `ProcessBuilder`, writes bounded JSON to `stdin`, drains `stdout` (`<= 16 MiB`) and `stderr` (`<= 256 KiB`) concurrently on Java 21 virtual threads, bounds concurrency via fair `Semaphore(max(8, 2 * CPUs))`, strips environment variables (`SAFE_CHILD_ENV_KEYS`), and forcibly terminates timed-out process trees. C++ enforces `16 MiB` input and `128`-level JSON depth caps (`main.cpp`).
2. **Oracle Independence & Fail-Closed Epistemic Classification:** No exact oracle delegates to any greedy heuristic under test. Exceeding hard DP/BFS caps (`N > 14` Huffman, `U > 20` Set Cover, `N > 16` Bin Packing, or non-scalable 0/1 Knapsack with `N > 16` exceeding `W_scaled <= 250,000` or `5,000,000` cells) returns `OracleConfidence::APPROXIMATION`, causing `core::verify()` to set `is_counterexample = false`.
3. **Hard Engine Caps:** `certify_coin` ($K \le 25, c_K \le 50{,}000, c_1=1$); `certify_matroid` ($n \le 12$, `weight_trials` in `[1, 200]`); `repair_coin` ($d \in [2, \min(c_{K-1}+c_K, 250)]$); `atm_audit` (`<= 12` coins, count `[0, 200]`, amount `<= 50,000`, grid `<= 250`, `mc_trials in [0, 200]`); `CounterexampleMinimizer` establishes **1-minimality** under configured reductions rather than global Kolmogorov minimality; space estimates clamp at $10^{12}$.
4. **Canonical SHA-256 Verification:** C++ (`sha256.cpp`) and Java (`ReproducibilityService.java`) compute identical unkeyed FIPS 180-4 SHA-256 digests over UTF-8 sorted-key canonical JSON for `integrity_hash` and `result_digest`. `ExperimentService` rejects mismatches with `EngineExecutionException`. These are deterministic integrity checksums, not keyed HMACs or asymmetric signatures.
5. **Minimized Forensic Attribution Consistency (Fixed `2026-12-01`):** `ForensicAnalyzer::analyze_instance` runs on `minimal_instance` and now exports `greedy_feasible`, `greedy_items_selected`, `oracle_items_selected`, `oracle_confidence`, `verification_status`, `greedy_solution`, and `optimal_solution`, persisted in `forensic_reports` (`ForensicReportDTO`), prioritized by `ChatContextBuilder` / `TemplateProvider`, and unified via `witnessResolution.ts` in React (`Overview`, `Counterexample`, `Forensics`, and `/visualizer`). When `reduction_steps > 0`, unminimized `search_result.best_greedy` / `best_oracle` no longer leak onto minimized views or explanations.
6. **AI Explanation Off by Default:** `greedybreaker.chat.enabled=false` by default. `GET /api/v1/experiments/{id}/explanation` serves deterministic `TemplateProvider` summaries. Live external Gemini API endpoints were **never** called in verification (`GeminiProvider` tested solely via HTTP mocks).

---

## 6. Verified Test Suite & Container Readiness Summary

Executed live on `2026-12-01` **after final code edits** via `scripts/test-linux.ps1` and rebuilt Docker Compose (`./start.sh` / `./stop.sh`):

| Verification Layer | Command / Tool | Latest Post-Edit Result | Elapsed Time / Details | Prior Stale Counts Found in Older Docs |
| :--- | :--- | :--- | :--- | :--- |
| **C++ Engine Tests** | `ctest --output-on-failure` | **`86 / 86 passed`** (`0 failed`) | `4.90 sec` (`84` original + `+2` forensic tests & expanded minimized assertion) | `VIVA_GUIDE.md` L3: `82`; `PAPER_FACTS.md` / `db2a656`: `84` |
| **Backend Tests** | `./mvnw -B test` | **`60 / 60 passed`** (`0 failed, 0 errors, 0 skipped`) | `17.796 s` (`57` original + `+3` minimized forensics unit/E2E tests) | `VIVA_GUIDE.md` L3: `53`; `db2a656`: `57` |
| **Frontend Lint** | `oxlint` | **`0 warnings, 0 errors`** | `225 ms` across `44` files (`116` rules, `18` threads) | `PAPER_FACTS.md`: `36` files; pre-fix `/visualizer`: `43` |
| **Frontend Unit/UI Tests** | `vitest --run` | **`9 / 9 files, 34 / 34 tests passed`** | `2.29 s` (`28` `db2a656` + `4` visualizer + `+2` minimized witness tests) | `VIVA_GUIDE.md`: `26`; `db2a656`: `28`; pre-fix: `32` |
| **Frontend Prod Build** | `tsc -b && vite build` | **`0 errors`** | `484 ms`, `54` modules, `494.12 kB` JS (`gzip: 139.56 kB`), `35.65 kB` CSS | `db2a656`: `47` mod / `424.56 kB` |
| **Live Docker Stack** | `./start.sh` (rebuilt `--build`) → `./stop.sh` | **Healthy non-root container** | `580 MB` image, `/api/v1/health` `200`, `/visualizer` `200`, post-fix `[2,7]@8` & Knapsack `12345` `/counterexamples` + `/forensics` + `/explanation` + `/reproduce` verified cleanly | `start.sh` / `stop.sh` clean lifecycle |

**Total Automated Suite Passing (`2026-12-01`):** **`180 / 180` checks** (`86` C++ + `60` Spring Boot + `34` Frontend).
