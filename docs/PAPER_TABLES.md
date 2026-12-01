# GreedyBreaker — Publication-Ready IEEE Paper Tables (`PAPER_TABLES`)

> All numerical entries below come directly from verified `2026-12-01` post-fix repository inspection, Linux Docker CTest/Maven/Vitest execution (`180 / 180` checks), `greedybreaker_cli` runs, independent Python exact cross-checks (`23 / 23` + `20 / 20`), and rebuilt Docker Compose checks. Incompatible experimental configurations (`Table V-A` uniform vs. `Table V-B` historical `(h)` vs. `Table V-C` multi-seed) are strictly separated. Manual author/venue items remain marked in [`PAPER_MANUAL_CONFIRMATIONS.md`](PAPER_MANUAL_CONFIRMATIONS.md).

---

## Table I — Problem Registry, Greedy Strategies, Independent Oracles & Exact Scope Caps

| Problem Family | Obj. | Greedy Strategies (Implemented) | Independent Exact Oracle(s) | Exact Guarantee Scope |
| :--- | :---: | :--- | :--- | :--- |
| `coin_change` | Min | `largest_denomination_first` | `dp_exact` $O(KT)$, `bfs_exact` $O(KT)$ | Exact for finite integers $T \ge 1$; non-canonical systems may fail feasibility |
| `knapsack_01` | Max | `value_density_descending`, `density_or_best_item` ($1/2$-approx), `max_value_first`, `min_weight_first` | `dp_exact` $O(NWs)$, `exhaustive_exact` $O(2^N)$ ($N \le 20$) | Scaled DP exact for $W_{\text{scaled}} \le 250{,}000$, cells $\le 5\times 10^6$ (or $N \le 16$ subset); else `APPROXIMATION` |
| `activity_selection` | Max | `earliest_finish_time` (opt), `shortest_interval`, `earliest_start_time` | `dp_exact` $O(N\log N)$, `exhaustive_exact` $O(2^N)$ ($N \le 25$) | `dp_exact` unconditionally exact for finite intervals |
| `fractional_knapsack` | Max | `value_density_descending` (opt), `max_value_first`, `min_weight_first` | `continuous_lp_exact` $O(N)$ weighted-median + `U128` LP duality | Exact with primal-dual LP certificate |
| `huffman_coding` | Min | `standard_huffman` (opt), `shannon_fano` | `subset_dp_exact` $O(3^N)$ | Strictly exact for $N \le 14$; `APPROXIMATION` above $14$ |
| `set_cover` | Min | `max_newly_covered` | `subset_dp_exact` $O(M \cdot 2^U)$, `exhaustive_exact` $O(2^M)$ | Bitmask BFS strictly exact for $U \le 20$; `APPROXIMATION` above $20$ |
| `bin_packing` | Min | `first_fit_decreasing`, `best_fit_decreasing`, `first_fit`, `next_fit` | `held_karp_exact` $O(N \cdot 2^N)$ `(bins, load)`, `exhaustive_exact` ($N \le 10$) | Subset DP strictly exact for $N \le 16$; `APPROXIMATION` above $16$ |

```latex
\begin{table}[t]
\centering
\caption{Problem Families, Greedy Strategies, Independent Oracles, and Exact Scope Caps}
\label{tab:problem-registry}
\scriptsize
\begin{tabular}{@{}lclll@{}}
\toprule
Problem Family & Obj. & Greedy Rules (\#) & Exact Oracles & Exact Scope Limit \\
\midrule
\texttt{coin\_change} & Min & LDF (1) & DP, BFS & Finite integers $T \ge 1$ \\
\texttt{knapsack\_01} & Max & Density, $\tfrac{1}{2}$-Approx, MaxV, MinW (4) & Scaled DP, Exh. & $W_s \le 250\text{k}$, $5\text{M}$ cells ($N \le 16/20$) \\
\texttt{activity\_selection} & Max & EFT (opt), Shortest, Earliest Start (3) & Interval DP, Exh. & Exact $\forall$ finite intervals ($N \le 25$ exh.) \\
\texttt{fractional\_knapsack} & Max & Density (opt), MaxV, MinW (3) & Weighted-Med LP & Exact + \texttt{U128} LP duality \\
\texttt{huffman\_coding} & Min & Huffman (opt), Shannon--Fano (2) & Subset DP $O(3^N)$ & Exact strictly for $N \le 14$ \\
\texttt{set\_cover} & Min & Max Newly Covered (1) & Bitmask BFS, Exh. & Exact BFS strictly for $U \le 20$ \\
\texttt{bin\_packing} & Min & FFD, BFD, FF, NF (4) & Subset DP, Backtrack & Exact DP strictly for $N \le 16$ ($N \le 10$ bt.) \\
\bottomrule
\end{tabular}
\end{table}
```

---

## Table II — End-to-End Minimal Witnesses (`GUIDED`) & Randomized `WORST` Sweeps (`N = 200`, `seed = 42`)

```latex
\begin{table}[t]
\centering
\caption{Guided 1-Minimal Counterexamples, Post-Minimization Forensics, and Randomized $N=200$ Failure Rates (\texttt{seed}=42)}
\label{tab:discovery-summary}
\scriptsize
\begin{tabular}{@{}lllccc@{}}
\toprule
Family & Heuristic & Guided Witness (Post-Min G vs. OPT) & Red. & Div. Step & Rand. \texttt{WORST} CX Rate \\
\midrule
\texttt{coin\_change} & \texttt{largest\_denom\_first} & $[1,3,4], T{=}6$ ($3.0$ vs.\ $2.0$) & 0 & 0 (coin 4) & $70/200$ ($35.0\%$) \\
\texttt{knapsack\_01} & \texttt{value\_density\_desc.} & $W{=}11$, $[(33,5),(50,11)]$ ($33.0$ vs.\ $50.0$) & 6 & 0 (Item 1) & $52/200$ ($26.0\%$) \\
\texttt{fractional\_knapsack} & \texttt{min\_weight\_first} & $W{=}2$, $[(49,10),(50,10)]$ ($9.8$ vs.\ $10.0$) & 19 & 0 ($20\%$ It.\ 2) & $121/200$ ($60.5\%$, \texttt{max\_val}) \\
\texttt{activity\_selection} & \texttt{shortest\_interval} & $[[1,7],[8,9],[13,22]]$ ($2.0$ vs.\ $3.0$) & 4 & 0 (Act.\ 5) & $162/200$ ($81.0\%$) \\
\texttt{huffman\_coding} & \texttt{shannon\_fano} & $[36,18,16,15,15]$ ($230.0$ vs.\ $228.0$) & 0 & 0 (Split 1) & $27/200$ ($13.5\%$) \\
\texttt{set\_cover} & \texttt{max\_newly\_covered} & $U{=}6$, 3 subsets ($3.0$ vs.\ $2.0$) & 0 & 0 (Sub.\ 3) & $14/200$ ($7.0\%$) \\
\texttt{bin\_packing} & \texttt{first\_fit\_decreasing} & $C{=}10$, $[5,4,4,3,2,2]$ ($3.0$ vs.\ $2.0$) & 0 & 5 (Bin 3) & $3/200$ ($1.5\%$; NF $46.5\%$) \\
\midrule
\multicolumn{6}{@{}l@{}}{\textit{Optimal Controls ($N=200$):} \texttt{fractional\_knapsack/density} ($0/200$), \texttt{activity/eft} ($0/200$), \texttt{huffman/standard} ($0/200$).} \\
\bottomrule
\end{tabular}
\end{table}
```

---

## Table III — World Currency Kozen–Zaks Audit (`data/currencies.json`, Verified `2026-11-30`) & Matroid Certification

```latex
\begin{table}[t]
\centering
\caption{Kozen--Zaks Currency System Audit (\texttt{max\_stats}=2000) and Edmonds--Rado Matroid Certification}
\label{tab:certifiers}
\scriptsize
\begin{tabular}{@{}lllrrl@{}}
\toprule
System / Preset & Scope Spec & Verdict & Bound / Axioms & Failed / Trials & Constructive Witness \\
\midrule
\texttt{USD}, \texttt{EUR}, \texttt{INR}, \texttt{GBP}, \texttt{JPY} & Modern fiat presets & \texttt{CANONICAL} & KZ $\le 700\text{--}30{,}000$ & $0$ ($1\text{--}2000$) & None \\
\texttt{GBP\_PRE\_1971} & $[1,3,6,12,24,30,60]$ & \texttt{NON\_CANON.} & KZ $x < 90$ & $198/2000$ & $48\text{d}$: $[30,12,6]$ vs.\ $[24,24]$ \\
\texttt{SYNTH\_134} & $[1,3,4]$ & \texttt{NON\_CANON.} & KZ $x < 7$ & $499/2000$ & $6$: $[4,1,1]$ vs.\ $[3,3]$ \\
\midrule
\texttt{graphic\_k4} ($K_4$) & $n=6, |\mathcal{I}|=38$ & \texttt{MATROID} & NE/Her/Ex \texttt{true} & $200/200$ match & None \\
\texttt{path3\_matchings} ($P_3$) & $n=3, |\mathcal{I}|=5$ & \texttt{NOT\_MATROID} & Fails \texttt{EXCHANGE} & Constructive fail & $w=[2,3,2]$: $A=[1]$ ($3$) vs.\ $B=[0,2]$ ($4$) \\
\bottomrule
\end{tabular}
\end{table}
```

---

## Table IV — Bounded ATM Depletion Complete Denominator & Confidence-Interval Table (`1,000` Pooled Trials)

*(Denominations `[500, 200, 100]`, initial cassette stock `[3, 6, 3]`, `5` seeds `[42, 101, 202, 303, 404]` × `200` trials, `1..8` random withdrawals/trial. All `15` evaluated amounts reported cleanly with eligible vs. excluded denominators, conditional failure rates, and 95% Wilson CIs.)*

```latex
\begin{table}[t]
\centering
\caption{Bounded ATM Depletion Monte Carlo Results Across All 15 Withdrawal Amounts ($N_{\text{total}}=1{,}000$ Trials = $5 \times 200$)}
\label{tab:atm-depletion-full}
\scriptsize
\begin{tabular}{@{}rrrrrrc@{}}
\toprule
Amount & Eligible & Excluded & Elig.\ (\%) & Failures & Cond.\ Rate (\%) & 95\% Wilson CI \\
\midrule
100  & 746 & 254 & 74.60 & 0  & 0.00 & $[0.00\%, 0.51\%]$ \\
200  & 787 & 213 & 78.70 & 0  & 0.00 & $[0.00\%, 0.49\%]$ \\
300  & 603 & 397 & 60.30 & 0  & 0.00 & $[0.00\%, 0.63\%]$ \\
400  & 604 & 396 & 60.40 & 0  & 0.00 & $[0.00\%, 0.63\%]$ \\
500  & 509 & 491 & 50.90 & 0  & 0.00 & $[0.00\%, 0.75\%]$ \\
\textbf{600}  & \textbf{485} & \textbf{515} & \textbf{48.50} & \textbf{20} & \textbf{4.12} & \textbf{$[2.69\%, 6.28\%]$} \\
700  & 427 & 573 & 42.70 & 0  & 0.00 & $[0.00\%, 0.89\%]$ \\
\textbf{800}  & 383 & 617 & 38.30 & \textbf{11} & \textbf{2.87} & $[1.61\%, 5.07\%]$ \\
900  & 353 & 647 & 35.30 & 0  & 0.00 & $[0.00\%, 1.08\%]$ \\
\textbf{1000} & 321 & 679 & 32.10 & \textbf{3}  & \textbf{0.93} & $[0.32\%, 2.71\%]$ \\
\textbf{1100} & 303 & 697 & 30.30 & \textbf{5}  & \textbf{1.65} & $[0.71\%, 3.80\%]$ \\
\textbf{1200} & 272 & 728 & 27.20 & \textbf{1}  & \textbf{0.37} & $[0.06\%, 2.05\%]$ \\
\textbf{1300} & 262 & 738 & 26.20 & \textbf{3}  & \textbf{1.15} & $[0.39\%, 3.31\%]$ \\
1400 & 240 & 760 & 24.00 & 0  & 0.00 & $[0.00\%, 1.58\%]$ \\
\textbf{1500} & 227 & 773 & 22.70 & \textbf{2}  & \textbf{0.88} & $[0.24\%, 3.15\%]$ \\
\midrule
\multicolumn{7}{@{}l@{}}{\textit{Note:} Excluded trials failed exact binary-split DP feasibility after depletion; \texttt{avg\_extra\_notes} $= 0.0$ across all 15 amounts.} \\
\bottomrule
\end{tabular}
\end{table}
```

---

## Table V — Ratio Hunter Empirical Lower Bounds vs. Theoretical Bounds (Separated Configurations)

### Table V-A — Uniform Cross-Problem Suite (`n = 5, scale_bound = 100, restarts = 8, steps = 80, seed = 42`)

```latex
\begin{table}[t]
\centering
\caption{Ratio Hunter Empirical Lower Bounds vs.\ Theoretical Guarantees (\texttt{n}=5, \texttt{scale}=100, \texttt{restarts}=8, \texttt{steps}=80, \texttt{seed}=42)}
\label{tab:ratio-hunter-uniform}
\scriptsize
\begin{tabular}{@{}lllcccl@{}}
\toprule
Problem Family & Greedy Rule & Oracle (Exact Cross-Check) & Evals & Greedy vs.\ Opt & Empirical Ratio & Theoretical Guarantee \\
\midrule
\texttt{coin\_change} & \texttt{largest\_denom\_first} & \texttt{dp\_exact} (Match) & 648 & $31.0$ vs.\ $2.0$ & \textbf{$15.5000\times$} & Unbounded if non-canonical \\
\texttt{knapsack\_01} & \texttt{min\_weight\_first} & \texttt{dp\_exact} (Match) & 648 & $1.0$ vs.\ $196.0$ & \textbf{$196.0000\times$} & Unbounded ($\Omega(\mathrm{OPT})$) \\
\texttt{knapsack\_01} & \texttt{value\_density\_desc.} & \texttt{dp\_exact} (Match) & 648 & $26.0$ vs.\ $170.0$ & \textbf{$6.5385\times$} & Unbounded as ratios diverge \\
\texttt{knapsack\_01} & \texttt{density\_or\_best\_item} & \texttt{dp\_exact} (Match) & 648 & $188.0$ vs.\ $328.0$ & $1.7447\times$ & \textbf{Proven $\le 2.0\times$} ($1/2$-approx) \\
\texttt{activity\_sel.} & \texttt{shortest\_interval} & \texttt{dp\_exact} (Match) & 648 & $1.0$ vs.\ $5.0$ & \textbf{$5.0000\times$} & Unbounded (single cursor) \\
\texttt{activity\_sel.} & \texttt{earliest\_start\_time} & \texttt{dp\_exact} (Match) & 648 & $1.0$ vs.\ $4.0$ & \textbf{$4.0000\times$} & Unbounded (single cursor) \\
\texttt{activity\_sel.} & \texttt{earliest\_finish\_time} & \texttt{dp\_exact} (Match) & 648 & $3.0$ vs.\ $3.0$ & \textbf{$1.0000\times$} & \textbf{Proven Optimal ($1.0\times$)} \\
\texttt{huffman\_coding} & \texttt{shannon\_fano} & \texttt{subset\_dp\_exact} (Match) & $328^*$ & $403.0$ vs.\ $402.0$ & \textbf{$1.0025\times$} & Suboptimal ($\le H+2$ bits avg) \\
\texttt{huffman\_coding} & \texttt{standard\_huffman} & \texttt{subset\_dp\_exact} (Match) & $328^*$ & $488.0$ vs.\ $488.0$ & \textbf{$1.0000\times$} & \textbf{Proven Optimal ($1.0\times$)} \\
\midrule
\multicolumn{7}{@{}l@{}}{\textit{$^*$\texttt{huffman\_coding} caps \texttt{steps\_per\_restart} at 40 ($8\times 41=328$); at $n=7$, \texttt{shannon\_fano} reaches $1.0223\times$ ($1238$ vs.\ $1211$).}} \\
\bottomrule
\end{tabular}
\end{table}
```

### Table V-B — Multi-Seed `0/1` Knapsack Tightness Verification (`n = 6, scale = 120, restarts = 8, steps = 80, seeds = 1..10`)
- **`value_density_descending`:** `[1.8980x, 13.2308x]` (`10/10` exact oracle matches).
- **`density_or_best_item`:** **`[1.5210x, 1.9713x]`** (`10/10` exact oracle matches — every empirical lower bound respects the proven $\mathrm{OPT} \le 2G$ theoretical upper bound).

---

## Table VI — Complexity Lab Empirical Scaling (`warmup = 3`, `repeats = 7`, `seed = 42`, `2026-12-01`)

```latex
\begin{table}[t]
\centering
\caption{Empirical Complexity Lab Medians (IQR) and Log--Log OLS Slopes (\texttt{warmup}=3, \texttt{repeats}=7, \texttt{seed}=42)}
\label{tab:complexity-lab}
\scriptsize
\begin{tabular}{@{}llccccl@{}}
\toprule
Problem & Oracle Coupling ($N$ Range) & Greedy Slope & $R^2$ & Oracle Slope & $R^2$ & Config Digest \\
\midrule
\texttt{coin\_change} & $T=\max(60, 25N)$ ($4\text{--}20$) & $1.0362$ & $0.8953$ & $1.4604$ & $0.9912$ & \texttt{46a0649d} \\
\texttt{knapsack\_01} & $W=12N$ ($8\text{--}256$) & $0.9766$ & $0.9995$ & $1.6911$ & $0.9944$ & \texttt{b87981a5} \\
\texttt{activity\_selection} & Const.\ window ($16\text{--}512$) & $0.9236$ & $0.9887$ & $1.0016$ & $0.9309$ & \texttt{692a43b7} \\
\texttt{fractional\_knapsack} & $W=10N$ ($16\text{--}512$) & $1.0258$ & $0.9971$ & $1.0322$ & $0.9714$ & \texttt{887c9a85} \\
\texttt{huffman\_coding} & Subset DP $O(3^N)$ ($4\text{--}12$) & $1.1424$ & $0.9947$ & $7.0489$ & $0.9447$ & \texttt{67138130} \\
\midrule
\multicolumn{7}{@{}l@{}}{\textit{Note:} Empirical OLS fits reflect container scheduling and DP coupling ($W=12N, T=\max(60,25N)$), not asymptotic proofs.} \\
\bottomrule
\end{tabular}
\end{table}
```

---

## Table VII — Deterministic Reproducibility & Post-Fix Verification Suite (`2026-12-01`)

- **SHA-256 Reproducibility (`seed=42` `coin_change` CLI runs A/B & rebuilt Docker `/reproduce`):** `integrity_hash = 909f1b4625d8...`, `result_digest = 9287eb317010...` (`100%` byte match; shifts to `b52d7be8560a...` / `6e63fb689e8a...` at `seed=99`).
- **Full Linux Docker Suite (`scripts/test-linux.ps1`):** C++ Engine **`86 / 86`** (`4.90 s`), Spring Boot **`60 / 60`** (`17.796 s`), Frontend **`34 / 34`** (`2.29 s`, `9` files; `oxlint` `0/0` across `44` files in `225 ms`; `vite build` `54` modules `494.12 kB` JS / `35.65 kB` CSS in `484 ms`) = **`180 / 180` passing checks**.
- **Rebuilt Docker Compose Image (`greedybreaker-greedybreaker:latest`):** `580 MB`, non-root `uid=1001`, clean `./start.sh` -> `/api/v1/health` `200` -> `/visualizer` `200` -> `./stop.sh`.
