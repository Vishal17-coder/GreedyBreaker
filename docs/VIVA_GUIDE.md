# GreedyBreaker Viva & Demo Guide

> Living guide updated alongside every green tier on branch `extraordinary-v3`.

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
