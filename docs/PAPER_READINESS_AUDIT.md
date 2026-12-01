# GreedyBreaker — Final IEEE Paper Readiness Audit (`PAPER_READINESS_AUDIT`)

> **Deliverable Scope:** Complete audit covering Tasks 1–10 for *"GreedyBreaker: A Verification Workbench for Finding, Minimizing and Certifying Failures of Greedy Algorithms, with a Cash-Dispensing Case Study"*. No `.tex` manuscript was present in the repository; therefore exact values, fixes, mathematical corrections, separated tables, overstatement flags, git status, and a structured section-by-section LaTeX insertion guide are consolidated here so manuscript insertion can proceed safely without fabricating a single datum.

---

## Executive Readiness Summary (`2026-12-01`)

| Task | Audit Item | Status | Verified Result / Outcome |
| :---: | :--- | :--- | :--- |
| **1** | Minimized-counterexample forensic consistency fix + regression tests | **DONE & VERIFIED** | Fixed C++ (`forensics.hpp/.cpp`), Java (`EngineOutputDTO`, `ForensicReportEntity/DTO`, `ExperimentService`, `ChatContextBuilder`), & React (`types.ts`, `witnessResolution.ts`, `ExperimentDetailPage.tsx`, `AlgorithmExecutionPanel.tsx`); verified via `+7` new regression tests & live rebuilt Docker API checks (`[2,7]@8` & `knapsack 12345`). |
| **2** | Re-run full verification suite & benchmark experiments | **DONE (`180 / 180`)** | `86/86` CTest (`4.90 s`), `60/60` Maven (`17.796 s`), `34/34` Vitest (`2.29 s`), `0` oxlint errors (`44` files), clean `vite build` (`54` modules, `494.12 kB` JS); refreshed [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md) & [`PAPER_FACTS_FINAL.md`](PAPER_FACTS_FINAL.md). |
| **3** | ATM Monte Carlo denominators, depletion model & Wilson CIs | **DONE (`15 / 15` grid)** | Documented `[3,6,3]` stock + `1..8` uniform grid draws (`1,000` trials = `5 × 200`); explained `485` eligible / `515` DP-infeasible excluded trials at `600` (`4.12%`, CI `[2.69%, 6.28%]`); published full `100..1500` table with `avg_extra_notes = 0.0`. |
| **4** | Ratio Hunter cross-check vs. exact oracles + theoretical split | **DONE (`43 / 43`)** | Matched `23/23` sweep runs + `20/20` multi-seed knapsack runs against independent Python exact solvers (`100%`). Strictly separated empirical lower bounds from theoretical bounds (`OPT <= 2G` illustrated at `[1.5210x, 1.9713x]`). |
| **5** | Mathematical claims check & corrections list | **DONE (Below §2)** | Cataloged all required corrections/clarifications (`held_karp_exact` naming, sequential cursor in Activity Selection, Pearson omitted vs. Kozen–Zaks, 1-minimality vs. global, unkeyed SHA-256, Complexity Lab coupling). |
| **6** | Reconcile historical vs. new results without mixing configs | **DONE** | Strictly separated historical [`PAPER_FACTS.md`](PAPER_FACTS.md) timing/ratio baselines from current `n=5, sb=100` uniform tables and `(4,80,6,60,42)` reproductions in [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md) & [`PAPER_TABLES.md`](PAPER_TABLES.md). |
| **7** | Check Git branch, commit & uncommitted files (read-only) | **DONE (Preserved)** | `main` @ `db2a656`; zero commits/pushes/resets performed; all uncommitted `/visualizer` edits, Task 1 forensic fixes, and `PAPER_*.md` reports preserved intact. |
| **8** | LaTeX TODO insertion guide | **DONE (§4 below; `.tex` absent)** | External `.tex` file missing from workspace; complete section-by-section insertion map provided below. |
| **9** | Corrected LaTeX experimental tables | **DONE ([`PAPER_TABLES.md`](PAPER_TABLES.md))** | Seven verified LaTeX `table` environments ready to copy directly into the IEEE manuscript. |
| **10** | Overstatement & claim-hygiene audit | **DONE (§3 below)** | Exhaustive list of sentences/framing to avoid or rewrite accurately before IEEE submission. |

---

## 1. Git Working Tree Inventory (`Task 7` — Untouched & Verified Cleanly Stopped)

- **Branch & `HEAD`:** `main` at `db2a656d205d3a6808601a65e026e08335f199e5` (`extraordinary-v3` tip at `9cdcadc`).
- **Running Docker Containers:** Stopped cleanly (`./stop.sh` exit `0`); named database volume `greedybreaker_greedybreaker_db` preserved.
- **Tracked Modified Files (`18` total, `+1,474 / -66` lines):**
  - *C++ Engine (`3`):* `forensics.hpp`, `forensics.cpp`, `test_forensics.cpp`.
  - *Java Backend (`8`):* `EngineOutputDTO.java`, `ForensicReportEntity.java`, `ForensicReportDTO.java`, `ExperimentService.java`, `ChatContextBuilder.java`, `ResultMappingTest.java`, `ChatContextBuilderTest.java`, `ExperimentEndToEndIntegrationTest.java`.
  - *React Frontend (`7`, `/visualizer` + witness alignment):* `App.tsx`, `Navigation.tsx`, `index.css`, `ExperimentDetailPage.tsx`, `HomePage.tsx`, `types.ts`, `p05.test.tsx`.
- **Untracked Files (`14` total):**
  - *Frontend (`8`):* `VisualizerPage.tsx`, `PipelineStageFlow.tsx`, `CounterexampleDiscoveryPanel.tsx`, `AlgorithmExecutionPanel.tsx`, `SyntaxJson.tsx`, `visualizerModel.ts`, `witnessResolution.ts`, `visualizer.test.tsx`.
  - *Audit Docs (`6`):* `PAPER_FACTS_FINAL.md`, `PAPER_EXPERIMENTS.md`, `PAPER_VERIFICATION_AUDIT.md`, `PAPER_MANUAL_CONFIRMATIONS.md`, `PAPER_TABLES.md`, `PAPER_READINESS_AUDIT.md`.

---

## 2. Required Mathematical Clarifications & Corrections (`Task 5`)

Because no external `.tex` template is present in the workspace, apply every technical verification check below directly against your manuscript text:

1. **Bin Packing Oracle Naming (`held_karp_exact`):** `bin_packing.cpp` computes exact minimum bins via lexicographic `(bins_used, last_bin_load)` subset DP in $O(N \cdot 2^N)$ (`N <= 16`), **not** Held–Karp's $O(N^2 2^N)$ TSP tour recurrence. State the implemented recurrence complexity accurately.
2. **Activity Selection `shortest_interval` & `earliest_start_time` Variant:** Both heuristics use a **sequential monotonic cursor** (`act.start >= last_finish`) on sorted order (`activity_selection.cpp`), allowing arbitrarily large ratios (`4.0x` / `5.0x`). Do **not** conflate sequential-cursor `shortest_interval` with general backtracking compatibility selection (which has a known $2$-approximation bound).
3. **Kozen–Zaks Scope & Omitted Pearson Test:** `CoinCertifier` verifies sorted integer systems starting at $c_1 = 1$ up to $K \le 25$, $c_K \le 50{,}000$ across $[1, c_{K-1} + c_K - 1]$ using unbounded DP. Pearson's $O(K^3)$ criterion is omitted (documented in `DEVIATIONS.md`). Meanwhile `SearchEngine` allows denomination sets omitting `1`, producing `FEASIBILITY_FAILURE` rather than optimality counterexamples.
4. **Matroid `path3_matchings` Notation Consistency:** In `matroid_certifier.cpp`, labels are `["e1", "e2", "e3"]` at 0-based indices `{0, 1, 2}`: violating pair is index `A = [1]` (`e2`) vs `B = [0, 2]` (`{e1, e3}`) with weights `[2, 3, 2]`. Older repo docs mixed 0-based `{e0, e2}` (`THEORY.md`) and 1-based `{e1, e3}` (`VIVA_GUIDE.md`). Pick one explicit convention (`e2` vs `{e1, e3}` on 1-based edge labels corresponding to `[1]` and `[0, 2]` in C++).
5. **1-Minimality vs. Global Kolmogorov Minimality:** `CounterexampleMinimizer` deletes single elements and decrements `target`/denominations (`coin_change`) and `capacity` (`knapsack_01`, integer `fractional_knapsack`). Describe witnesses accurately as **1-minimal under the configured reduction moves**, not globally minimal in description length.
6. **Empirical `RatioHunter` vs. Analytical Bounds:** State clearly that hill-climbing finds **constructive finite-instance lower bounds** on approximation ratios ($\mathrm{OPT}/G$ or $G/\mathrm{OPT}$), never worst-case upper bounds. Only mathematical proof establishes $\mathrm{OPT} \le 2G$ for `density_or_best_item` (validated empirically within `[1.5210x, 1.9713x]` across 10 seeds).
7. **ATM Conditional Probability Denominators & Zero Extra Notes:** Clarify that ATM failure rates condition strictly on **post-depletion optimal-feasible trials** (`t_dp.min_notes[a] < kInf`), excluding infeasible trials (`515 / 1,000` at `600`). State clearly that all failures on `{500, 200, 100}` had `avg_extra_notes = 0.0` because descending greedy stalled on residual `100 mod 200` gaps when `100`-rupee notes ran out.
8. **Complexity Lab OLS Coupling & Caveats:** Emphasize that `knapsack_01` scales capacity $W = 12N$ and `coin_change` scales target $T = \max(60, 25N)$ alongside $N$, producing finite-$N$ empirical DP slopes around `1.69` (`W = 12N`) and `1.46` (`T = 25N`) inside Docker/WSL2, rather than measuring pure isolated-$N$ scaling or establishing asymptotic $\Theta(\cdot)$ proofs.
9. **Canonical SHA-256 Digest Definition:** Describe `integrity_hash` and `result_digest` as **unkeyed FIPS 180-4 SHA-256 checksums** over UTF-8 sorted canonical JSON for deterministic reproduction & tamper detection across C++ and Java, not keyed MACs/HMACs or asymmetric digital signatures.

---

## 3. Overstatement Audit — Claims to Rewrite or Avoid (`Task 10`)

| Potentially Overstated Phrasing (Reject in Paper) | Ground-Truth Verified Phrasing (Approved for Paper) |
| :--- | :--- |
| *"GreedyBreaker mathematically proves optimality for fractional knapsack / Huffman / EFT."* | GreedyBreaker implements textbook exact oracles (`U128` LP primal-dual check for fractional knapsack, $O(3^N)$ subset DP for $N \le 14$ Huffman, $O(N \log N)$ interval DP for activity selection) that yield $0/200$ counterexamples inside bounded tests, corroborating classical theorems without acting as a formal theorem prover. |
| *"GreedyBreaker always finds globally minimal counterexamples and replays any legacy DB trace cleanly."* | `CounterexampleMinimizer` produces **1-minimal** witnesses under configured deletions/decrements; post-`2026-12-01` runs persist minimized traces, items, objectives, and descriptions end-to-end (`forensics.hpp` -> DB -> React/Explainer), while legacy DB rows omit new columns cleanly without leaking pre-minimization items. |
| *"GreedyBreaker provides an AI-powered formal proof explainer via Google Gemini."* | Default runtime sets `greedybreaker.chat.enabled = false` and serves offline deterministic `TemplateProvider` explanations grounded exclusively in persisted DB fields (`<<<STORED_ENGINE_DATA>>>`); optional `GeminiProvider` was verified **only via offline HTTP mocks** and displays an explicit *"not a proof"* disclaimer. |
| *"Ratio Hunter proves worst-case approximation ratios across algorithms."* | `RatioHunter` executes seeded multi-restart hill-climbing (`restarts <= 16, steps <= 200`) across 4 families (`coin_change`, `knapsack_01`, `activity_selection`, `huffman_coding`) to discover empirical lower-bound witnesses. |
| *"GreedyBreaker certifies all matroids and coin systems in general."* | `Certifier` decides finite coin systems with $c_1 = 1, K \le 25, c_K \le 50{,}000$ via Kozen–Zaks bounds and explicit finite set families up to $n \le 12$ ($4{,}096$ subsets) via bitmask axiom checks. |
| *"ATM failure rate is an unconditional real-world bank outage rate."* | `atm_audit` reports **conditional failure rates** over synthetic `1..8` uniform grid withdrawals from a `[3, 6, 3]` cassette (`485` optimal-feasible out of `1,000` trials at `600`, `4.12%` `[2.69%, 6.28%]`). |
| *"Stale docs (`README.md`, `CODE_REPORT.md`, `VIVA_GUIDE.md`) match the current test suite (`161` / `169`)."* | Current verified local Linux Docker suite passes **`180 / 180`** (`86` C++ + `60` Java + `34` Frontend). Legacy repository markdown (`VIVA_GUIDE.md`: `161`, `CODE_REPORT.md`/`README.md`: `169`) predates `/visualizer` and the Task 1 forensic fix (`MANUAL_CONFIRMATION` Option A vs B commit freeze). |

---

## 4. Structured Section-by-Section LaTeX Insertion Guide (`Task 8`)

Because the separate `.tex` manuscript file is not in this repository, match your red `TODO` markers by paper section using the verified lookup map below:

| Paper Section / Typical `TODO` Topic | Insert Verified Source Value From | Exact Approved Summary Value |
| :--- | :--- | :--- |
| **Title, Authors, Affiliations, Emails, Funding, AI Policy, Git URL** | [`PAPER_MANUAL_CONFIRMATIONS.md`](PAPER_MANUAL_CONFIRMATIONS.md) | **Requires manual human input** (`Vishal17-coder`, optional `advait2811` acknowledgment/co-author consent, institution, grant, conference track, commit freeze tag) |
| **Abstract / Key Numbers** | [`PAPER_FACTS_FINAL.md`](PAPER_FACTS_FINAL.md) | `7` problem families, `18` greedy rules, `12` independent exact oracles, `8` CLI commands, `23` Spring Boot handler methods (`24` URLs), `12` React views (`/visualizer` uncommitted), **`180 / 180` automated tests (`86` C++ + `60` Java + `34` React)** |
| **Architecture & Tech Stack** | [`PAPER_FACTS_FINAL.md`](PAPER_FACTS_FINAL.md) §3, §5 | C++20 (`g++ 14.4.0`, `-O3`, `nlohmann/json 3.11.3`), Spring Boot `3.3.4` / Java `21` (`Semaphore`, `16 MiB` stdout cap), H2 `2.2.224` (`6` tables), React `19.3.0` / TS `6.0.3` / Vite `8.3.2`, `580 MB` `uid=1001` Docker image |
| **Epistemic Taxonomy & Oracle Bounds** | [`PAPER_TABLES.md`](PAPER_TABLES.md) Table I & [`PAPER_VERIFICATION_AUDIT.md`](PAPER_VERIFICATION_AUDIT.md) §1 | `EXACT` (`N<=14` Huffman, `U<=20` Set Cover, `N<=16` Bin Packing, `W_s<=250k`/`5M` cells Knapsack) vs. `APPROXIMATION` fail-closed `INCONCLUSIVE_NON_EXACT_ORACLE`; `EXHAUSTIVE` vs `PARTIAL` vs `SAMPLED` |
| **Discovery, Minimization & Forensics Results** | [`PAPER_TABLES.md`](PAPER_TABLES.md) Table II & [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md) §1 | Guided `7/7` counterexamples in `1.29–1.71 ms`; Rand-200 failure rates (`1.5%` FFD to `81.0%` Shortest Int., `0/200` optimal controls); live `[2,7]@8` & Knapsack `12345` post-minimization parity |
| **World Currency & Matroid Case Studies** | [`PAPER_TABLES.md`](PAPER_TABLES.md) Table III & [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md) §2 | `USD/EUR/INR/GBP/JPY` `CANONICAL` (`2026-11-30`), `GBP_PRE_1971` fails at `48d` (`198/2000`), `SYNTH_134` at `6` (`499/2000`, repaired `+2`); `graphic_k4` `200/200`, `path3_matchings` `w=[2,3,2]` (`3` vs `4`) |
| **Cash-Dispensing / ATM Depletion Study** | [`PAPER_TABLES.md`](PAPER_TABLES.md) Table IV & [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md) §3 | `[500,200,100]` stock `[3,6,3]`; direct `[1,3,0]@600` fails greedy; pooled `1,000` trials: at `600`, `485` eligible / `515` excluded, `20` failures (**`4.12%`**, 95% CI **`[2.69%, 6.28%]`**); `avg_extra_notes=0.0` across all `15` amounts |
| **Ratio Hunter & Knapsack `1/2`-Approx** | [`PAPER_TABLES.md`](PAPER_TABLES.md) Table V-A/B & [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md) §4 | `23/23` + `20/20` Python exact cross-checks; uniform `(5,100,8,80,42)` (`15.5x` coin, `196x` minW, `6.5385x` density, `1.7447x <= 2.0x` `1/2`-approx); 10-seed `[1.5210x, 1.9713x]` vs `[1.8980x, 13.2308x]`; separate historical Table `(h)` `(4,80,6,60,42)` (`9.5455x`) |
| **Complexity Lab Empirical Scaling** | [`PAPER_TABLES.md`](PAPER_TABLES.md) Table VI & [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md) §5 | Container `Intel Core Ultra 5 125H` / Docker `29.10.1` (`warmup=3, repeats=7, seed=42`): slopes (`coin` G `1.0362`/O `1.4604`, `ks` G `0.9766`/O `1.6911`, `act` G `0.9236`/O `1.0016`, `frac` G `1.0258`/O `1.0322`, `huff` G `1.1424`/O `7.0489`) + `W=12N`/`T=25N` coupling disclosure |
| **SHA-256 Reproducibility & Threat Model** | [`PAPER_TABLES.md`](PAPER_TABLES.md) Table VII & §2.9/§3 above | `seed=42` `integrity_hash=909f1b46...`, `result_digest=9287eb31...` parity across C++ CLI and live HTTP `/reproduce`; unkeyed content digest disclosure + offline-only AI chat caveat |
