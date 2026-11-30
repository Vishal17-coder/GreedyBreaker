# Algorithmic Theory Reference — GreedyBreaker

> **Draft Notice:** This theoretical companion document summarizes mathematical results, approximation bounds, and exact verification complexity underlying GreedyBreaker's modules. **To be reviewed by the author** prior to final academic submission or publication.

---

## 1. When Does Greedy Succeed? The Edmonds-Rado Theorem

Given a finite ground set $E$ and a non-empty family $\mathcal{I} \subseteq 2^E$ of independent subsets, $(E, \mathcal{I})$ is a **matroid** iff:
1. **Non-Empty (`NON_EMPTY`):** $\emptyset \in \mathcal{I}$.
2. **Hereditary (`HEREDITARY`):** $B \in \mathcal{I}$ and $A \subseteq B \implies A \in \mathcal{I}$.
3. **Steinitz Exchange (`EXCHANGE`):** $A, B \in \mathcal{I}$ with $|A| < |B| \implies \exists x \in B \setminus A$ such that $A \cup \{x\} \in \mathcal{I}$.

**Theorem (Rado 1957; Edmonds 1971):** For every hereditary system $(E, \mathcal{I})$, greedy weight-descending selection yields an optimal maximum-weight independent set for **all** non-negative weight assignments $w : E \to \mathbb{R}_{\ge 0}$ if and only if $(E, \mathcal{I})$ satisfies the Exchange Axiom (i.e., is a matroid).

### Constructive Non-Matroid Witness (`matroid_certifier.cpp`)
When $(E, \mathcal{I})$ is hereditary and $\emptyset \in \mathcal{I}$ but fails Exchange on some witness pair $A, B \in \mathcal{I}$ with $|A| = k < |B|$ such that $\forall x \in B \setminus A,\, A \cup \{x\} \notin \mathcal{I}$, GreedyBreaker sets explicit counterexample weights:
$$
w(e) = \begin{cases}
k + 2 & \text{if } e \in A \\
k + 1 & \text{if } e \in B \setminus A \\
0 & \text{otherwise}
\end{cases}
$$
Greedy must pick all of $A$ first (weight $k(k+2)$), after which no element of $B \setminus A$ preserves independence, blocking greedy at $k(k+2)$ whereas $B$ achieves at least $(k+1)(k+1) = k^2 + 2k + 1 > k^2 + 2k = k(k+2)$.

---

## 2. Coin Systems & the Kozen-Zaks Canonicality Criterion

Let coin denominations be $1 = c_1 < c_2 < \dots < c_n$. A system is **canonical** if greedy change-making $G(x)$ matches the minimum coin count $M(x)$ for every $x \in \mathbb{Z}_{>0}$.

**Theorem (Kozen & Zaks 1994):** Any minimal counterexample $x$ where $G(x) > M(x)$ satisfies strict bounds $c_3 + 1 < x < c_{n-1} + c_n$. Consequently, checking all $x \in [1, c_{n-1} + c_n - 1]$ via exact unbounded minimum-coin DP (`coin_certifier.cpp`) yields an **exact decision procedure** in $O(n \cdot (c_{n-1} + c_n))$ time:
- Modern `USD`, `EUR`, `INR`, `GBP`, and `JPY` presets in `data/currencies.json` test **CANONICAL** across the full Kozen-Zaks interval.
- Historical pre-decimal `GBP_PRE_1971` ($\{1, 3, 6, 12, 24, 30, 60\}$) fails at $48$ ($30+12+6$ vs $24+24$).
- **Bounded ATM Extension (`atm_simulator.cpp`):** Real cash dispensers have finite cassette counts $u_i$. Finite stock invalidates canonicality (e.g., $\{500 \times 1, 200 \times 3, 100 \times 0\}$ fails to dispense $600$ greedily while exact binary-split bounded 0/1 DP yields $3 \times 200$).

---

## 3. Family-by-Family Summary of Oracles & Guarantees

| Family | Optimal Greedy Case | Breakable Heuristic(s) | Exact Oracle | Worst-Case / Guarantee |
| :--- | :--- | :--- | :--- | :--- |
| **Coin Change** | Canonical systems (Kozen-Zaks) | `largest_denomination_first` on non-canonical coins | $O(KT)$ DP & BFS (`coin_change.cpp`) | Unbounded gap in general non-canonical coin sets |
| **0/1 Knapsack** | — (NP-hard) | `value_density_descending`, `max_value_first`, `min_weight_first`; `density_or_best_item` | Scaled/2D $O(NW)$ DP or $O(2^N)$ (`knapsack_01.cpp`) | Plain density greedy has unbounded ratio; `density_or_best_item` achieves proven $1/2$-approx ($OPT \le 2 \cdot G$) |
| **Fractional Knapsack** | `value_density_descending` (Matroid-like LP) | `max_value_first`, `min_weight_first` | $O(N)$ Weighted-Median Lagrangian + LP Duality | Density greedy matches LP dual bound $v(\text{greedy}) = \sum \dots$ exact |
| **Activity Selection** | `earliest_finish_time` | `shortest_interval`, `earliest_start_time` | $O(N \log N)$ predecessor DP (`activity_selection.cpp`) | `shortest_interval` can miss up to arbitrarily many intervals (classic factor $\ge 2$) |
| **Huffman Coding** | `standard_huffman` | `shannon_fano` | $O(3^N)$ prefix-tree Subset DP, $N \le 14$ | `standard_huffman` optimal; `shannon_fano` within $H + 2$ bits and strictly worse on e.g. $\{36,18,16,15,15\}$ |
| **Set Cover** | — (NP-hard) | `max_newly_covered` | $O(M \cdot 2^U)$ shortest-path BFS, $U \le 20$ | Greedy achieves $H_n = O(\ln n)$ approximation; Chvatal-type overlapping witnesses fail $3$ vs $2$ |
| **Bin Packing** | — (NP-hard) | `next_fit`, `first_fit`, `first_fit_decreasing`, `best_fit_decreasing` | $O(N \cdot 2^N)$ Subset DP, $N \le 16$ | `next_fit` $\le 2\,OPT$; `FF` $\le 1.7\,OPT$; `FFD/BFD` tight asymptotic $\frac{11}{9}\,OPT + \frac{6}{9}$, failing small witnesses such as $[5,4,4,3,2,2]$ at $C=10$ (`3` vs `2` bins) |

---

## 4. Minimization, Forensics & Empirical Labs Scope

- **Delta-Reduction Minimization (`minimizer.cpp`):** Guarantees **1-minimality** under single-element deletion (preserving feasibility + verified failure against the exact oracle), rather than global minimum Kolmogorov size over arbitrary parameter perturbations.
- **Ratio Hunter (`labs.cpp`):** Seeded random-restart hill-climbing finds empirical lower bounds on $\max (OPT / G)$ or $\max (G / OPT)$. Observing $\le 2.0$ for `density_or_best_item` illustrates the $1/2$-approximation bound empirically and is explicitly labeled **not a mathematical proof**.
- **Complexity Lab (`labs.cpp`):** Batch-timed medians & IQRs across doubling ladders estimate $\log_2$-$\log_2$ OLS slopes with explicit notes about container scheduling noise, cache hierarchy, and coupled parameters ($W = 12N$, $T = 25K$).
