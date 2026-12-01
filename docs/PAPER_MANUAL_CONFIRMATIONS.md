# GreedyBreaker — Manual Confirmations Required Before IEEE Submission

> **Important:** The items below **cannot** be determined or verified from the GreedyBreaker repository, git history, Docker builds, or benchmark executions. Do **not** fabricate or guess values for any item listed here; each requires explicit confirmation from the human authors, collaborators, or target venue before camera-ready submission.

---

## 1. External LaTeX Paper Manuscript (`.tex`)

- **Status:** `UNRESOLVED — FILE NOT IN WORKSPACE`
- **Action Required:**
  1. Supply or open your external `.tex` paper template and inspect every red `TODO` marker directly in that file.
  2. Use the section-by-section mapping in [`docs/PAPER_READINESS_AUDIT.md`](PAPER_READINESS_AUDIT.md) together with verified numbers in [`PAPER_FACTS_FINAL.md`](PAPER_FACTS_FINAL.md), [`PAPER_EXPERIMENTS.md`](PAPER_EXPERIMENTS.md), [`PAPER_VERIFICATION_AUDIT.md`](PAPER_VERIFICATION_AUDIT.md), and [`PAPER_TABLES.md`](PAPER_TABLES.md) to fill technical TODOs.

---

## 2. Author Identity, Ordering & Institutional Affiliations (`MANUAL CONFIRMATION REQUIRED`)

Repository git metadata reveals only handles and email addresses (`Vishal17-coder <vishalwale17@email.com>`, `advait2811 <advait.ugavekar06@gmail.com>`) plus the Windows user folder name (`Vishal`). You must manually supply/confirm:

1. **Primary Author Legal Full Name & IEEE Membership Grade:** `[MANUAL CONFIRMATION REQUIRED — e.g., Vishal <Last Name>, Student Member, IEEE]`
2. **Co-Author / Contributor Determination for `advait2811`:**
   - Git evidence: `2` commits (`8fab625` on `2026-11-11` and `df32302` on `2026-11-28`) implementing the initial environment-based Gemini chatbot prototype (`ChatController.java`, `ChatService.java`, `ChatWidget.tsx`, `backend/.env.example`), merged via `45fe0c4` (`PR #1`) and refactored/hardened across `H1..H10`.
   - **Action Required:** Confirm exact legal full name (`[MANUAL CONFIRMATION REQUIRED]`), obtain **explicit written co-author consent** if listed as an IEEE co-author OR confirm acknowledgment-only placement under IEEE authorship guidelines, and confirm author ordering.
3. **Department, University / Institution, City, State/Province, Country:** `[MANUAL CONFIRMATION REQUIRED]` (for all listed authors).
4. **Institutional Email Addresses & ORCID IDs (if used):** `[MANUAL CONFIRMATION REQUIRED]` (confirm whether to print institutional `.edu`/`.ac` emails rather than `@email.com` / `@gmail.com`).

---

## 3. Funding, Ethics, Conflict of Interest & AI-Use Disclosure (`MANUAL CONFIRMATION REQUIRED`)

1. **Funding / Grants / Financial Support:** `[MANUAL CONFIRMATION REQUIRED — confirm "none" or exact grant/scholarship numbers]`.
2. **Acknowledgments:** Beyond optional contributor credit for `advait2811` (`PR #1`), list any faculty advisors, course instructors, viva examiners, or peer reviewers with permission.
3. **Conflicts of Interest / Competing Interests:** `[MANUAL CONFIRMATION REQUIRED]`.
4. **IEEE AI-Generated Content / Tooling Disclosure Policy:**
   - **Repository Fact:** The system includes an optional, disabled-by-default AI explanation client (`GeminiProvider.java`, `GREEDYBREAKER_CHAT_ENABLED=false`) never invoked against live Gemini servers in verification tests.
   - **Manual Action Required:** Confirm your venue's mandatory statement disclosing whether AI assistance was used in code development, editing, or manuscript preparation.

---

## 4. Target Venue, Page Limits, Artifact URL & Git Freeze (`MANUAL CONFIRMATION REQUIRED`)

1. **Target IEEE Conference / Workshop Name, Track, Location, Dates, Page Limit & Copyright Notice:** `[MANUAL CONFIRMATION REQUIRED]` (e.g., `IEEE conference` documentclass options and `\IEEEpubid` camera-ready block if applicable).
2. **Repository Commit Freeze Choice (Critical Before Final Submission):**
   - **Current Local Working Tree (`db2a656` + uncommitted changes):** Contains both the **DOM Pipeline Visualizer (`/visualizer`)** and the **Task 1 minimized-counterexample forensic consistency fix** (`18` modified files + `8` untracked `frontend/src/` files + `6` `docs/PAPER_*.md` files), passing **`86` C++ + `60` Backend + `34` Frontend = `180 / 180` checks** locally (`scripts\test-linux.ps1`) and rebuilt Docker Compose.
   - **Pushed `origin/main` (`db2a656`, CI run `46579014094`):** Reflects the earlier pre-Visualizer, pre-forensic-fix snapshot (`84 / 57 / 28 = 169` tests).
   - **Decision Required:** Decide before submission whether to:
     - **(Option A — Strongly Recommended):** Commit and push the verified working tree (minimized-forensics fix + `/visualizer`), confirm remote GitHub Actions CI passes on that exact commit, tag the camera-ready artifact release, and report **`180 / 180` tests** + consistent minimized forensics + `/visualizer`; **OR**
     - **(Option B):** Report strictly committed `db2a656` (`169` tests, `9,855` frontend lines / `36` files) — **not recommended**, because pre-fix `db2a656` mixes unminimized `best_greedy` / `best_oracle` with minimized `minimal_instance` on `/explanation`, `/visualizer`, and React `ExperimentDetailPage`!
3. **Public Artifact Repository URL / Release Tag / Archived DOI (e.g., Zenodo / Software Heritage):** `[MANUAL CONFIRMATION REQUIRED]` after commit freeze.

---

## 5. Domain / Monetary Scope Sign-Off & Offline AI Boundary

- All `7` entries in [`data/currencies.json`](../data/currencies.json) carry explicit `verification_date: "2026-11-30"` citations against central bank and mint pages (`US Currency` / `Fed` / `US Mint`, `ECB`, `RBI`, `BoE` / `Royal Mint`, `BOJ` / `Japan Mint`, `Royal Mint Museum` + Pearson 2005, Kozen & Zaks 1994).
- Confirm keeping explicit cutoff date `2026-11-30` and scope notes (`USD` penny Nov 2025 circulating-strike cessation / Nov 2026 Common Cents note, `EUR 500` cessation of issuance April 2019, `INR 50 paise` legal-tender scope vs whole-rupee integer retail model, `INR 2000` May 2023 withdrawal, `BOJ 2000 yen` Series D, and `GBP_PRE_1971` Aug–Dec 1969 historical scope).
- Confirm live Google Gemini (`gemini-2.5-flash`) API latency/quality remains **`NOT MEASURED`** (verified strictly via HTTP mocks and deterministic `TemplateProvider` fallback).
