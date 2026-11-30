# GreedyBreaker Implementation Progress Log

Append-only chronological record of verified milestone tiers on branch `extraordinary-v3`, with real Linux Docker test outputs and microbenchmark measurements.

---

## Tier 0 — Phase 0 Evidence, Benchmark & Tamper-Rejection Verification

- **Summary of Verification & Code Hardening:**
  - Verified [`docs/PHASE0_REPORT.md`](PHASE0_REPORT.md) and [`docs/DEVIATIONS.md`](DEVIATIONS.md) are present and aligned.
  - Benchmarked `greedybreaker_cli` (`Release` Linux build) before P0.1 (`1679bd7`, parent of `e369885`) vs `HEAD` (`8131851`) on fixed `RANDOMIZED` (`seed=42`, `max_candidates=5000`, `dp_exact`) configurations across 5 timed runs:
    - `knapsack_01`: pre-P0.1 `89,170.0` eng inst/s (`56.07 ms`) vs `HEAD` `90,284.3` eng inst/s (`55.38 ms`, **1.01x**) — no slowdown.
    - `coin_change`: pre-P0.1 `150,477.5` eng inst/s (`32.80 ms`, `4935` evals) vs `HEAD` `186,408.9` eng inst/s (`26.82 ms`, `5000` evals, **1.24x faster**).
  - Hardened [`backend/src/main/java/com/greedybreaker/service/ExperimentService.java`](../backend/src/main/java/com/greedybreaker/service/ExperimentService.java) so `runExperiment` actively throws `EngineExecutionException` when engine-emitted `integrity_hash` or `result_digest` mismatches Java recomputation, and `reproduceExperiment` verifies stored `integrityHash` against freshly recomputed `expectedOrigIntegrity` as well as reproduction hashes.
  - Added [`backend/src/test/java/com/greedybreaker/unit/ExperimentServiceIntegrityTest.java`](../backend/src/test/java/com/greedybreaker/unit/ExperimentServiceIntegrityTest.java) and expanded [`ExperimentEndToEndIntegrationTest.java`](../backend/src/test/java/com/greedybreaker/integration/ExperimentEndToEndIntegrationTest.java) & [`ReproducibilityServiceTest.java`](../backend/src/test/java/com/greedybreaker/unit/ReproducibilityServiceTest.java) for `RANDOMIZED_SAMPLE`, `PARTIAL` early-stop (`ANY`), `TIMED_OUT` status mapping, seed sensitivity (`integrity_hash` + `result_digest`), and DB/engine hash tamper rejection.

- **Real Command Output (`powershell -ExecutionPolicy Bypass -File scripts\test-linux.ps1`):**
```text
=== [Linux Engine] Running CTest ===
53/53 Test #53: ForensicsTest.ForensicReportMatchesMinimizedInstanceNotUnminimizedCandidate .................   Passed    0.03 sec
100% tests passed, 0 tests failed out of 53
Total Test time (real) =   2.47 sec

=== [Linux Backend] Running Maven tests against Linux engine binary ===
Tests run: 11, Failures: 0, Errors: 0, Skipped: 0 -- ExperimentEndToEndIntegrationTest
Tests run: 3, Failures: 0, Errors: 0, Skipped: 0 -- ExperimentServiceIntegrityTest
Tests run: 41, Failures: 0, Errors: 0, Skipped: 0
BUILD SUCCESS (Total time: 31.213 s)

=== [Linux Frontend] Running npm ci, typecheck, lint, test, build ===
oxlint: Found 0 warnings and 0 errors (20 files, 207ms)
vitest: Test Files 2 passed (2), Tests 11 passed (11) (1.97s)
vite build: 37 modules transformed, built in 628ms
```
