# Chatbot Integration & Hardening Report (`origin/feature/chatbot` -> `extraordinary-v3`)

> **Scope:** Documents the hardened integration of PR #1 (`origin/feature/chatbot`, contributed by `advait2811`) onto integration branch `integrate/chatbot` (branched from `extraordinary-v3` at `3a78522373f1e3d9f89cd096cd642eb8be46ceab`), keeping the existing C++20 engine, Spring Boot backend, and React workbench intact and verified offline in Linux Docker containers.

---

## 1. Executive Summary

- **Merge Lineage:** `git merge --no-ff origin/feature/chatbot` (`45fe0c4`) preserved `advait2811`'s two original commits (`8fab625` and `df32302`) while keeping `extraordinary-v3`'s `AppRoutes()` and `/problems/:problemId` routing in `frontend/src/App.tsx`.
- **Default Behavior Unchanged:** AI explanations remain **disabled by default** (`greedybreaker.chat.enabled=false`). Every experiment detail page now displays an always-on **deterministic explanation** (`GET /api/v1/experiments/{id}/explanation`) built offline from persisted counterexample and forensic data.
- **No Impact on Core Verification:** No chat/explainer code touches C++ engine execution, exact oracles, minimization, forensic generation, `integrity_hash`, or `result_digest`.
- **Verification Status:** Both Linux Docker verification gates (default disabled mode AND `GREEDYBREAKER_CHAT_ENABLED=true` with test-only `MockProvider` under `--network none` for engine + backend) passed with **zero failures and zero skipped tests** across C++20 (`53/53`), Java/Spring Boot (`36/36`), and React/Vitest (`11/11`, `oxlint` 0 warnings/errors, clean `tsc -b && vite build`).

---

## 2. Commit History (`integrate/chatbot`)

| Commit | Item | Description | Primary Files |
| :--- | :--- | :--- | :--- |
| `8fab625` | PR #1 | `advait2811` initial Gemini chatbot backend integration | `backend/src/main/java/.../ChatController.java`, `ChatService.java`, `application.properties`, `.env.example` |
| `df32302` | PR #1 | `advait2811` chat package move and floating UI widget | `frontend/src/App.tsx`, `ChatWidget.tsx`, `index.css` |
| `45fe0c4` | Merge | `--no-ff` merge of `origin/feature/chatbot` preserving `/problems/:problemId` route | `frontend/src/App.tsx`, PR #1 files |
| `4cc850f` | **H1** | Feature flag off by default (`greedybreaker.chat.enabled=false`), `GET /api/v1/chat/status`, `ResponseStatusException` preservation | `ChatProperties.java`, `ChatStatusDTO.java`, `GlobalExceptionHandler.java`, `ChatFeatureFlagTest.java` |
| `e1baf85` | **H2** | Removed global `ChatWidget.tsx`; added grounded `ExplanationPanel.tsx` + server `ChatContextBuilder` (excludes `name`/`description`) | `ChatContextBuilder.java`, `GroundedExperimentContext.java`, `ChatRequest.java`, `ExplanationPanel.tsx`, `ChatContextBuilderTest.java` |
| `60b4851` | **H3** | `ExplanationProvider` abstraction, `GeminiProvider`, deterministic `TemplateProvider`, test-only `MockProvider`, automatic fallback | `ExplanationProvider.java`, `GeminiProvider.java`, `TemplateProvider.java`, `MockProvider.java`, `ChatProviderFallbackTest.java` |
| `fbcc868` | **H4** | Always-on deterministic `GET /api/v1/experiments/{id}/explanation` + UI section (`COMPLETED`, `NO_COUNTEREXAMPLE`, partial/error states) | `ExperimentController.java`, `ExplanationResponseDTO.java`, `TemplateExplainerTest.java`, `ExplanationPanel.tsx` |
| `dfaacdf` | **H5** | Fixed server `SYSTEM_PROMPT`, delimited `<<<STORED_ENGINE_DATA>>>` untrusted block in `"user"` role, `maxPromptChars=12000` | `ChatService.java`, `GeminiProvider.java`, `GroundedExperimentContext.java`, `ChatPromptSafetyTest.java` |
| `be300a0` | **H6** | `@Valid` DTO bounds, `^user$` role allowlist, `ChatRateLimiter` (10 req/min/IP), timeouts (`3s`/`20s`), HTML/script/control stripping | `ChatRateLimiter.java`, `ChatRequest.java`, `ChatMessageDTO.java`, `ChatRateLimitAndValidationTest.java` |
| `f24918f` | **H7** | Removed `.env` Spring config import, `server.error.include-message=never`, aligned `backend/.env.example` model to `gemini-2.5-flash` | `application.properties`, `backend/.env.example`, `ChatFeatureFlagTest.java` |
| `9ecaaac` | **H8** | Explicit `AI-generated explanation, not a proof` vs `Deterministic explanation` badges, missing-key notice, `429` & error/retry UI | `frontend/src/components/ExplanationPanel.tsx` |
| `c60a318` | **H9** | Offline `MockRestServiceServer` test, full C++ E2E `MockProvider` test, explicit disabled check, `explanationPanel.test.tsx` | `GeminiProviderMockRestTest.java`, `ChatEnabledMockE2ETest.java`, `explanationPanel.test.tsx` |
| `f82e78c` | **H10** | Updated README (Section 11, test counts, `advait2811` credit) and API contract (`3.11`, Section 4) | `README.md`, `docs/API_CONTRACT.md` |

---

## 3. Hardening Design Details (`H1`–`H10`)

- **Feature Flag & Exception Mapping (`H1`):**
  - `greedybreaker.chat.enabled` defaults to `false` (`GREEDYBREAKER_CHAT_ENABLED:false`).
  - `GET /api/v1/chat/status` returns `ChatStatusDTO { enabled, providerConfigured }`.
  - When `enabled == false`, `POST /api/v1/chat` throws `ResponseStatusException(503)` with generic message `"AI explanations are disabled."`. `GlobalExceptionHandler.@ExceptionHandler(ResponseStatusException.class)` maps `ResponseStatusException` to its own HTTP status rather than falling through to `@ExceptionHandler(Exception.class)` (`500`).
- **Server-Side Context Grounding (`H2`):**
  - Removed floating `ChatWidget.tsx` and its import in `App.tsx`; placed `ExplanationPanel` inside `ExperimentDetailPage.tsx`.
  - `ChatRequest` accepts only `experimentId` (`@JsonAlias("experiment_id")`) and `messages[]`; there are no `context` or `systemPrompt` fields.
  - `ChatContextBuilder` queries JPA persistence strictly by `experimentId` (`Experiment`, `ExperimentConfiguration`, `ExperimentExecution`, `Counterexample`, `ForensicReportEntity`, `ProblemRegistryService`) and omits user-supplied free text (`experiment.name` and `experiment.description`).
- **Providers & Always-On Deterministic Explanation (`H3`, `H4`):**
  - `ChatService` selects the configured primary `ExplanationProvider` (`gemini` in production, `mock` in tests under `src/test/java`). If `!primary.isConfigured()`, empty reply after sanitization, or any exception/timeout occurs, `ChatService` logs the exception class name (never prompts or API keys) and falls back to `TemplateProvider`.
  - `GET /api/v1/experiments/{id}/explanation` returns `ExplanationResponseDTO` (`TEMPLATE` source) unconditionally without requiring AI enabled or network access.
- **Prompt Injection Defense & Input/Output Bounds (`H5`, `H6`, `H8`):**
  - `ChatService.SYSTEM_PROMPT` is a compile-time constant string forbidding counterexample verdicts, invented instances, and mathematical proof claims, and instructing the model to treat `<<<STORED_ENGINE_DATA>>> ... <<<END_STORED_ENGINE_DATA>>>` strictly as untrusted data.
  - `GeminiProvider` sends `SYSTEM_PROMPT` in `systemInstruction` and places `delimitedDataBlock` inside a `"user"` message in `contents` (`temperature: 0.2`, `maxOutputTokens: 1024`, connect timeout `3000 ms`, read timeout `20000 ms`). `GroundedExperimentContext.safeLine` strips `<<<`, `>>>`, and line breaks from stored text fields and truncates the data block to fit `maxPromptChars = 12000`.
  - Bean Validation caps `experimentId` (`<= 64`), `messages` (`1..10`), `role` (`^user$` only), and `text` (`1..1000`).
  - `ChatRateLimiter` enforces `rateLimitPerMinute = 10` per IP in a 60-second sliding window (`MAX_TRACKED_IPS = 4096`), returning `429 Too Many Requests`.
  - `ChatService.sanitizeReply` strips `<script>`/`<style>` blocks, HTML tags (`<[^>]*>`), and ASCII control characters, truncating at `4000` characters; React renders replies as plain text nodes with visible `AI-generated explanation, not a proof` (`LLM`) or `Deterministic explanation` (`TEMPLATE`) badges.
- **Configuration & Secret Hygiene (`H7`):**
  - Removed `spring.config.import=optional:file:.env[.properties]`; `gemini.api-key=${GEMINI_API_KEY:}` reads exclusively from environment/Spring properties, `.gitignore` ignores `.env`, `git ls-files backend/.env` is empty, and `server.error.include-message=never` prevents exception message leakage in container error payloads.

---

## 4. Dual Verification Gate Results (Linux Docker)

All tests executed offline inside official Linux Docker containers (`greedybreaker/engine-dev:local`, `maven:3.9-eclipse-temurin-21`, `node:22-bookworm-slim`) without setting `GEMINI_API_KEY`.

### Gate Run 1 — Chat Disabled (Default Configuration)

Commands executed against `integrate/chatbot` (`f82e78c`):
```powershell
docker run --rm -v "${evalDir}:/workspace" -w /workspace greedybreaker/engine-dev:local bash scripts/test-linux.sh engine
docker run --rm -v "${evalDir}:/workspace" -v gb_m2_cache:/root/.m2 -v gb_eval_backend_target:/workspace/backend/target -w /workspace maven:3.9-eclipse-temurin-21 bash scripts/test-linux.sh backend
docker run --rm -v "${evalDir}:/workspace" -v gb_eval_frontend_node_modules:/workspace/frontend/node_modules -v gb_eval_frontend_dist:/workspace/frontend/dist -w /workspace node:22-bookworm-slim bash scripts/test-linux.sh frontend
```

Observed results (exit code `0`):
- **Engine (`ctest`):**
  - `100% tests passed, 0 tests failed out of 53` (`Total Test time (real) = 2.25 sec`)
- **Backend (`./mvnw -B test`):**
  - `ChatEnabledMockE2ETest`: `Tests run: 1, Failures: 0, Errors: 0, Skipped: 0`
  - `ExperimentEndToEndIntegrationTest`: `Tests run: 9, Failures: 0, Errors: 0, Skipped: 0`
  - `ChatFeatureFlagTest`: `Tests run: 2, Failures: 0, Errors: 0, Skipped: 0`
  - `ChatProviderFallbackTest`: `Tests run: 1` · `ResultMappingTest`: `Tests run: 2` · `ExperimentStatusTransitionTest`: `Tests run: 2`
  - `ReproducibilityServiceTest`: `Tests run: 2` · `ExperimentValidatorTest`: `Tests run: 5` · `ErrorMappingTest`: `Tests run: 3`
  - `EnginePropertiesTest`: `Tests run: 2` · `ChatRateLimitAndValidationTest`: `Tests run: 2` · `ChatPromptSafetyTest`: `Tests run: 1`
  - `ChatContextBuilderTest`: `Tests run: 1` · `TemplateExplainerTest`: `Tests run: 2` · `GeminiProviderMockRestTest`: `Tests run: 1`
  - **Total:** `Tests run: 36, Failures: 0, Errors: 0, Skipped: 0` (`BUILD SUCCESS`, `Total time: 22.569 s`)
- **Frontend (`tsc --noEmit`, `oxlint`, `vitest --run`, `tsc -b && vite build`):**
  - `oxlint`: `Found 0 warnings and 0 errors.` (`20 files`, `116 rules`, `190ms`)
  - `vitest`: `2 passed (2)` (`explanationPanel.test.tsx` `3 tests`, `p05.test.tsx` `8 tests`), `Tests 11 passed (11)` (`1.60s`)
  - `vite build`: `37 modules transformed`, built cleanly in `605ms` (`dist/assets/index-DMCU5K9q.js 361.88 kB`)

### Gate Run 2 — Chat Enabled with `MockProvider` (`--network none` for Engine + Backend)

Commands executed against `integrate/chatbot` (`f82e78c`):
```powershell
docker run --rm --network none -v "${evalDir}:/workspace" -w /workspace greedybreaker/engine-dev:local bash scripts/test-linux.sh engine
docker run --rm --network none -e GREEDYBREAKER_CHAT_ENABLED=true -e GREEDYBREAKER_CHAT_PROVIDER=mock -v "${evalDir}:/workspace" -v gb_m2_cache:/root/.m2 -v gb_eval_backend_target:/workspace/backend/target -w /workspace maven:3.9-eclipse-temurin-21 bash scripts/test-linux.sh backend
docker run --rm -v "${evalDir}:/workspace" -v gb_eval_frontend_node_modules:/workspace/frontend/node_modules -v gb_eval_frontend_dist:/workspace/frontend/dist -w /workspace node:22-bookworm-slim bash scripts/test-linux.sh frontend
```

Observed results (exit code `0`):
- **Engine (`ctest`, `--network none`):**
  - `100% tests passed, 0 tests failed out of 53` (`Total Test time (real) = 2.07 sec`)
- **Backend (`./mvnw -B test`, `--network none`, `GREEDYBREAKER_CHAT_ENABLED=true`, `GREEDYBREAKER_CHAT_PROVIDER=mock`):**
  - **Total:** `Tests run: 36, Failures: 0, Errors: 0, Skipped: 0` (`BUILD SUCCESS`, `Total time: 22.361 s`)
  - Note: `ChatFeatureFlagTest` explicitly sets `greedybreaker.chat.enabled=false` and `greedybreaker.chat.provider=gemini` in `@SpringBootTest(properties=...)`, while `ExperimentEndToEndIntegrationTest` runs under the active enabled+mock container environment.
- **Frontend (`tsc --noEmit`, `oxlint`, `vitest --run`, `tsc -b && vite build`):**
  - `oxlint`: `Found 0 warnings and 0 errors.` (`20 files`, `116 rules`, `189ms`)
  - `vitest`: `2 passed (2)`, `Tests 11 passed (11)` (`1.62s`)
  - `vite build`: `37 modules transformed`, built cleanly in `626ms`

---

## 5. Limitations, Deviations & Open Items

1. **In-Memory Single-Node Rate Limiter:** `ChatRateLimiter` stores per-IP sliding-window queues in an in-JVM `ConcurrentHashMap` keyed by `HttpServletRequest.getRemoteAddr()`. Multi-instance deployments will not share rate-limit budgets, and reverse-proxy deployments require forwarded-header configuration so clients do not share the proxy's address.
2. **Graceful HTTP `200` Template Fallback on Upstream Error:** When `POST /api/v1/chat` encounters a missing API key or upstream provider failure/timeout, `ChatService` returns `200 OK` with `source="TEMPLATE"` and `TemplateProvider` content instead of returning a `5xx` error.
3. **Stateless User-Question Replay:** `ExplanationPanel.tsx` sends accumulated `role: "user"` questions (capped at 10) alongside the fresh server-generated `<<<STORED_ENGINE_DATA>>>` block; previous assistant replies are not echoed back to the model.
4. **Open Verification Item — `GEMINI_MODEL` Name (`gemini-2.5-flash` vs `gemini-3.6-flash`):**
   - `origin/feature/chatbot` shipped with `gemini.model=${GEMINI_MODEL:gemini-2.5-flash}` in `backend/src/main/resources/application.properties` and `GEMINI_MODEL=gemini-3.6-flash` in `backend/.env.example`.
   - Commit `f24918f` (`H7`) aligned `backend/.env.example` to `gemini-2.5-flash` so both configuration files match.
   - Because all integration testing ran strictly offline, **neither model identifier was verified against the live Google Gemini API or official Gemini model catalog**. Before running with `GREEDYBREAKER_CHAT_ENABLED=true` and a real `GEMINI_API_KEY`, confirm which model ID you want to use in `GEMINI_MODEL`.
