# GreedyBreaker Viva & Demo Guide

> Living guide updated alongside every green tier on branch `extraordinary-v3`.

---

## Demo-Day Checklist (Critical Before Presenting)

1. **Start Docker Desktop first** and wait until the Linux container engine reports ready (`docker info`).
2. **Pre-build the single-container image while online:**
   ```bash
   docker compose build
   ```
   This caches CMake/Ninja/GCC, Maven dependencies, npm packages, and the multi-stage runtime image `greedybreaker-greedybreaker` so demo day works with **zero internet access**.
3. **Test offline before the viva:**
   - Start with `docker compose up -d` (no internet required once built; optional `GEMINI_API_KEY` stays commented out in `docker-compose.yml`).
   - Verify container health becomes `(healthy)`: `docker compose ps` and `curl http://localhost:8080/api/v1/health` (`{"status":"UP","engine":"UP","database":"UP"}`).
   - Open **http://localhost:8080**, verify `/api/v1/problems` loads all problem families, and run a `coin_change` experiment with denominations `[1, 3, 4]` and target `6`.
   - Restart cleanly (`docker compose restart`) and confirm the experiment remains saved in named volume `greedybreaker_db`.

---

## Architecture Quick Reference

- **C++20 Discovery Engine (`engine/`):** Executes search (`EXHAUSTIVE`, `RANDOMIZED`, `GUIDED`, `HYBRID`), independent exact oracles, 1-minimal delta-debugging minimization, forensic divergence tracing, and FIPS 180-4 SHA-256 digests (`engine/src/core/sha256.cpp`).
- **Spring Boot Backend (`backend/`):** Validates bounds (`ExperimentValidator.java`), runs the engine subprocess (`EngineProcessSupervisor.java`), persists runs in H2/JPA, enforces SHA-256 tamper rejection (`ExperimentService.java`, `ReproducibilityService.java`), and serves `/api/v1` plus optional feature-flagged AI explanations (`ChatService.java`).
- **React 19 Workbench (`frontend/`):** Guided experiment creation, counterexample/forensics views, reproducibility digest verification, and deterministic result explanations (`ExplanationPanel.tsx`).

---

## Examiner Questions (Tier 0 Baseline)

1. **How do we know your exact oracles are independent from the greedy strategies they test?**
   Each family solves the instance independently without invoking or branching to greedy code: Coin Change uses $O(KT)$ unbounded DP and BFS (`engine/src/problems/coin_change.cpp`), 0/1 Knapsack uses integer/scaled exact 1D DP or small-$N$ subset enumeration (`engine/src/problems/knapsack_01.cpp`), Activity Selection uses $O(N \log N)$ binary-search interval DP (`engine/src/problems/activity_selection.cpp`), Fractional Knapsack uses $O(N)$ deterministic weighted-median Lagrangian threshold selection + LP dual certificate (`engine/src/problems/fractional_knapsack.cpp`), and Huffman uses $O(3^N)$ subset DP (`engine/src/problems/huffman_coding.cpp`).

2. **Did replacing `2^N` knapsack brute-force with scaled DP slow down normal integer searches?**
   No. Measuring `greedybreaker_cli` on Linux Release (`seed=42`, `max_candidates=5000`) shows `knapsack_01` stayed at parity (`90,284` vs `89,170` inst/s pre-P0.1) and `coin_change` improved (`186,409` vs `150,478` inst/s pre-P0.1), while rational-weight $N=22$ dropped from `4.34` inst/s (`2^22` brute force) to `522,530` inst/s (`docs/PHASE0_REPORT.md`, `docs/PROGRESS.md`).

3. **When does `coverage = EXHAUSTIVE` appear vs `PARTIAL` or `SAMPLED`?**
   `EXHAUSTIVE` is reported only when streaming enumeration finishes the entire bounded parameter space (`coverage_fraction = 1.0`). Stopping early (`ANY` mode counterexample found), hitting `max_candidates` (`SEARCH_INCOMPLETE`), or timing out (`TIMED_OUT`) during `EXHAUSTIVE` discloses `PARTIAL`. Sampling modes (`RANDOMIZED`, `GUIDED`, non-exhausted `HYBRID`) disclose `SAMPLED` (`SearchEngine.cpp`, `SearchEngineTest.CoverageCodePathsCapHitEarlyStopAndTimeout`).

4. **What does GreedyBreaker's reproducibility hashing guarantee, and what does it NOT guarantee?**
   `integrity_hash` (canonical config + seed, excluding transient `experiment_id`) and `result_digest` (metrics + minimal witness) use standard FIPS 180-4 SHA-256 (`ReproducibilityService.java`, `sha256.cpp`) verified against NIST vectors (`""`, `"abc"`). They guarantee deterministic replay consistency and tamper detection (`ExperimentService.runExperiment` rejects tampered engine digests and `/reproduce` rejects tampered stored DB hashes), **not** public-key non-repudiation or HMAC authentication (`docs/DEVIATIONS.md`).

5. **What happens if old database rows or JSON payloads contain the legacy `RANDOMIZED_SAMPLE` coverage label?**
   Both C++ deserialization (`engine/src/search/search_config.cpp`) and Java `SearchCoverage.fromString` (`SearchCoverage.java`, `ResultMappingTest`, `ExperimentEndToEndIntegrationTest`) map `"RANDOMIZED_SAMPLE"` to `SAMPLED` while retaining the deprecated JPA enum value for legacy database rows.

6. **How is the single-container Docker demo packaged and secured (`Dockerfile`, `docker-compose.yml`)?**
   A 4-stage `Dockerfile` builds `greedybreaker_cli` statically against `libstdc++`/`libgcc`, compiles the React bundle with Vite, embeds `dist/` into Spring Boot `classpath:/static/` (served via `SpaWebConfig.java` without shadowing `/api/**`), and runs as non-root `uid=1001` (`greedybreaker`) in `eclipse-temurin:21-jre`. `GET /api/v1/health` (`HealthController.java`) checks both engine binary executability and H2 database connectivity for the container `HEALTHCHECK`, while `greedybreaker_db` persists H2 state across restarts.

7. **How does the Forensic Replay Player work without fabricating step-by-step oracle states?**
   `ReplayPlayer.tsx` scrubs directly through `ForensicReport.greedy_trace.steps` captured by the C++20 engine, highlights `divergence_step_index`, displays `critical_greedy_action`, `optimal_alternative_action`, and `causal_consequence` at that step, and renders final greedy vs exact oracle solutions with an inline SVG objective comparison chart (`ReplayPlayer.tsx`, `workbenchUi.test.tsx`). Light/dark theme state persists safely via `try/catch`-guarded `localStorage` defaulting to `prefers-color-scheme` (`ThemeProvider.tsx`).

8. **Why does checking targets below $c_{n-1} + c_n$ suffice to certify canonical coin systems?**
   By the Kozen-Zaks (1994) theorem, any coin system $1 = c_1 < \dots < c_n$ where greedy fails must have a smallest counterexample strictly below $c_{n-1} + c_n$ (`engine/src/certifiers/coin_certifier.cpp`, `POST /api/v1/certify/coin-system`). We verify every integer $1 \le x < c_{n-1} + c_n$ against exact $O(KT)$ DP and cross-validated the certifier over `20,000` seeded random systems up to twice the bound in `CoinCertifierTest`.

9. **How does the Matroid Certifier construct a guaranteed counterexample weighting when exchange fails?**
   If $(A, B)$ violates exchange ($|A| = k < |B|$ and no $x \in B \setminus A$ preserves independence with $A$), assigning weight $k+2$ to $A$, $k+1$ to $B \setminus A$, and $0$ elsewhere forces descending greedy to lock into $A$ for value $k(k+2)$, whereas $B$ achieves at least $|B|(k+1) \ge (k+1)^2 > k(k+2)$ (`matroid_certifier.cpp`, tested on 3-edge path matchings `3` vs `4`).




## Tier 4 Demo Cue — Real-World Cash Machine & Currency Lab (`/cash-machine`)
- **World Currency Audit (`GET /api/v1/currencies/audit`):** Shows modern `USD`, `EUR`, `INR`, `GBP`, `JPY` proven `CANONICAL` via Kozen-Zaks `< c_{n-1}+c_n`, alongside historical `GBP_PRE_1971` (`{1,3,6,12,24,30,60}` failing at `48`: `30+12+6` vs `24+24`) and synthetic `{1,3,4}` failing at `6`. Every row explicitly surfaces `source` and `needs_verification: true`.
- **Repair Engine (`POST /api/v1/currencies/repair`):** Clicking **Repair System** on `{1,3,4}` synthesizes minimal addition `+2` to produce `{1,2,3,4}` (`CANONICAL`).
- **ATM Cassette Failure (`POST /api/v1/atm/audit`):** Click `Preset: 500×1, 200×3, 100×0 @ 600` to demonstrate `GREEDY_FAILS_OPTIMAL_EXISTS` (greedy takes `500`, gets stuck on `100`; exact binary-split DP dispenses `3×200`) with step replay and seeded Monte Carlo depletion plot.

## Tier 5 Demo Cue — Ratio Hunter & Complexity Lab (`/labs`)
- **Knapsack 1/2-Approx Contrast:** Click **Compare Density vs 1/2-Approx (Knapsack)** to show `value_density_descending` collapsing with large worst ratio (`OPT / Greedy`) while `density_or_best_item` never breaches the `2.0x` dashed ceiling line on the trajectory SVG.
- **Empirical Scaling (`POST /api/v1/labs/complexity`):** Run the benchmark on `knapsack_01` (`N = 8..256`, `W = 12N`) or `fractional_knapsack` (`O(N log N)` greedy vs `O(N)` weighted-median LP) to inspect median/IQR doubling exponents alongside explicit noisy-slope caveats.

## Tier 6 Demo Cue — Set Cover & Bin Packing (`/experiments/new` & `/problems`)
- **Set Cover Trap (`set_cover`):** Launch a `GUIDED` run with `universe_size=[5,7]`, `subset_count=[3,5]` — engine immediately isolates Chvatal's 3-subset counterexample (`{0,2,4}, {1,3,5}, {0,1,2,3}`), where `max_newly_covered` uses 3 subsets vs 2 optimal subsets.
- **Bin Packing FFD/BFD Trap (`bin_packing`):** Launch a `GUIDED` run with `first_fit_decreasing` on `capacity=[9,11]`, `size=[2,6]` — discovers `[5,4,4,3,2,2]` at `C=10` where FFD/BFD/FF/NF all require 3 bins while exact subset DP achieves `{5,3,2} + {4,4,2}` = 2 bins.
