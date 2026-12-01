# GreedyBreaker — Reproducible Experiment Log (`PAPER_EXPERIMENTS`)

> **Execution Provenance:** All experiments below were executed live on `2026-12-01` inside Linux Docker containers (`greedybreaker/engine-dev:local` Debian 13 `trixie`, `g++ 14.4.0`, `C++20 -O3 -DNDEBUG`, WSL2 kernel `6.6.114.1-microsoft-standard-WSL2`, `Intel(R) Core(TM) Ultra 5 125H`) invoking `/workspace/engine/build-linux/bin/greedybreaker_cli` **after** the Task 1 minimized-forensic fixes, plus live verification against the rebuilt Docker Compose container (`greedybreaker-greedybreaker:latest`, `uid=1001`, `localhost:8080`). Compatible vs. historical configuration runs are explicitly separated (`Task 6`). No numbers are fabricated or extrapolated.

---

## 1. End-to-End Counterexample Discovery, Minimization & Forensics

### 1.1 Guided Discovery (`mode = ANY`, `strategy = GUIDED`, `seed = 42`, `max_candidates = 100`)

All `7` problem families yield a 1-minimal verified counterexample witness on the first `1–2` evaluations (`1.289–1.707 ms` internal C++ elapsed):

| Family | Strategy / Oracle | Evals / Space | Pre-Min Gap (`best`) | Post-Min Greedy vs Opt (`Forensics`) | Red. Steps | Post-Fix Div Step & Critical Greedy Action |
| :--- | :--- | :---: | :---: | :---: | :---: | :--- |
| `coin_change` | `largest_denomination_first` / `dp_exact` | `2 / 40,689` | `1.0` | `3.0` vs `2.0` (`gap = 1.0`) | `0` | `0`: `Selected coin 4` |
| `knapsack_01` | `value_density_descending` / `dp_exact` | `1 / 10^12` | `16.0` | `33.0` vs `50.0` (`gap = 17.0`) | `6` | `0`: `Selected Item 1 (v=33.000000, w=5.000000)` |
| `fractional_knapsack` | `min_weight_first` / `continuous_lp_exact` | `1 / 10^12` | `0.5` | `9.8` vs `10.0` (`gap = 0.2`) | `19` | `0`: `Selected 20.000000% of Item 2` |
| `activity_selection` | `shortest_interval` / `dp_exact` | `2 / 10^12` | `1.0` | `2.0` vs `3.0` (`gap = 1.0`) | `4` | `0`: `Scheduled Activity 5 [8, 9]` |
| `huffman_coding` | `shannon_fano` / `subset_dp_exact` | `1 / 4,868,786,203` | `2.0` | `230.0` vs `228.0` (`gap = 2.0`) | `0` | `0`: `Split at index 1` |
| `set_cover` | `max_newly_covered` / `subset_dp_exact` | `1 / 22,214,613,200` | `1.0` | `3.0` vs `2.0` (`gap = 1.0`) | `0` | `0`: `Selected Subset 3 (+4 covered)` |
| `bin_packing` | `first_fit_decreasing` / `held_karp_exact` | `1 / 1,950,000` | `1.0` | `3.0` vs `2.0` (`gap = 1.0`) | `0` | `5`: `Placed Item 6 (size=2) -> Bin 3` |

*(Notice how for `knapsack_01` (`6` reductions) and `fractional_knapsack` (`19` reductions), `best_verification.worst_gap` (`16.0` / `0.5`) differs from the minimized witness gap (`17.0` / `0.2`), confirming why binding minimized forensics across C++, Java, and React is essential.)*

### 1.2 Randomized `WORST` Sweeps (`N = 200` Candidates, `seed = 42`) & Optimal Controls

| Family & Strategy | Failure Rate (`cx / 200`) | Worst Abs Gap | Avg Gap (on Failures) | Engine Elapsed (ms) | Red. Steps | Post-Fix Div Action (`Forensics`) |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| `coin_change` (`largest_denomination_first`, `denom [1,20]`) | `70 / 200` (`35.0%`) | `null` (`+inf`) | `null` | `1.876` | `11` | `Selected coin 9` (`fr_g=null`, `fr_o=5.0`) |
| `knapsack_01` (`value_density_descending`) | `52 / 200` (`26.0%`) | `34.0` | `8.827` | `2.906` | `5` | `Selected Item 1 (v=13, w=3)` (`55.0` vs `89.0`) |
| `knapsack_01` (`density_or_best_item`) | `45 / 200` (`22.5%`) | `34.0` | `9.178` | `4.590` | `5` | `Selected Item 1 (v=13, w=3)` (`55.0` vs `89.0`) |
| `fractional_knapsack` (`max_value_first`) | `121 / 200` (`60.5%`) | `99.75` | `15.471` | `3.054` | `20` | `Selected 13.333333% of Item 8` (`4.0` vs `29.0`) |
| `activity_selection` (`shortest_interval`) | `162 / 200` (`81.0%`) | `5.0` | `1.630` | `2.373` | `7` | `Scheduled Activity 6 [21, 23]` (`1.0` vs `2.0`) |
| `activity_selection` (`earliest_start_time`) | `41 / 200` (`20.5%`) | `3.0` | `1.171` | `2.577` | `5` | `Scheduled Activity 5 [19, 29]` (`1.0` vs `2.0`) |
| `huffman_coding` (`shannon_fano`) | `27 / 200` (`13.5%`) | `28.0` | `7.185` | `3.211` | `0` | `Split at index 2` (`1322.0` vs `1294.0`) |
| `set_cover` (`max_newly_covered`) | `14 / 200` (`7.0%`) | `1.0` | `1.000` | `2.267` | `4` | `Selected Subset 2 (+5 covered)` (`4.0` vs `3.0`) |
| `bin_packing` (`first_fit_decreasing`) | `3 / 200` (`1.5%`) | `1.0` | `1.000` | `6.062` | `0` | `Placed Item 4 (size=2) -> Bin 4` (`4.0` vs `3.0`) |
| `bin_packing` (`next_fit` online) | `93 / 200` (`46.5%`) | `2.0` | `1.032` | `6.103` | `5` | `Placed Item 9 (size=8) -> Bin 3` (`3.0` vs `2.0`) |
| **Control:** `fractional_knapsack` (`value_density_descending`) | **`0 / 200`** (`0.0%`) | `0.0` | `0.0` | `3.269` | — | `status = NO_COUNTEREXAMPLE` |
| **Control:** `activity_selection` (`earliest_finish_time`) | **`0 / 200`** (`0.0%`) | `0.0` | `0.0` | `2.552` | — | `status = NO_COUNTEREXAMPLE` |
| **Control:** `huffman_coding` (`standard_huffman`) | **`0 / 200`** (`0.0%`) | `0.0` | `0.0` | `4.184` | — | `status = NO_COUNTEREXAMPLE` |

### 1.3 Live End-to-End Minimized Witness Verification (Rebuilt Docker Compose `localhost:8080`, `2026-12-01`)

Verified live via HTTP `POST /api/v1/experiments` -> `run` -> `counterexamples` -> `forensics` -> `explanation` -> `reproduce`:
1. **`coin_change` (`WORST`, `seed=42`, `max_candidates=50`):**
   - Original candidate: `{"denominations":[2,7,8],"target":17}` -> Minimized witness (`5` reduction steps): **`{"denominations":[2,7],"target":8}`**.
   - `/forensics`: `greedy_feasible=false`, `greedy_items_selected=[]`, `oracle_items_selected=[2,2,2,2]`, `optimal_objective=4.0`, `critical_greedy_action="Selected coin 7"`, `optimal_alternative_action="Optimal selection uses coin 2"`, `causal_consequence="Greedily selecting coin 7 trapped the residual target in an unsolvable dead-end, whereas the optimal solution achieved 4 coins."`
   - `/explanation`: Emits `[2, 2, 2, 2]`, `"Selected coin 7"`, `"Optimal selection uses coin 2"`, and **no longer mentions `[2, 7, 8]`**.
   - SHA-256 digests (`reproduce` `is_deterministic_match=true`, `hash_verified=true`):
     - `integrity_hash = 909f1b4625d8bfe2bdafb36783e7f5ce1576165df524c6dc630e3d1512d41138`
     - `result_digest  = 9287eb317010927740d830e8668a361cc3cde10e54bee3518fe396c7d516b15a`
2. **`knapsack_01` (`WORST`, `seed=12345`, `max_candidates=50`, `item_count 4..5`, `W 10..35`):**
   - Minimized across `3` reduction steps (`25.0 vs 49.0` pre-minimization -> **`8.0 vs 49.0`** post-minimization on `capacity=13, items=[(id=1,v=49,w=13),(id=3,v=8,w=2)]`).
   - `/counterexamples`, `/forensics`, and `/explanation` all report identical `greedy_objective=8.0` (`[3]`), `optimal_objective=49.0` (`[1]`), and `divergence_step_index=0` (`Selected Item 3`).

---

## 2. Coin Canonicality, World Currency Audit & Matroid Certification (`2026-12-01`)

### 2.1 Currency Catalog Audit (`data/currencies.json`, CLI `coin_audit`, `max_stats_n = 2000`)

| Code | Verdict | Kozen–Zaks Bound | Amounts Checked | Smallest CX | Failed (`1..2000`) | Avg Extra Coins | CLI Wall (ms) |
| :--- | :--- | ---: | ---: | :---: | ---: | ---: | ---: |
| `USD` | `CANONICAL` | `15,000` | `14,999` | `null` | `0` | `0.0000` | `8.37` |
| `EUR` | `CANONICAL` | `30,000` | `29,999` | `null` | `0` | `0.0000` | `12.59` |
| `INR` | `CANONICAL` | `700` | `699` | `null` | `0` | `0.0000` | `7.02` |
| `GBP` | `CANONICAL` | `7,000` | `6,999` | `null` | `0` | `0.0000` | `14.14` |
| `JPY` | `CANONICAL` | `15,000` | `14,999` | `null` | `0` | `0.0000` | `8.46` |
| `GBP_PRE_1971` | **`NON_CANONICAL`** | `90` | `48` | **`48`** (`[30,12,6]` vs `[24,24]`) | `198` | `0.0990` | `8.22` |
| `SYNTH_134` | **`NON_CANONICAL`** | `7` | `6` | **`6`** (`[4,1,1]` vs `[3,3]`) | `499` | `0.2495` | `31.54` |

- **Monetary Sensitivity Variants:** `USD` without `$2` (`KZ=15,000`), `EUR` with `€500` (`KZ=70,000`), `INR` in `50 paise` integer scaling (`KZ=1,400`), `INR` with withdrawn `₹2000` (`KZ=2,500`), and `JPY` without `¥2,000` (`KZ=15,000`) all certify `CANONICAL` (`0` failures).
- **Single-Coin Repair (`repair_coin`):** `[1,3,4]` -> `added=2` (`1` tested); `GBP_PRE_1971` -> `added=18` (`14` tested); `USD` -> `ALREADY_CANONICAL`; `[1,300,400]` -> `NO_SINGLE_REPAIR_IN_RANGE` (`249` tested).

### 2.2 Edmonds–Rado Matroid Certifier (`certify_matroid`, `seed = 42`)

| Case / Preset | $n$ | $|\mathcal{I}|$ | NE / Her / Ex | Verdict | Trials Matched | Constructive Witness |
| :--- | :---: | :---: | :---: | :--- | :---: | :--- |
| `uniform` ($U_{2,4}$) | `4` | `11` | `true / true / true` | `MATROID` | `25 / 25` | — |
| `partition` | `4` | `9` | `true / true / true` | `MATROID` | `25 / 25` | — |
| `graphic_k4` ($K_4$) | `6` | `38` | `true / true / true` | `MATROID` | `25 / 25` & `200 / 200` | — |
| `path3_matchings` | `3` | `5` | `true / true / false` | `NOT_MATROID` (`EXCHANGE`) | Fails | `A=[1]` (`e2`), `B=[0,2]` (`{e1,e3}`), `w=[2,3,2]`, greedy `3` vs opt `4` |
| Custom Hereditary Fail | `3` | `2` | `true / false / false` | `NOT_MATROID` (`HEREDITARY`) | Fails | `[[],[0,1]]` missing `[1]` |
| Custom Non-Empty Fail | `2` | `1` | `false / false / true` | `NOT_MATROID` (`NON_EMPTY`) | Fails | `[[0]]` omits `[]` |

---

## 3. Bounded ATM Dispensing & Conditional Monte Carlo Denominator Audit (`Task 3`)

### 3.1 Direct Deterministic Cassette Check (`[500, 200, 100]`, Stock `[1, 3, 0]`)
- **Single Target `600`:** `GREEDY_FAILS_OPTIMAL_EXISTS` (greedy takes `500`, stalls on remaining `100` because `u_100 = 0`; binary-split bounded DP dispenses `[0, 3, 0]`, `3` notes).
- **Sweep `100..1100` (step `100`):** `6` `OK`, `4` `BOTH_INFEASIBLE` (`100, 300, 800, 1000`), `1` `GREEDY_FAILS_OPTIMAL_EXISTS` (`600`).

### 3.2 Depletion Model & Exact Denominator Accounting (`1,000` Pooled Trials)
In [`atm_simulator.cpp`](../engine/src/certifiers/atm_simulator.cpp#L300-L340), each trial copies initial stock `[3, 6, 3]` (denominations `[500, 200, 100]`, total initial cash `3,000`), executes `d = 1 + (rng() % 8)` uniformly sampled withdrawals from `{100, 200, ..., 1500}` under greedy dispensing (deducting notes when feasible, leaving stock unchanged otherwise), and evaluates all `15` grid amounts `a in {100..1500}` on the post-depletion stock via exact binary-split bounded DP `t_dp`. Any trial where `t_dp` cannot dispense `a` (`t_dp.min_notes[a] >= kInf`) is excluded (`optimal_feasible_trials` increments **only** when `t_dp` succeeds).
- **Why `600` has `485` eligible trials out of `1,000`:** Across `5` seeds × `200` trials (`[42, 101, 202, 303, 404]`), random sequences of `1..8` withdrawals deplete small/mid notes or total remaining balance such that `515` post-depletion states (`51.50%`) cannot form `600` even optimally, while `485` states (`48.50%`) remain DP-feasible (`seed 42` alone yields `99/200` at `mc_trials=200` and `21/50` at `mc_trials=50`). Among those `485` optimal-feasible states, greedy fails `20` times (**`4.12%`**, 95% Wilson CI **`[2.69%, 6.28%]`**). Notice eligibility declines from `78.70%` (`200`) to `22.70%` (`1500`), while `100` (`74.60%`) sits slightly below `200` (`78.70%`) because the cassette begins with only three `100` notes vs. six `200` notes. Every greedy failure observed across all `15` amounts had `avg_extra_notes = 0.0` because failures on `{500, 200, 100}` are **feasibility traps** (`greedy_feasible = false`), not extra-note suboptimal dispenses.

| Amount | Total Trials | Eligible (`Opt-Feas`) | Excluded (`Opt-Infeas`) | Eligibility % | Greedy Failures | Conditional Fail Rate | 95% Wilson CI | Avg Extra Notes |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | :---: | ---: |
| `100` | `1,000` | `746` | `254` | `74.60%` | `0` | `0.00%` | `[0.00%, 0.51%]` | `0.0` |
| `200` | `1,000` | `787` | `213` | `78.70%` | `0` | `0.00%` | `[0.00%, 0.49%]` | `0.0` |
| `300` | `1,000` | `603` | `397` | `60.30%` | `0` | `0.00%` | `[0.00%, 0.63%]` | `0.0` |
| `400` | `1,000` | `604` | `396` | `60.40%` | `0` | `0.00%` | `[0.00%, 0.63%]` | `0.0` |
| `500` | `1,000` | `509` | `491` | `50.90%` | `0` | `0.00%` | `[0.00%, 0.75%]` | `0.0` |
| **`600`** | `1,000` | **`485`** | **`515`** | **`48.50%`** | **`20`** | **`4.12%`** | **`[2.69%, 6.28%]`** | `0.0` |
| `700` | `1,000` | `427` | `573` | `42.70%` | `0` | `0.00%` | `[0.00%, 0.89%]` | `0.0` |
| **`800`** | `1,000` | `383` | `617` | `38.30%` | **`11`** | **`2.87%`** | **`[1.61%, 5.07%]`** | `0.0` |
| `900` | `1,000` | `353` | `647` | `35.30%` | `0` | `0.00%` | `[0.00%, 1.08%]` | `0.0` |
| **`1000`** | `1,000` | `321` | `679` | `32.10%` | **`3`** | **`0.93%`** | **`[0.32%, 2.71%]`** | `0.0` |
| **`1100`** | `1,000` | `303` | `697` | `30.30%` | **`5`** | **`1.65%`** | **`[0.71%, 3.80%]`** | `0.0` |
| **`1200`** | `1,000` | `272` | `728` | `27.20%` | **`1`** | **`0.37%`** | **`[0.06%, 2.05%]`** | `0.0` |
| **`1300`** | `1,000` | `262` | `738` | `26.20%` | **`3`** | **`1.15%`** | **`[0.39%, 3.31%]`** | `0.0` |
| `1400` | `1,000` | `240` | `760` | `24.00%` | `0` | `0.00%` | `[0.00%, 1.58%]` | `0.0` |
| **`1500`** | `1,000` | `227` | `773` | `22.70%` | **`2`** | **`0.88%`** | **`[0.24%, 3.15%]`** | `0.0` |

---

## 4. Ratio Hunter Empirical Lower Bounds & Exact-Oracle Cross-Check (`Task 4` & `Task 6`)

Independent Python reference solvers (exhaustive $2^N$ Knapsack, unbounded coin DP, $2^N$ interval subset maximum, and Huffman min-heap) matched **`23 / 23`** single-seed runs and **`20 / 20`** multi-seed Knapsack runs (`100%` exact `opt_match == True` and `ratio_match == True`). Below, distinct parameter configurations are strictly separated into three non-mixed tables (`Task 6`).

### 4.1 Uniform Cross-Problem Suite (`n = 5, scale_bound = 100, restarts = 8, steps = 80, seed = 42`)

| Problem & Strategy | Exact Oracle (`C++` = `Py` Exact) | Evals | Worst Greedy | Exact Optimal | Empirical Lower-Bound Ratio | Theoretical Guarantee / Upper Bound |
| :--- | :--- | ---: | ---: | ---: | :---: | :--- |
| `coin_change` / `largest_denomination_first` | `dp_exact` (`2.0`) | `648` | `31.0` | `2.0` | **`15.5000x`** | Unbounded ($+\infty$) if non-canonical |
| `knapsack_01` / `min_weight_first` | `dp_exact` (`196.0`) | `648` | `1.0` | `196.0` | **`196.0000x`** | Unbounded ($\Omega(\mathrm{OPT})$) |
| `knapsack_01` / `value_density_descending` | `dp_exact` (`170.0`) | `648` | `26.0` | `170.0` | **`6.5385x`** | Unbounded as density ratios diverge |
| `knapsack_01` / `density_or_best_item` | `dp_exact` (`328.0`) | `648` | `188.0` | `328.0` | `1.7447x` | **Proven $\mathrm{OPT} \le 2G$** (`1/2`-approx) |
| `activity_selection` / `shortest_interval` | `dp_exact` (`5.0`) | `648` | `1.0` | `5.0` | **`5.0000x`** | Unbounded under single monotonic cursor |
| `activity_selection` / `earliest_start_time` | `dp_exact` (`4.0`) | `648` | `1.0` | `4.0` | **`4.0000x`** | Unbounded under single monotonic cursor |
| `activity_selection` / `earliest_finish_time` | `dp_exact` (`3.0`) | `648` | `3.0` | `3.0` | **`1.0000x`** | **Proven Exact Optimal** ($1.0\times$) |
| `huffman_coding` / `shannon_fano` | `subset_dp_exact` (`402.0`) | `328`* | `403.0` | `402.0` | **`1.0025x`** | Suboptimal ($\le H+2$ avg code length) |
| `huffman_coding` / `standard_huffman` | `subset_dp_exact` (`488.0`) | `328`* | `488.0` | `488.0` | **`1.0000x`** | **Proven Exact Optimal** ($1.0\times$) |

*(\*Note: `labs.cpp` caps `steps_per_restart` for `huffman_coding` at `40`, giving `8 * 41 = 328` evals. Larger `n=7, scale=100, restarts=8, steps=40` increases `shannon_fano` observed ratio to `1.0223x` = `1238` vs `1211` while `standard_huffman` stays `1.0000x` = `769` vs `769`.)*

### 4.2 Exact Reproduction of Historical [`PAPER_FACTS.md`](PAPER_FACTS.md) Section `(h)` Configs (`seed = 42`)

*(Never mix these rows silently with Table 4.1; `PAPER_FACTS.md` mislabeled header parameters while these per-row tuples reproduce its exact numbers.)*

| Problem & Strategy | Exact Config (`n, sb, rst, stp, seed`) | Evals | Greedy vs Optimal | Observed Ratio | Match `PAPER_FACTS.md (h)`? |
| :--- | :--- | ---: | :---: | :---: | :--- |
| `knapsack_01` / `value_density_descending` | `(4, 80, 6, 60, 42)` | `366` | `11.0` vs `105.0` | **`9.5455x`** | **Exact match** (`4, 40` gives `5.5714x`) |
| `knapsack_01` / `density_or_best_item` | `(4, 40, 6, 60, 42)` | `366` | `69.0` vs `119.0` | `1.7246x` | **Bounded `<= 2.0x`** (`4, 80` gives `1.5000x`) |
| `coin_change` / `largest_denomination_first` | `(4, 60, 5, 50, 42)` | `255` | `17.0` vs `3.0` | **`5.6667x`** | **Exact match** |
| `activity_selection` / `shortest_interval` | `(5, 40, 5, 40, 42)` | `205` | `1.0` vs `4.0` | **`4.0000x`** | **Exact match** |
| `activity_selection` / `earliest_start_time` | `(5, 40, 5, 40, 42)` | `205` | `1.0` vs `3.0` | **`3.0000x`** | **Exact match** |
| `activity_selection` / `earliest_finish_time` | `(5, 40, 5, 40, 42)` | `205` | `4.0` vs `4.0` | **`1.0000x`** | **Exact match** |
| `huffman_coding` / `shannon_fano` | `(5, 60, 4, 20, 42)` | `84` | `314.0` vs `314.0` | `1.0000x` | Needs `n=7` or `scale=100` to trigger `> 1.0x` |

### 4.3 Multi-Seed Knapsack Sweep (`n = 6, scale_bound = 120, restarts = 8, steps = 80, seeds = 1..10`)
- `value_density_descending` (`2^6` exact DP cross-checked `10/10`): `[1.8980, 6.6538, 3.0779, 13.2308, 3.1857, 4.0000, 3.5000, 5.8718, 5.5814, 4.2105]` (**min `1.8980x`, max `13.2308x`**).
- `density_or_best_item` (`2^6` exact DP cross-checked `10/10`): `[1.8872, 1.5210, 1.6474, 1.6695, 1.8604, 1.6623, 1.8361, 1.8944, 1.9713, 1.8201]` (**min `1.5210x`, max `1.9713x`**, strictly $\le 2.0\times$ across all 10 seeds).

---

## 5. Complexity Lab Scaling Benchmarks (`complexity_lab`, `seed = 42`, Post-Edit Live Session)

### 5.1 Default Ladders (`warmup = 3, repeats = 7`) vs. Historical `PAPER_FACTS.md (i)` Session

| Problem (Rule vs Oracle) | Live G Slope ($R^2$) | Live O Slope ($R^2$) | Hist. [`PAPER_FACTS.md`](PAPER_FACTS.md) Slope ($R^2$) | Config Digest | Live Median (`IQR`) Range (`us`) |
| :--- | :---: | :---: | :---: | :--- | :--- |
| `coin_change` ($T=\max(60, 25N)$) | `1.0362` (`0.8953`) | `1.4604` (`0.9912`) | G:`0.9862` (`0.8064`) / O:`1.4157` (`0.9705`) | `46a0649d` | `N=4..20`: G `3.36(0.05)..22.58(2.82)`, O `0.78(0.01)..8.55(1.96)` |
| `knapsack_01` ($W=12N$) | `0.9766` (`0.9995`) | `1.6911` (`0.9944`) | G:`1.0084` (`0.9894`) / O:`1.6792` (`0.9982`) | `b87981a5` | `N=8..256`: G `7.76(0.07)..236.87(1.92)`, O `0.85(0.00)..281.35(19.54)` |
| `activity_selection` (`EFT` vs DP) | `0.9236` (`0.9887`) | `1.0016` (`0.9309`) | G:`0.8783` (`0.9901`) / O:`0.9686` (`0.9725`) | `692a43b7` | `N=16..512`: G `9.78(1.77)..236.32(36.41)`, O `0.51(0.07)..17.35(5.21)` |
| `fractional_knapsack` ($W=10N$) | `1.0258` (`0.9971`) | `1.0322` (`0.9714`) | G:`1.0175` (`0.9982`) / O:`1.0926` (`0.9625`) | `887c9a85` | `N=16..512`: G `12.58(0.28)..428.79(70.62)`, O `5.38(0.45)..188.00(4.71)` |
| `huffman_coding` ($N \le 12$, $O(3^N)$) | `1.1424` (`0.9947`) | `7.0489` (`0.9447`) | G:`1.1786` (`0.9872`) / O:`7.0575` (`0.9478`) | `67138130` | `N=4..12`: G `0.81(0.01)..2.89(0.08)`, O `0.19(0.00)..438.81(4.86)` |

- **Extended Scaling (`repeats = 15`):** `knapsack_01` (`warmup=5, repeats=15`, digest `2794b1f7`): G `0.9764 (R^2=0.9994)`, O `1.6976 (R^2=0.9934)`; `activity_selection` (`N=16..1024`, `warmup=3, repeats=15`, digest `34b235e8`): G `0.9666`, O `1.1565`; `fractional_knapsack` (`N=16..1024`, digest `ca169773`): G `1.0330`, O `1.0921`.
- **Reliability & Timeout Guards:** 2-point `knapsack_01` (`[16, 32]`, digest `c1eac837`) flags `regression_reliable = false` despite `R^2 = 1.0000`; `huffman_coding` with `timeout_ms = 1` exits cleanly with code `1`.

---

## 6. Coverage Semantics Verification (`2026-12-01`)

| Case | Space / Eval | Coverage | Ratio | Status Summary |
| :--- | :---: | :--- | :---: | :--- |
| `coin_change` `EXHAUSTIVE`, cap `10` | `10 / 40` | `PARTIAL` | `0.2500` | Capped safely (`1` cx, `SEARCH_INCOMPLETE`) |
| `coin_change` `EXHAUSTIVE`, cap `100` | `40 / 40` | **`EXHAUSTIVE`** | `1.0000` | Full completion (`5` cx) |
| `coin_change` `max_time_ms = 0` | `0 / 40` | `PARTIAL` | `0.0000` | Immediate timeout stop |
| `set_cover` `U in [11, 12]`, `EXHAUSTIVE` | `0 / 108,039,327` | `PARTIAL` | `0.0000` | Honest truncation avoiding $2^U$ explosion |
| `bin_packing` `N=2, C=3`, `EXHAUSTIVE` | `9 / 9` | **`EXHAUSTIVE`** | `1.0000` | Complete tiny-space verification (`0` cx) |
