# Algorithmic Theory & Epistemic Verification Reference — GreedyBreaker

This reference documents the mathematical guarantees, exact bounded verification algorithms, proven approximation bounds, and empirical measurement boundaries implemented in GreedyBreaker's C++20 engine (`engine/src/`). Every complexity bound and scope ceiling corresponds directly to the active solver and certifier implementations.

---

## 1. Epistemic Tiers: What Each Verdict Actually Means

GreedyBreaker strictly separates four distinct epistemic categories in both its engine protocols and UI disclosures so empirical search results are never presented as mathematical proofs:

| Epistemic Tier | Definition in GreedyBreaker | Modules / Outputs |
| :--- | :--- | :--- |
| **1. Formal Mathematical Theorems** | Unconditional results holding for all valid inputs matching the theorem hypotheses | Edmonds-Rado Matroid Theorem (`Edmonds 1971; Rado 1957`), Kozen-Zaks Canonical Coin Bound (`Kozen & Zaks 1994`), LP Strong Duality (`fractional_knapsack`), EFT Exchange Proof (`activity_selection`), Huffman Optimality (`huffman_coding`) |
| **2. Exact Bounded Decision / Oracle (`EXACT`)** | Exhaustive verification over the entire theorem-required interval or valid combinatorial space within hard resource caps | `CoinCertifier` ($K \le 25$, $c_K \le 50{,}000$), `MatroidCertifier` ($n \le 12$, $2^n$ subsets), `dp_exact` / `bfs_exact` / `continuous_lp_exact` / `subset_dp_exact` ($N \le 14$ Huffman, $U \le 20$ Set Cover) / `held_karp_exact` ($N \le 16$ Bin Packing) / Knapsack scaled DP (`W_scaled <= 250,000`, `cells <= 5,000,000`), and search `coverage = EXHAUSTIVE` |
| **3. Proven Approximation & Fallback Safeguards (`APPROXIMATION`)** | Known worst-case approximation guarantees, or explicit non-exact oracle fallback when inputs exceed exact DP/BFS ceilings | `knapsack_01::density_or_best_item` ($1/2$-approx), `set_cover::max_newly_covered` ($H_U$-approx), `bin_packing` asymptotic bounds, `shannon_fano` ($< H + 2$), and `OracleConfidence::APPROXIMATION` yielding `INCONCLUSIVE_NON_EXACT_ORACLE` |
| **4. Empirical Observations (`SAMPLED` / `PARTIAL`)** | Finite-budget search outcomes, seeded hill-climbing lower bounds, and container-timed scaling fits | `NO_COUNTEREXAMPLE` under `SAMPLED`/`PARTIAL` search, `RatioHunter` worst-ratio lower bounds, `ComplexityLab` median/IQR log-log OLS slopes, and `atm_audit` Monte Carlo depletion rates |

---

## 2. When Does Greedy Succeed? The Edmonds-Rado Theorem (`matroid_certifier.cpp`)

Let $E$ be a finite ground set ($|E| = n$) and $\mathcal{I} \subseteq 2^E$ a collection of subsets. The pair $(E, \mathcal{I})$ is a **matroid** if:
1. **Non-Empty:** $\emptyset \in \mathcal{I}$.
2. **Hereditary:** $B \in \mathcal{I}$ and $A \subseteq B \implies A \in \mathcal{I}$.
3. **Steinitz Exchange Axiom:** $A, B \in \mathcal{I}$ and $|A| < |B| \implies \exists x \in B \setminus A$ such that $A \cup \{x\} \in \mathcal{I}$.

**Theorem (Rado 1957; Edmonds 1971):** For every non-empty hereditary system $(E, \mathcal{I})$, weight-descending greedy selection yields a maximum-weight independent set for **all** non-negative weight functions $w : E \to \mathbb{R}_{\ge 0}$ if and only if $(E, \mathcal{I})$ satisfies the Exchange Axiom (i.e., is a matroid).

### Constructive Non-Matroid Witness (`matroid_certifier.cpp`)
For explicit bitmask independence systems up to $n \le 12$ ($2^{12} = 4{,}096$ subsets):
- `MatroidCertifier::certify_matroid` checks all three axioms exhaustively over $2^n$.
- When Hereditary fails on $B \in \mathcal{I}, A \subset B, A \notin \mathcal{I}$, $(E, \mathcal{I})$ is immediately rejected as `NOT_MATROID` (`VIOLATED_AXIOM: HEREDITARY`).
- When Non-Empty and Hereditary hold but Exchange fails, the certifier selects a minimal-cardinality failing pair $(A, B) \in \mathcal{I}^2$ minimizing $|A| + |B|$ with $k = |A| < |B|$ and constructs the non-negative weight vector:
  $$w(e) = \begin{cases} k + 2 & \text{if } e \in A, \\ k + 1 & \text{if } e \in B \setminus A, \\ 0 & \text{otherwise.} \end{cases}$$
  Descending greedy must select all $k$ elements of $A$ first (total weight $k(k+2) = k^2 + 2k$). Because no element of $B \setminus A$ extends $A$ independently and zero-weight elements contribute nothing, greedy terminates with weight $k^2 + 2k$, whereas selecting $B$ yields weight:
  $$w(B) \ge |B|(k + 1) \ge (k + 1)^2 = k^2 + 2k + 1 > k^2 + 2k.$$
  Thus the engine provides both an analytical failing weight vector and up to `200` seeded random non-negative weight trials (default `25`, weights in $[1, 1000]$).
- **Presets (`CertifierPage`):** `uniform`, `partition`, and `graphic_k4` satisfy all three axioms (`MATROID`); `path3_matchings` (edges of $P_4$ with independent sets = matchings) fails Exchange (`A = {e1}`, `B = {e0, e2}`, greedy weight `3` vs optimal weight `4`).

---

## 3. Canonical Coin Systems & Bounded ATM Supply

### 3.1 The Kozen-Zaks Canonicality Criterion (`coin_certifier.cpp`)
Let sorted integer denominations be $1 = c_1 < c_2 < \dots < c_K$. Write $G(x)$ for the coin count chosen greedily (`largest_denomination_first`) and $M(x)$ for the exact minimum coin count (`dp_exact`). The system is **canonical** if $G(x) = M(x)$ for all integers $x \ge 1$.

**Theorem (Kozen & Zaks 1994):** Any non-canonical system satisfies $K \ge 3$, and its **smallest** counterexample $x^*$ satisfies the strict bounds:
$$c_3 + 1 < x^* < c_{K-1} + c_K.$$

**Exact Decision Procedure:** Because unbounded minimum-coin dynamic programming matches $M(x)$ exactly for every $x \in [1, c_{K-1} + c_K - 1]$, verifying $G(x) = M(x)$ over that finite interval in $O(K \cdot (c_{K-1} + c_K))$ time and space provides an **exact mathematical decision procedure** for global canonicality over all $x \in \mathbb{Z}_{>0}$ within `kMaxCoinSystemSize = 25` and `kMaxCoinDenomination = 50,000`:
- Audited modern circulating systems in [`data/currencies.json`](../data/currencies.json) (`USD`, `EUR`, `INR`, `GBP`, `JPY`, verified `2026-11-30`) test **`CANONICAL`** across their full Kozen-Zaks intervals.
- Pre-decimal British coinage (`GBP_PRE_1971`: `[1, 3, 6, 12, 24, 30, 60]` old pence, August–December 1969 scope per Pearson 2005) tests **`NON_CANONICAL`** at smallest counterexample $48\text{d}$ (`[30, 12, 6]` = 3 coins vs `[24, 24]` = 2 coins, matching Kozen-Zaks range `< 90`).
- Synthetic `[1, 3, 4]` (`SYNTH_134`) tests **`NON_CANONICAL`** at smallest counterexample `6` (`[4, 1, 1]` = 3 vs `[3, 3]` = 2).
- `repair_coin_system` searches single integer additions $d \in [2, \min(c_{K-1} + c_K, 250)]$ for Kozen-Zaks canonicality (e.g., adding `2` to `{1, 3, 4}` yields canonical `{1, 2, 3, 4}`).
- *(Scope note in [`DEVIATIONS.md`](DEVIATIONS.md): Pearson's $O(K^3)$ polynomial canonicality test is omitted because $c_{K-1} + c_K < 100{,}000$ executes exact Kozen-Zaks DP directly in milliseconds while immediately exposing `smallest_counterexample` and witness coin multisets.)*

### 3.2 Infinite Supply vs. Finite ATM Cassettes (`atm_simulator.cpp`)
Canonicality assumes unbounded supply of every denomination. When cassette inventories $u_1, \dots, u_K \in \mathbb{Z}_{\ge 0}$ are finite, greedy dispensing can fail even on canonical denominations:
- **Exact Bounded Reference:** `solve_bounded_atm_dp_all` decomposes each denomination stock $u_i$ into $O(\log u_i)$ binary bundles ($1, 2, 4, \dots$) and solves an exact bounded 0/1 knapsack DP over `[0, max_amount]` (`max_amount <= 50,000`).
- **Concrete Depletion Witness:** On `[500, 200, 100]` with stock `[1, 3, 0]` and amount `600`, greedy selects `500` and stalls with an unpayable remainder `100` (`GREEDY_FAILS_OPTIMAL_EXISTS`), while bounded DP dispenses `3 x 200` (`optimal_notes = 3`).
- **Monte Carlo Audit Scope:** `atm_audit` simulates $1..8$ uniform random withdrawals sampled from `[min_amount, max_amount]` per step grid to measure empirical failure rates under depleted cassettes — this is a simulation study, not a model of real retail bank withdrawal distributions.

---

## 4. The Seven Problem Families & Independent Exact Oracles

Every exact oracle in `engine/src/problems/*.cpp` computes optimal solutions independently from the greedy rule under test. Never does an exact oracle call a greedy heuristic.

| Family | Optimal Greedy Rule | Breakable Heuristics | Independent Exact Oracle(s) | Exact Bound & Analytical Guarantee |
| :--- | :--- | :--- | :--- | :--- |
| **Coin Change** (`coin_change.cpp`) | `largest_denomination_first` (iff Kozen-Zaks canonical) | `largest_denomination_first` on non-canonical coins | `dp_exact` ($O(KT)$ unbounded DP), `bfs_exact` ($O(KT)$ shortest-path BFS) | Exact for finite integer targets $T \ge 1$; general non-canonical systems have unbounded coin-count ratio / feasibility failure |
| **0/1 Knapsack** (`knapsack_01.cpp`) | — *(NP-hard)* | `value_density_descending`, `max_value_first`, `min_weight_first`; `density_or_best_item` | `dp_exact` (exact scaled 2D DP / $N \le 16$ subset fallback), `exhaustive_exact` ($O(2^N)$, $N \le 20$) | Scaled DP exact for `W_scaled <= 250,000` and `cells <= 5,000,000` (above bounds -> `APPROXIMATION`). Plain density has unbounded $\mathrm{OPT}/G$; `density_or_best_item` is a proven **$1/2$-approximation** ($\mathrm{OPT} \le 2G$) |
| **Fractional Knapsack** (`fractional_knapsack.cpp`) | `value_density_descending` | `max_value_first`, `min_weight_first` | `continuous_lp_exact` ($O(N)$ weighted-median Lagrangian + LP duality) | Exact across arbitrary positive weights/values using 128-bit integer cross-multiplication (`U128`); certifies `value_density_descending` via LP strong duality |
| **Activity Selection** (`activity_selection.cpp`) | `earliest_finish_time` | `shortest_interval`, `earliest_start_time` | `dp_exact` ($O(N \log N)$ predecessor DP), `exhaustive_exact` ($O(2^N)$) | `earliest_finish_time` is globally optimal by the greedy exchange argument. Single-cursor sequential `shortest_interval` / `earliest_start_time` can miss arbitrarily many earlier intervals (e.g., `4.0x` on 5 intervals) |
| **Huffman Coding** (`huffman_coding.cpp`) | `standard_huffman` | `shannon_fano` | `subset_dp_exact` ($O(3^N)$ minimum weighted-depth tree DP) | Exact strictly for $N \le 14$ symbols ($> 14 \implies$ `APPROXIMATION`). `standard_huffman` minimizes $\sum f_i \ell_i$; `shannon_fano` satisfies $\mathbb{E}[L] < H(p) + 2$ and fails e.g. `{36, 18, 16, 15, 15}` (`230` vs `228`) |
| **Set Cover** (`set_cover.cpp`) | — *(NP-hard)* | `max_newly_covered` | `subset_dp_exact` ($O(M \cdot 2^U)$ shortest-path bitmask BFS), `exhaustive_exact` ($2^M$) | BFS exact strictly for $U \le 20$ elements ($> 20 \implies$ `APPROXIMATION`). Greedy satisfies $G \le H_U \cdot \mathrm{OPT} \le (\ln U + 1)\,\mathrm{OPT}$; fails small overlapping witnesses (`3` vs `2` on $U=6$) |
| **Bin Packing** (`bin_packing.cpp`) | — *(NP-hard)* | `next_fit`, `first_fit`, `first_fit_decreasing`, `best_fit_decreasing` | `held_karp_exact` ($O(N \cdot 2^N)$ lexicographic `(bins, load)` subset DP), `exhaustive_exact` ($N \le 10$) | Subset DP exact strictly for $N \le 16$ items ($> 16 \implies$ `APPROXIMATION`). `NF <= 2*OPT`; `FF <= 1.7*OPT`; `FFD/BFD <= 11/9 OPT + 6/9`; `[5,4,4,3,2,2]` @ $C=10$ breaks all 4 simultaneously (`3` vs `2` bins) |

### Key Analytical Proofs Reflected in Tests & Labs
1. **0/1 Knapsack `1/2`-Approximation (`density_or_best_item`):** Let items be sorted by $v_i / w_i \ge \dots$, and let $P$ be the maximal feasible density prefix $\{1, \dots, k-1\}$ with split item $k$ exceeding remaining capacity. Since the fractional LP relaxation is an upper bound on $\mathrm{OPT}_{0/1}$,
   $$\mathrm{OPT}_{0/1} \le \mathrm{OPT}_{\mathrm{LP}} < \sum_{i=1}^{k-1} v_i + v_k = v(P) + v_k \le 2 \max\bigl(v(P), \max_{w_i \le W} v_i\bigr).$$
   Thus taking $\max(\text{density pass}, \text{best feasible single item})$ guarantees $\mathrm{OPT}_{0/1} \le 2 \cdot G$ unconditionally.
2. **Fractional Knapsack LP Strong Duality (`solve_exact_lp`):** Using deterministic $O(N)$ median-of-medians ratio partitioning (`select_kth_by_ratio`), the exact oracle finds the threshold multiplier $\lambda^* = v_t / w_t$ (or $\lambda^* = 0$ if $\sum w_i \le W$) without sorting. For every feasible $x \in [0, 1]^N$ with $\sum_{i=1}^N w_i x_i \le W$:
   $$\sum_{i=1}^N v_i x_i \le \sum_{i=1}^N v_i x_i + \lambda^*\Bigl(W - \sum_{i=1}^N w_i x_i\Bigr) = \lambda^* W + \sum_{i=1}^N (v_i - \lambda^* w_i) x_i \le \lambda^* W + \sum_{i=1}^N \max(0, v_i - \lambda^* w_i),$$
   with both inequalities tight at the fractional threshold allocation $x^*$, certifying primal-dual equality $v(\text{greedy}) = v(x^*)$ up to floating-point/rational tolerance via exact 128-bit integer cross-multiplication (`U128`).
3. **Activity Selection Sequential Cursor vs. Backtracking:** In a textbook implementation that maintains compatibility across already-selected intervals, `shortest_interval` is at worst a $2$-approximation because each chosen short interval can block at most two non-overlapping optimal intervals. In sequential greedy selection (`activity_selection.cpp`: sort by heuristic key, then accept `act.start_time >= last_finish`), committing to a short late activity (e.g. `[27, 31]`) advances the monotonic cursor `last_finish = 31` immediately and disqualifies earlier mutually compatible intervals (`[4, 10], [10, 16], [19, 24]`), admitting arbitrarily large ratios ($\mathrm{OPT}/G = 4.0$ on 5 intervals).

---

## 5. Minimization, Forensics & Empirical Labs Scope

- **Counterexample Minimization (`minimizer.cpp`):** Applies deterministic iterative reductions while preserving feasibility and verified oracle failure (`core::verify().is_counterexample == true`):
  - **Element deletion (all 7 families):** Drops redundant denominations (`> 2`, keeping coin `1`), items (`> 2`), activities (`> 3`), symbols (`> 3`), subsets (`> 2`), or bin items (`> 3`).
  - **Numeric magnitude shrinking:** Reduces `target` and denominations (`coin_change`), and `capacity` (`knapsack_01`, integer `fractional_knapsack`). Other item/activity/frequency/bin sizes are not scaled down.
  - Yields a verified **1-minimal witness under these configured reductions** rather than a global Kolmogorov minimum over all integer transformations.
- **Forensic Trace Analysis (`forensics.cpp`):** Runs strictly on the **minimized** witness so decoy items do not obscure the first divergence step (`divergence_step_index`).
- **Ratio Hunter (`labs.cpp`):** Uses deterministic SplitMix64 / `std::mt19937_64` seeded random-restart hill-climbing over bounded instance parameters to discover empirical worst-ratio **lower bounds**. Observing $\max(\mathrm{OPT}/G) \le 2.0$ for `density_or_best_item` corroborates the $1/2$-approximation bound empirically and is explicitly labeled **not a mathematical proof**.
- **Complexity Lab (`labs.cpp`):** Configurable `warmup_iterations` (`[0, 20]`, default `3`), `repeats` (`[3, 30]`, default `7`), batch iteration loops guarded by a volatile anti-optimization accumulator, and R-7 interpolated `Q1`, `median`, `Q3`, and `IQR` summaries across custom or geometric size ladders (`coin_change`, `knapsack_01`, `activity_selection`, `fractional_knapsack`, and `huffman_coding` capped at $N \le 12$ for $O(3^N)$ speed). Reported $\log_2$-$\log_2$ OLS slopes distinguish regression validity (`reliable_regression`, requiring $\ge 4$ points and $R^2 \ge 0.80$) and explicitly warn against interpreting finite-$N$ container timings—with coupled parameters ($W = 12N$, $T = \max(60, 25N)$)—as formal Big-$O$ proofs.
