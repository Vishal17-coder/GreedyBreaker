# Known Deviations, Bounds, and Scope Boundaries

This document transparently records every intentional limit, approximation boundary, and platform constraint in **Greedy Breaker** so no label or metric overclaims what the implementation delivers.

---

## 1. Exact Oracle Complexity & Size Ceilings

1. **Huffman Coding (`huffman_coding` — `subset_dp_exact`):**
   - **Algorithm:** Exact minimum-cost binary prefix tree via bitmask subset DP ($O(3^N)$ transitions, $N$ = symbol count).
   - **Bound:** Restricted strictly to $N \le 14$.
   - **Behavior Above Bound:** When $N > 14$, `solve_exact_subset_dp` returns `OracleConfidence::APPROXIMATION` with an explicit status message (`Exceeded N <= 14 limit`). `core::verify()` marks any such comparison as `INCONCLUSIVE_NON_EXACT_ORACLE` and never flags a false counterexample. It **never** silently delegates to `standard_huffman`.

2. **0/1 Knapsack (`knapsack_01` — `dp_exact` and `exhaustive_exact`):**
   - **Scaled Exact DP (`dp_exact`):** Integer and rational weights matching exact common-denominator scales `s in {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 25, 40, 50, 100, 1000, 10000}` within `W_scaled <= 250,000` and `(N + 1) * (W_scaled + 1) <= 5,000,000` DP cells are solved exactly.
   - **Small-$N$ Subset Fallback:** When fractional weights cannot be scaled within the DP budget and $N \le 16$, `dp_exact` falls back to exact subset search ($\le 2^{16} = 65,536$ states). Explicit `exhaustive_exact` is capped at $N \le 20$.
   - **Behavior Above Bound:** For non-scalable weights or huge capacities exceeding the DP budget with $N > 16$, `solve_exact_dp` executes a bounded conservative-rounding DP ($W_{\text{approx}} = 10{,}000$) and honestly returns `OracleConfidence::APPROXIMATION` so no false counterexamples are certified.

3. **Coin Change (`coin_change` — `dp_exact` / `bfs_exact`):**
   - Exact DP covers unbounded target $T$ in $O(K \cdot T)$ where $T \ge 1$ and $K \ge 1$. Unbounded infeasible instances return `optimal_value = +inf` cleanly, and when both greedy and oracle are infeasible, `verify()` sets `is_counterexample = false`.

4. **Fractional Knapsack (`fractional_knapsack` — `continuous_lp_exact`):**
   - Solved independently from `sort`-based greedy via deterministic $O(N)$ linear-time weighted-median Lagrangian threshold selection (`select_kth_by_ratio`), cross-checked via 128-bit exact cross-multiplication (`compare_product_exact`) and LP dual optimality certification ($\lambda^*, \mu_i^*$).

5. **Activity Selection (`activity_selection` — `dp_exact`):**
   - Weighted interval-count DP using sorted finish times and `std::upper_bound` binary-search predecessor computation in $O(N \log N)$ time and $O(N)$ space.

---

## 2. Counterexample Minimization Boundaries

- `CounterexampleMinimizer` (`engine/src/minimization/minimizer.cpp`) performs **iterative single-element deletion** across all 7 problem families (`coin_change` keeping base coin `1` down to $\ge 2$ coins; `knapsack_01` and `fractional_knapsack` down to $\ge 2$ items; `set_cover` down to $\ge 2$ subsets; `activity_selection`, `huffman_coding`, and `bin_packing` down to $\ge 3$ items/symbols) plus **sequential decrement shrinking** on `target`/denominations (`coin_change`) and `capacity` (`knapsack_01`, integer `fractional_knapsack`) while re-verifying oracle divergence at every step.
- **Known Deviation:** Numeric magnitude shrinking of individual item weights/values (`knapsack_01`, `fractional_knapsack`), activity `[start, finish]` timestamps, symbol frequencies (`huffman_coding`), subset elements, and bin item sizes/bin capacity is not implemented; `CounterexampleMinimizer` establishes **1-minimality under these configured reductions** rather than global Kolmogorov minimality over arbitrary parameter scalings, and returns `"UNSUPPORTED"` for unrecognized problems.

---

## 3. Search & Execution Model

- **Empirical Scope:** `NO_COUNTEREXAMPLE` means zero counterexamples were observed within the configured finite parameter bounds and `max_candidates` / `max_time_ms` budgets; it does not prove unbounded optimality unless corroborated by a formal mathematical certificate (addressed in later phases).
- **Search Space Cardinality Estimation:** Analytical space-size estimators cap cleanly at $10^{12}$ to prevent 64-bit unsigned integer overflow; in `SearchEngine`, `coverage_ratio` (`coverage_fraction`) is clamped to `<= 1.0`. Sampling strategies (`RANDOMIZED`, `GUIDED`, `HYBRID` when not exhausting stage 1) always disclose `SAMPLED` even if sample budget exceeds estimated unique space cardinality because random draws sample with replacement.
- **Synchronous Experiment Execution:** Backend `POST /api/v1/experiments/{id}/run` runs synchronously inside the Spring MVC request thread supervised by `EngineProcessSupervisor` with wall-clock timeout enforcement (`max_time_ms + 2000 ms`) and background stdout/stderr draining.

---

## 4. Platform & Security Environment Constraints

- **Windows Smart App Control:** On Windows hosts where Windows Smart App Control (`VerifiedAndReputablePolicyState`) is enforced, unsigned freshly built C++ executables and third-party native Node binaries (`oxlint.win32-x64-msvc.node`) are blocked by OS policy. All official builds, tests, and CI run inside Linux containers (`scripts/test-linux.ps1` / `scripts/test-linux.sh`) or native Linux/macOS/WSL2 toolchains. `engine/scripts/sign_binary.ps1` remains optional and Windows-only.
- **Reproducibility Hashing:** `integrity_hash` and `result_digest` use unkeyed FIPS 180-4 SHA-256 digests over canonical sorted-key JSON for deterministic verification and tamper-evidence within the workbench. They are integrity digests rather than public-key digital signatures or HMACs.

---

## 5. Theory Certifier Scope & Omissions (Tier 3)

- **Pearson $O(n^3)$ Coin Test Omitted:** `certify_coin` implements exact Kozen-Zaks bounded DP verification ($O(K \cdot (c_{n-1}+c_n))$ up to `denominations.size() <= 25` and `max_denomination <= 50,000`), verified up to $2\times$ bound over 20,000 seeded random systems; Pearson's $O(n^3)$ polynomial algorithm was intentionally skipped rather than included without a 100k-system cross-validation run.
- **Matroid Bitmask Size Bound:** `certify_matroid` operates over explicit bitmask independence families up to $n \le 12$ ($2^{12} = 4,096$ subsets).

### Tier 4 Bounds & Disclaimers (Cash Machine & Currency Lab)
- **Single-denomination repair range (`repair_coin`):** Searches integer additions `d in [2, min(c_{n-1} + c_n, 250)]` that yield a Kozen-Zaks-certified canonical set. Multi-coin repairs or values `> 250` return `NO_SINGLE_REPAIR_IN_RANGE`.
- **Bounded ATM Monte Carlo (`atm_audit`):** Simulates 1 to 8 uniform random withdrawals sampled from the configured `[min_amount, max_amount]` step grid rather than empirical bank-withdrawal distributions; exact optimal reference still uses bounded binary-split 0/1 DP for every post-depletion stock vector.
- **Currency dataset provenance:** Every record in `data/currencies.json` was verified on `2026-11-30` against primary central-bank/mint/archival references (`source_name`, `reference_url`, `verification_date`, `exclusions`, and `"needs_verification": false`). Specifically discloses US penny circulating strike cessation (Nov 12, 2025, retaining legal-tender `1c` + `$2` note), EUR `€500` cessation (April 27, 2019, retaining legal tender status separately checked), RBI `50 paise` legal-tender status (`INR` whole-rupee circulating unit vs `0.50 INR` integer scaling `[1, 2, 4, ...]`), BOJ valid `¥2,000` note inclusion, and pre-1971 UK integer-penny scope (`Aug–Dec 1969` / Pearson 2005).

### Tier 5 Methodology Disclaimers (Ratio Hunter & Complexity Lab)
- **Ratio Hunter (`ratio_hunt`):** Seeded hill-climbing searches bounded parameter ranges to construct high-ratio counterexample lower bounds. Observed `worst_ratio` is an empirical lower bound (even for `density_or_best_item`, empirical verification `<= 2.0` illustrates the 1/2-approximation guarantee empirically rather than formally proving it).
- **Complexity Lab (`complexity_lab`):** Configurable `warmup_iterations` (`[0, 20]`, default `3`), `repeats` (`[3, 30]`, default `7`), `timeout_ms` (`[1, 25000]`), strictly ascending custom `sizes` progression (`2..10` points), SplitMix64 per-size deterministic seeding, R-7 interpolated `Q1`/median/`Q3`/IQR statistics, explicit regression reliability checks (`< 4` points or `R^2 < 0.80`), environment/JVM IPC metadata, and canonical SHA-256 `config_digest` are reported explicitly. Container CPU scheduling, cache hierarchy effects, Docker virtualization, JVM IPC overhead, and scaling auxiliary parameters (e.g. `W = 12N` in 0/1 Knapsack DP, `T = max(60, 25N)` in Coin Change) influence observed `log2-log2` OLS slopes; Huffman Coding is capped at `N <= 12` to bound exact $O(3^N)$ subset DP runtime. Measured OLS slopes illustrate finite-$N$ behavior empirically and are never a formal asymptotic Big-O proof.

### Tier 6 Bounds (Set Cover & Bin Packing)
- **Set Cover (`set_cover`):** Exact bitmask shortest-path BFS oracle is exact for universe size `U <= 20` (`<= 1,048,576` masks). Inputs with `U > 20` explicitly return `confidence = APPROXIMATION` rather than silently truncating exact guarantees. Search bounds enforce `U in [2, 20]` and `M in [2, 16]`; streaming `EXHAUSTIVE` mode handles `U <= 10` directly before returning `PARTIAL` on larger universes. `minimize_set_cover` performs iterative 1-minimal removal of redundant subsets while preserving valid `[0, U-1]` indices.
- **Bin Packing (`bin_packing`):** Exact subset DP oracle (`O(N * 2^N)`) is exact for `N <= 16` items; larger item counts return `APPROXIMATION` via FFD fallback.

### Tier 7 Scope & CI Notes
- **GitHub Actions CI (`.github/workflows/ci.yml`):** Authored locally to mirror `scripts/test-linux.sh` (`ubuntu-24.04`, CMake/Ninja/CTest, JDK 21 `./mvnw -B test` with chat disabled, Node 22 `lint`/`test`/`build`), but **not yet executed on GitHub Actions runners** (local branch not pushed).
- **Deferred Stretch Candidates:** Tier 7 priority items 4 and 5 (custom heuristic expression Whitelist DSL and additional Weighted Interval Scheduling / TSP problem families) were deferred to preserve stability and verification time across Tiers 0–7.
