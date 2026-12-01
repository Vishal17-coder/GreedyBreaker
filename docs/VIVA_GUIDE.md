# GreedyBreaker — Viva & Demo Guide

> **Grounded Strictly in Verified Features:** Every route, command, dataset, and test count below matches the verified `extraordinary-v3` codebase and Linux Docker test results (`82` engine, `53` backend, `26` frontend).

---

## 1. Pre-Demo Checklist (Demo Day)

1. Confirm Docker Desktop / daemon is running cleanly.
2. Start full stack from repo root with:
   ```bash
   ./start.sh        # Linux / macOS (use 'bash start.sh' on Windows Git Bash / WSL)
   ```
   *(Flags: `--no-build` reuses existing image, `--open` launches browser; stop with `./stop.sh`, or `./stop.sh --purge --yes` to delete the persistent DB volume.)*
   Wait for `/api/v1/health` (`{"status":"UP","engine":"UP","database":"UP"}`). AI chat remains **off by default** (`GREEDYBREAKER_CHAT_ENABLED=false`) — zero API keys or external network calls needed.
3. Open `http://localhost:8080` in Chrome/Edge (note: pre-verify persistent H2 volume `greedybreaker_db` if resetting state via `docker compose down -v`).
4. Keep `scripts/test-linux.ps1` / `scripts/test-linux.sh` ready as offline proof of the 161 automated checks (`82 + 53 + 26`).

---

## 2. 5-Minute Live Viva Demo Script

- **0:00–0:45 — Overview & Live Health (`/`):**
  - Open `/` (`HomePage.tsx`) showing live telemetry across **7 Problem Families**, H2-backed experiments, and SHA-256 deterministic audit trail. Mention `/api/v1/health` verifies both the compiled C++20 `greedybreaker_cli` binary and database connectivity live.
- **0:45–1:45 — End-to-End Discovery, Minimization & Forensics (`/experiments/new` -> `/experiments/:id`):**
  - Click **Launch Counterexample Search**, choose `bin_packing` (or `coin_change`), select `first_fit_decreasing`, `held_karp_exact`, strategy `GUIDED`.
  - Submit and run -> inspect **Minimal Witness** (`[5, 4, 4, 3, 2, 2]` @ `C=10`: greedy `3` bins vs DP `2` bins), step through the divergence trace using **`ReplayPlayer`**, check **Always-On Deterministic Explanation**, and click **Export Minimal Witness** -> switch between `JSON`, `LaTeX`, and `GoogleTest Regression` (`Tier 7`).
  - Click **Reproduce** -> confirm identical SHA-256 `integrity_hash` and `result_digest`.
- **1:45–2:45 — Theory Certifiers (`/certifier`):**
  - **Coin Certifier:** Certify `{1, 5, 10, 25}` -> `CANONICAL` via full Kozen-Zaks bound `< 35`. Switch to `{1, 3, 4}` -> `NON_CANONICAL` with counterexample `6` (`4+1+1` vs `3+3`).
  - **Matroid Certifier:** Run `3-Edge Path Matchings` -> fails Exchange Axiom (`A={e2}`, `B={e1,e3}`), constructs witness weights `[k+1, k+2, k+1]` forcing greedy `3` vs optimal `4`, alongside 25 random trials and `Graphic Matroid K4` (`MATROID`, `100%` trial agreement).
- **2:45–3:45 — Cash Machine & World Currency Lab (`/cash-machine`):**
  - **World Currencies:** Inspect live Kozen-Zaks audit of `USD`, `EUR`, `INR`, `GBP`, `JPY` (`CANONICAL`), historical `GBP_PRE_1971` (`NON_CANONICAL` at `48d`), and `SYNTH_134` — pointing out explicit central-bank/mint `source_name`, `reference_url`, `verification_date` (`2026-11-30`), and `exclusions`. Click **Repair System** on `{1,3,4}` -> adds `+2` yielding `{1,2,3,4}` (`CANONICAL`).
  - **ATM Simulator:** Click `Preset: 500×1, 200×3, 100×0 @ 600` -> shows `GREEDY_FAILS_OPTIMAL_EXISTS` (greedy takes `500` and stalls on `100`; bounded binary-split DP dispenses `3×200`), interactive trace replay, and seeded Monte Carlo customer-depletion chart.
- **3:45–4:30 — Ratio Hunter, Complexity Lab & Failure Atlas (`/labs`, `/atlas`):**
  - On `/labs`, click **Compare Density vs 1/2-Approx (Knapsack)**: plain `value_density_descending` ratio climbs large while `density_or_best_item` never exceeds the `2.0x` ceiling line. Switch to **Empirical Complexity Lab** and run `knapsack_01` to inspect median/IQR log-log OLS slopes + caveats.
  - Open `/atlas` (`FailureAtlasPage.tsx`), filter by family or click **Launch Guided Search** permalink.
- **4:30–5:00 — Honest Scope & Reproducibility Recap:**
  - Summarize honest deviations (`docs/DEVIATIONS.md`): finite DP bounds (`N <= 16` Bin Packing, `U <= 20` Set Cover, `N <= 14` Huffman, `N <= 12` Matroid), `O(n^3)` Pearson coin certifier deferred, AI chat off by default (`greedybreaker.chat.enabled=false`) with `<<<STORED_ENGINE_DATA>>>` isolation.

---

## 3. 25 Anticipated Viva / Examiner Questions & Answers

1. **Q: Does any exact oracle ever call or share code with the greedy heuristic it checks?**
   **A:** No. Each family in `engine/src/problems/*.cpp` implements an independent exact solver: Coin Change uses DP/BFS (`dp_exact`, `bfs_exact`), 0/1 Knapsack uses scaled 2D DP / $2^N$ search, Activity Selection uses weighted predecessor DP, Fractional Knapsack uses linear-time weighted-median Lagrangian + LP duality, Huffman uses $O(3^N)$ bitmask subset DP (`subset_dp_exact`), Set Cover uses $O(M \cdot 2^U)$ bitmask BFS, and Bin Packing uses $O(N \cdot 2^N)$ Subset DP (`held_karp_exact`). Wait-free fallback past exact caps marks `OracleConfidence::APPROXIMATION`, never `EXACT`, so `VerificationResult` never falsely certifies a counterexample.

2. **Q: How is `EXHAUSTIVE` coverage guaranteed not to mislead when `max_candidates` or `max_time_ms` stops a search?**
   **A:** In `engine/src/search/search_engine.cpp`, `coverage` is computed strictly after search completion: `EXHAUSTIVE` is emitted **only** when `state.exhausted_space && !time_limit_hit && !candidate_limit_hit && !early_stopped_any`, giving exact `coverage_ratio = 1.0`. An `EXHAUSTIVE` run that hits a cap or early-stops on `ANY` reports `PARTIAL`, and `RANDOMIZED`/`GUIDED`/`HYBRID` report `SAMPLED` (preserving `RANDOMIZED_SAMPLE` solely as a deprecated read alias in `SearchCoverage.java`).

3. **Q: How do you test Fractional Knapsack when greedy density descending is provably optimal?**
   **A:** `FractionalKnapsackProblem::solve_exact_lp` (`fractional_knapsack.cpp`) computes the exact Lagrangian multiplier $\lambda$ via $O(N)$ weighted median without sorting all items, proving LP strong duality. Breaking heuristics (`max_value_first`, `min_weight_first`) fail against this LP oracle, whereas `value_density_descending` acts as a regression check that zero false counterexamples are reported.

4. **Q: Why does Huffman Coding cap `subset_dp_exact` at $N \le 14$ and Complexity Lab at $N \le 12$?**
   **A:** Optimal prefix tree construction without Huffman's merge rule is verified independently by enumerating binary tree splits over subsets: $\sum \binom{N}{k} 2^k = O(3^N)$ (`huffman_coding.cpp`). At $N=14$, $3^{14} \approx 4.78\text{M}$ states; beyond $N=14$, exact mode marks `APPROXIMATION`. Complexity Lab caps interactive browser ladders at $N \le 12$ ($5.3 \times 10^5$ ops) so HTTP latency stays crisp.

5. **Q: Explain Kozen-Zaks canonicality certification in `coin_certifier.cpp`. Can checking up to $c_{n-1} + c_n - 1$ really certify *all* positive integers?**
   **A:** Yes. By Kozen & Zaks (1994), if a denomination set $1 = c_1 < \dots < c_n$ fails greedy optimality on any positive integer, the *smallest* counterexample $x^*$ satisfies $c_3 + 1 < x^* < c_{n-1} + c_n$. Exhaustively comparing greedy coins vs exact unbounded DP across $[1, c_{n-1} + c_n - 1]$ is mathematically both necessary and sufficient for global canonicality. We cross-checked 20,000 randomized coin sets up to $2(c_{n-1} + c_n)$ in `test_certifiers.cpp`.

6. **Q: Why isn't Pearson's $O(n^3)$ coin canonicality algorithm implemented instead?**
   **A:** Documented in `docs/DEVIATIONS.md`: for `kMaxCoinDenomination <= 50,000` (covering real fiat minor units like EUR `20000`), $c_{n-1} + c_n < 100,000$ executes exact DP in under 1 ms in C++, giving complete witness diagnostics (`smallest_counterexample`, coin arrays) directly. Very large arbitrary integers ($c_n > 50,000$) remain outside engine validation bounds.

7. **Q: How does `MatroidCertifier` prove a system is NOT a matroid beyond just printing "false"?**
   **A:** `matroid_certifier.cpp` checks Non-Empty ($\emptyset \in \mathcal{I}$), Hereditary closure over $2^E$ ($n \le 12$), and all independent pairs $(A, B)$ with $|A| < |B|$. Upon an Exchange failure, it computes weights $w(e) = |A|+2$ on $A$ and $|A|+1$ on $B \setminus A$ ($0$ elsewhere), executes greedy selection and optimal subset scan on those weights, and returns the concrete failing gap plus 25 seeded random weight trials (`test_certifiers.cpp`).

8. **Q: Why does a canonical currency like INR or EUR still fail inside a physical ATM (`AtmAndCurrencyController` / `atm_simulator.cpp`)?**
   **A:** Canonicality assumes **infinite coin/note supply**. Real ATMs have finite cassettes (`counts`). Once small cassettes run out—e.g. `500×1, 200×3, 100×0` for target `600`—greedy commits to `500`, leaving an unpayable residue `100` (`GREEDY_FAILS_OPTIMAL_EXISTS`), while exact bounded binary-split DP dispenses `3 × 200`.

9. **Q: How does bounded ATM exact DP stay fast?**
   **A:** `solve_bounded_atm_dp_all` (`atm_simulator.cpp`) applies binary-splitting (`1, 2, 4, ...` note bundles up to stock `counts[i]`) reducing $\sum u_i$ items to $\sum \lceil \log_2 u_i \rceil$ 0/1 bundles, solving all grid amounts up to `max_amount <= 50,000` in a single pass.

10. **Q: How are the entries in `data/currencies.json` verified against central banks and mints?**
    **A:** All 7 entries were audited (`2026-11-30`) against Federal Reserve / US Currency / US Mint, ECB, RBI, Bank of England / Royal Mint, Bank of Japan / Japan Mint, Royal Mint Museum + Pearson (2005), and Kozen & Zaks (1994), carrying explicit `source_name`, `reference_url`, `verification_date`, `exclusions`, and `needs_verification: false`. Subtle nuances—such as INR `50 paise` legal-tender status (up to `₹10`, `0.50 INR` integer scaling also verified `CANONICAL`), RBI's `₹2000` withdrawal (May 2023), US penny circulating-strike cessation (Nov 2025, `1c` still legal tender) + `$2` note, ECB `€500` cessation (April 2019), BOJ `¥2,000` note, and pre-1971 `1/4d`/`1/2d` exclusions—are documented directly in `exclusions`.

11. **Q: How does `repair_coin_system` work and when can it return `NO_SINGLE_REPAIR_IN_RANGE`?**
    **A:** `repair_coin_system` tests candidate integer additions $d \in [2, \min(c_{n-1}+c_n, 250)]$ and returns the smallest $d$ for which `certify_coin_system` passes Kozen-Zaks (`{1,3,4}` -> `+2` -> `{1,2,3,4}`). Systems needing multiple new denominations or additions $> 250$ explicitly report `NO_SINGLE_REPAIR_IN_RANGE`.

12. **Q: How does the `density_or_best_item` 1/2-approximation fix 0/1 Knapsack without dynamic programming?**
    **A:** In `knapsack_01.cpp`, `density_or_best_item` takes the maximum of `value_density_descending` and the best feasible single item $i$ ($w_i \le W$). Since continuous LP OPT equals fractional prefix + at most one split item, either the prefix or that split item (alone!) captures $\ge OPT / 2$. Verified across 1,000 random stress cases and `ratio_hunt` (`<= 2.0x` ceiling).

13. **Q: Does `ratio_hunt` prove the worst-case approximation ratio?**
    **A:** No—it computes an empirical **lower bound** via seeded random-restart hill-climbing (`labs.cpp`). UI and JSON both display explicit disclaimers (`"Empirical seeded hill-climbing lower bound on worst-case ratio; NOT a formal mathematical proof."`).

14. **Q: Why use batching + median + IQR + caveats in `ComplexityLab` instead of raw single-run timers?**
    **A:** Sub-microsecond greedy runs at small $N$ collide with OS timer granularity and scheduler jitter. `measure_timing_samples_ns` (`labs.cpp`) runs configurable `warmup_iterations` (`[0, 20]`, default `3`), batches inner calls (`4–24` greedy / `1–16` oracle) guarded by a volatile anti-optimization sink, computes R-7 interpolated `Q1`, median, `Q3`, and IQR across `repeats` (`[3, 30]`, default `7`) with SplitMix64 per-size deterministic seeding, reports regression validity (`reliable_regression` when `points >= 4` and $R^2 \ge 0.80$), `SHA-256 config_digest`, and environment metadata, while still explicitly warning about container CPU noise, caches, JVM IPC overhead, and coupled parameters ($W = 12N$, $T = \max(60, 25N)$).

15. **Q: How does the Set Cover oracle solve optimally without greedy logic, and how did you verify it?**
    **A:** `SetCoverProblem::solve_exact_dp` (`set_cover.cpp`) runs unweighted BFS over covered universe bitmasks $0 \dots 2^U - 1$ (`U <= 20`). Because every edge adds 1 subset, the first arrival at `(1 << U) - 1` is mathematically guaranteed minimum cardinality. `test_set_cover.cpp` cross-checks `3,500` random instances directly against independent $2^M$ exhaustive enumeration.

16. **Q: Explain the Bin Packing exact DP state `(bins, load)` in `bin_packing.cpp`.**
    **A:** For $N \le 16$, `dp[mask]` stores the lexicographically minimal pair `(bins_used, last_bin_load)` over subset `mask`. Every optimal bin partition can be ordered bin-by-bin as an item permutation, so minimizing `(bins, load)` over single-item transitions strictly finds the minimum number of bins without calling Next-Fit, First-Fit, FFD, or BFD. Cross-checked across `3,500` random cases in `test_bin_packing.cpp`.

17. **Q: Give an exact 6-item Bin Packing counterexample where ALL 4 greedy heuristics fail.**
    **A:** Capacity `C = 10`, items `[5, 4, 4, 3, 2, 2]` (total weight `20`): FFD and BFD sort descending and pack `5+4=9`, `4+3+2=9`, leaving `2` for **3 bins** (FF and NF also use 3 bins), whereas exact packing uses `{5, 3, 2}` and `{4, 4, 2}` in **2 bins** (`BinPackingTest.SixItemCap10BreaksNextFirstFfdAndBfdSimultaneously`).

18. **Q: How does Delta-Debugging Minimization (`minimizer.cpp`) work?**
    **A:** Starting from a verified counterexample, it iteratively tries deleting single coins / knapsack items / activities / Huffman symbols / Set Cover subsets / Bin Packing items (and shrinks `target`/denominations in `coin_change` and `capacity` in `knapsack_01` / integer `fractional_knapsack`) and accepts a reduction only when `core::verify(objective, greedy, oracle).is_counterexample` remains `true` (and feasibility holds), achieving a verified **1-minimal** witness under those reductions.

19. **Q: Why run Forensics *after* Minimization rather than on the initial candidate?**
    **A:** Minimization strips irrelevant decoy items first, so `ForensicAnalyzer::analyze` (`forensics.cpp`) localizes the exact divergence step on the compact minimal witness (`ForensicsTest.ForensicReportMatchesMinimizedInstanceNotUnminimizedCandidate`).

20. **Q: What does the SHA-256 Reproducibility Token verify, and why did you audit it in Phase 0?**
    **A:** Both C++ (`sha256.cpp`, tested against NIST FIPS 180-4 vectors) and Java (`ReproducibilityService.java` via `MessageDigest`) compute deterministic SHA-256 hashes over UTF-8-sorted canonical JSON: `integrity_hash` covers configuration/bounds/seed, and `result_digest` covers evaluation counts/gaps/minimal witness. Calling `ExperimentService` checks both digests on `/run` and `/reproduce` and throws `EngineExecutionException` on mismatch (`ExperimentServiceIntegrityTest`). Note: it is a deterministic content checksum, not a keyed HMAC signature against privileged DB administrators.

21. **Q: How does Java execute the C++ engine safely on Linux and Windows without pipe deadlocks or timeouts?**
    **A:** `EngineProcessSupervisor.java` reads `GREEDYBREAKER_ENGINE_PATH` / `EngineProperties` (OS-aware, no hard-coded `.exe` or paths), writes bounded JSON via stdin, closes stdin cleanly, drains stdout/stderr concurrently, enforces wall-clock timeouts (`Process#waitFor` + `destroyForcibly()`), and maps malformed/error engine outputs to structured API exceptions (`server.error.include-message=never`).

22. **Q: Why does `.github/workflows/ci.yml` exist AND why did `scripts/test-linux.ps1` run everything inside Docker?**
    **A:** Windows Smart App Control blocks unsigned freshly compiled C++ `.exe` and native `.node` binaries on the host workstation. `scripts/Dockerfile.engine-dev` + `scripts/test-linux.ps1` run GCC 14 + CMake + Ninja, Temurin JDK 21 + Maven, and Node 22 inside isolated Linux containers with separate build directories (`engine/build-linux`, `backend/target-linux`). `.github/workflows/ci.yml` mirrors those exact commands for GitHub Actions (authored locally; not yet triggered on GitHub).

23. **Q: How is AI explanation kept safe against prompt injection, key leaks, and hallucinations?**
    **A:** Disabled by default (`greedybreaker.chat.enabled=false`). `ChatContextBuilder` builds `<<<STORED_ENGINE_DATA>>>` strictly from validated stored DB fields—never forwarding free-text `name`/`description` or client prompts into system data. `GEMINI_API_KEY` stays strictly on the backend, rate-limited (10 req/min/IP), only `role: "user"` messages accepted, upstream failures fall back to deterministic `TemplateProvider`, and AI outputs carry **`AI-generated explanation, not a proof`**.

24. **Q: How cleanly can `/api/v1` clients stay backward compatible with old experiments?**
    **A:** Every new route (`/certify/*`, `/currencies/*`, `/atm/audit`, `/labs/*`, `/health`, `/chat/*`, `/explanation`) is purely additive. Engine JSON keeps `"schema_version": "2.0"` while routing legacy omitted `"command"` payloads to `"search"`, and `SearchCoverage` retains `"RANDOMIZED_SAMPLE"` as a backward-compatible read alias mapping cleanly onto `SAMPLED`.

25. **Q: What could not be completed or verified dynamically, and where is it documented?**
    **A:** `docs/DEVIATIONS.md` logs every boundary honestly: Pearson $O(n^3)$ coin test omitted (Kozen-Zaks handles `<= 50,000`), exact DP/BFS size ceilings (`U <= 20`, `N <= 16` Bin Packing, `N <= 14` Huffman, `n <= 12` Matroids), empirical Complexity Lab/Ratio Hunter non-proof disclaimers, `data/currencies.json` central-bank exclusions & scaling scopes, deferred custom Whitelist DSL / Weighted Interval Scheduling & TSP stretch items, and `.github/workflows/ci.yml` pending remote GitHub Actions execution.
