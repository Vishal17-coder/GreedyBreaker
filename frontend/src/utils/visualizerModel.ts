import type {
  CounterexampleDTO,
  CreateExperimentRequest,
  EngineGreedyResult,
  EngineOracleResult,
  EngineTraceStep,
  ExperimentDetail,
  ExperimentSummary,
  ExplanationResponse,
  ForensicReport,
  ProblemMetadata,
  ProblemType,
  ExecutionResult,
  ValidationResult,
  ApiError,
} from '../types';
import { formatMs, formatNumber, formatValue } from './format';

export type PipelineStageId =
  | 'input'
  | 'validation'
  | 'selection'
  | 'greedy'
  | 'oracle'
  | 'comparison'
  | 'counterexample'
  | 'summary';

export type StageVisualStatus =
  | 'pending'
  | 'running'
  | 'success'
  | 'failure'
  | 'warning'
  | 'skipped';

export interface SpaceFieldDef {
  key: string;
  label: string;
  hint: string;
  minBound: number;
  maxBound: number;
}

export interface ApiLogEntry {
  id: string;
  timestamp: string;
  method: 'GET' | 'POST';
  endpoint: string;
  stage: PipelineStageId;
  status: number;
  ok: boolean;
  durationMs: number;
  requestPayload?: unknown;
  responsePayload?: unknown;
}

export interface StageNodeModel {
  id: PipelineStageId;
  index: number;
  code: string;
  title: string;
  shortTitle: string;
  status: StageVisualStatus;
  statusLabel: string;
  durationText: string | null;
  summaryText: string;
  explanation: string;
  inputLabel: string;
  inputData: unknown;
  outputLabel: string;
  outputData: unknown;
  technicalNotes: string[];
  endpointHint: string;
}

export interface ElementDiffRow {
  label: string;
  detail: string;
  greedyCount: number;
  optimalCount: number | null;
  status: 'both' | 'greedy_only' | 'optimal_only' | 'neither' | 'untracked';
}

export interface PipelineInputSnapshot {
  experimentId?: string;
  sourceMode: 'live' | 'loaded';
  request: CreateExperimentRequest;
  createdSummary: ExperimentSummary | null;
  validationResult: ValidationResult | null;
  validationErrorPayload: ApiError | null;
  validateRttMs: number | null;
  createRttMs: number | null;
  runRttMs: number | null;
  problemMetadata: ProblemMetadata | null;
  executionResult: ExecutionResult | null;
  counterexample: CounterexampleDTO | null;
  forensics: ForensicReport | null;
  explanation: ExplanationResponse | null;
  loadedDetail: ExperimentDetail | null;
  activeHttpStage: PipelineStageId | null;
  errorStage: PipelineStageId | null;
  errorMessage: string | null;
}

export function defaultSearchSpaceForProblem(
  problemType: ProblemType
): Record<string, { min: number; max: number }> {
  switch (problemType) {
    case 'coin_change':
      return {
        denomination_count: { min: 3, max: 3 },
        denomination_range: { min: 1, max: 5 },
        target_range: { min: 1, max: 12 },
      };
    case 'knapsack_01':
    case 'fractional_knapsack':
      return {
        item_count: { min: 2, max: 4 },
        weight_range: { min: 1, max: 12 },
        value_range: { min: 1, max: 30 },
        capacity_range: { min: 4, max: 12 },
      };
    case 'activity_selection':
      return {
        activity_count: { min: 3, max: 5 },
        time_range: { min: 0, max: 12 },
        duration_range: { min: 1, max: 8 },
      };
    case 'huffman_coding':
      return {
        symbol_count: { min: 4, max: 6 },
        frequency_range: { min: 5, max: 40 },
      };
    case 'set_cover':
      return {
        universe_size: { min: 6, max: 6 },
        subset_count: { min: 3, max: 4 },
        subset_size_range: { min: 2, max: 4 },
      };
    case 'bin_packing':
      return {
        item_count: { min: 6, max: 6 },
        size_range: { min: 2, max: 5 },
        capacity_range: { min: 10, max: 10 },
      };
  }
}

export function getSpaceFieldDefs(problemType: ProblemType): SpaceFieldDef[] {
  switch (problemType) {
    case 'coin_change':
      return [
        { key: 'denomination_count', label: 'Denomination Count (K)', hint: 'Coins per candidate (1..50)', minBound: 1, maxBound: 50 },
        { key: 'denomination_range', label: 'Denomination Value Range', hint: 'Coin values (1..100,000)', minBound: 1, maxBound: 100000 },
        { key: 'target_range', label: 'Target Amount Range (T)', hint: 'Target sum (1..100,000)', minBound: 1, maxBound: 100000 },
      ];
    case 'knapsack_01':
    case 'fractional_knapsack':
      return [
        { key: 'item_count', label: 'Item Count (N)', hint: 'Items per instance (1..50)', minBound: 1, maxBound: 50 },
        { key: 'weight_range', label: 'Weight Range (w)', hint: 'Item weights (1..100,000)', minBound: 1, maxBound: 100000 },
        { key: 'value_range', label: 'Value Range (v)', hint: 'Item values (1..100,000)', minBound: 1, maxBound: 100000 },
        { key: 'capacity_range', label: 'Capacity Range (W)', hint: 'Knapsack limit (1..100,000)', minBound: 1, maxBound: 100000 },
      ];
    case 'activity_selection':
      return [
        { key: 'activity_count', label: 'Activity Count (N)', hint: 'Intervals per candidate (1..50)', minBound: 1, maxBound: 50 },
        { key: 'time_range', label: 'Start Time Range', hint: 'Earliest start (0..100,000)', minBound: 0, maxBound: 100000 },
        { key: 'duration_range', label: 'Duration Range', hint: 'Interval length (1..100,000)', minBound: 1, maxBound: 100000 },
      ];
    case 'huffman_coding':
      return [
        { key: 'symbol_count', label: 'Symbol Count (N)', hint: 'Distinct symbols (2..14)', minBound: 2, maxBound: 14 },
        { key: 'frequency_range', label: 'Frequency Range', hint: 'Weights (1..100,000)', minBound: 1, maxBound: 100000 },
      ];
    case 'set_cover':
      return [
        { key: 'universe_size', label: 'Universe Size |U|', hint: 'Elements 0..U-1 (2..20)', minBound: 2, maxBound: 20 },
        { key: 'subset_count', label: 'Subset Count (M)', hint: 'Subsets per candidate (2..16)', minBound: 2, maxBound: 16 },
        { key: 'subset_size_range', label: 'Subset Size Range', hint: 'Elements per subset (1..20)', minBound: 1, maxBound: 20 },
      ];
    case 'bin_packing':
      return [
        { key: 'item_count', label: 'Item Count (N)', hint: 'Items per instance (2..16)', minBound: 2, maxBound: 16 },
        { key: 'size_range', label: 'Item Size Range', hint: 'Item sizes (1..1000)', minBound: 1, maxBound: 1000 },
        { key: 'capacity_range', label: 'Bin Capacity Range (C)', hint: 'Capacity >= size.min (1..1000)', minBound: 1, maxBound: 1000 },
      ];
  }
}

export function classifyStepAction(
  step: EngineTraceStep
): 'selected' | 'rejected' | 'override' | 'neutral' {
  const act = step.action_description.toLowerCase();
  if (act.includes('feasibility failure') || act.startsWith('skipped') || act.includes('failed')) {
    return 'rejected';
  }
  if (act.includes('override')) {
    return 'override';
  }
  if (
    act.startsWith('selected') ||
    act.startsWith('scheduled') ||
    act.startsWith('placed') ||
    act.startsWith('merged') ||
    act.startsWith('split')
  ) {
    return 'selected';
  }
  return 'neutral';
}

export function buildElementComparison(
  problemType: ProblemType,
  instance: Record<string, unknown> | null | undefined,
  greedy: EngineGreedyResult | null | undefined,
  oracle: EngineOracleResult | null | undefined
): ElementDiffRow[] {
  if (!instance || typeof instance !== 'object') return [];

  const gSel = Array.isArray(greedy?.items_selected) ? greedy.items_selected : [];
  const oSel = Array.isArray(oracle?.items_selected) ? oracle.items_selected : [];
  const oracleHasSelection = oSel.length > 0;

  const countMap = (arr: number[]) => {
    const m = new Map<number, number>();
    for (const v of arr) {
      m.set(v, (m.get(v) ?? 0) + 1);
    }
    return m;
  };

  const gCounts = countMap(gSel);
  const oCounts = countMap(oSel);

  if (problemType === 'coin_change') {
    const denoms = Array.isArray(instance.denominations) ? (instance.denominations as number[]) : [];
    const target = instance.target;
    return denoms.map(d => {
      const gc = gCounts.get(d) ?? 0;
      const oc = oracleHasSelection ? (oCounts.get(d) ?? 0) : null;
      const status: ElementDiffRow['status'] =
        oc === null
          ? 'untracked'
          : gc > 0 && oc > 0
            ? 'both'
            : gc > 0
              ? 'greedy_only'
              : oc > 0
                ? 'optimal_only'
                : 'neither';
      return {
        label: `Coin ${d}`,
        detail: `Denomination ${d} for target ${String(target ?? '?')}`,
        greedyCount: gc,
        optimalCount: oc,
        status,
      };
    });
  }

  if (problemType === 'knapsack_01' || problemType === 'fractional_knapsack') {
    const items = Array.isArray(instance.items)
      ? (instance.items as Array<{ id: number; value: number; weight: number }>)
      : [];
    return items.map(it => {
      const gc = gCounts.get(it.id) ?? 0;
      const oc = oracleHasSelection ? (oCounts.get(it.id) ?? 0) : null;
      const density = it.weight > 0 ? (it.value / it.weight).toFixed(3) : '∞';
      const status: ElementDiffRow['status'] =
        oc === null
          ? 'untracked'
          : gc > 0 && oc > 0
            ? 'both'
            : gc > 0
              ? 'greedy_only'
              : oc > 0
                ? 'optimal_only'
                : 'neither';
      return {
        label: `Item #${it.id}`,
        detail: `v=${it.value}, w=${it.weight} (ratio=${density})`,
        greedyCount: gc,
        optimalCount: oc,
        status,
      };
    });
  }

  if (problemType === 'activity_selection') {
    const acts = Array.isArray(instance.activities)
      ? (instance.activities as Array<{ id: number; start_time: number; finish_time: number; duration?: number }>)
      : [];
    return acts.map(a => {
      const gc = gCounts.get(a.id) ?? 0;
      const oc = oracleHasSelection ? (oCounts.get(a.id) ?? 0) : null;
      const dur = a.duration ?? a.finish_time - a.start_time;
      const status: ElementDiffRow['status'] =
        oc === null
          ? 'untracked'
          : gc > 0 && oc > 0
            ? 'both'
            : gc > 0
              ? 'greedy_only'
              : oc > 0
                ? 'optimal_only'
                : 'neither';
      return {
        label: `Activity #${a.id}`,
        detail: `[${a.start_time}, ${a.finish_time}] (len=${dur})`,
        greedyCount: gc,
        optimalCount: oc,
        status,
      };
    });
  }

  if (problemType === 'set_cover') {
    const subsets = Array.isArray(instance.subsets)
      ? (instance.subsets as Array<{ id: number; elements: number[] }>)
      : [];
    return subsets.map(s => {
      const gc = gCounts.get(s.id) ?? 0;
      const oc = oracleHasSelection ? (oCounts.get(s.id) ?? 0) : null;
      const status: ElementDiffRow['status'] =
        oc === null
          ? 'untracked'
          : gc > 0 && oc > 0
            ? 'both'
            : gc > 0
              ? 'greedy_only'
              : oc > 0
                ? 'optimal_only'
                : 'neither';
      return {
        label: `Subset #${s.id}`,
        detail: `{${(s.elements ?? []).join(', ')}}`,
        greedyCount: gc,
        optimalCount: oc,
        status,
      };
    });
  }

  if (problemType === 'bin_packing') {
    const items = Array.isArray(instance.items)
      ? (instance.items as Array<{ id: number; size: number }>)
      : [];
    const cap = instance.bin_capacity;
    return items.map(it => {
      const gc = gCounts.get(it.id) ?? 0;
      const oc = oracleHasSelection ? (oCounts.get(it.id) ?? 0) : null;
      return {
        label: `Item #${it.id}`,
        detail: `size=${it.size} / capacity=${String(cap ?? '?')}`,
        greedyCount: gc,
        optimalCount: oc,
        status: oc === null ? 'untracked' : gc > 0 && oc > 0 ? 'both' : gc > 0 ? 'greedy_only' : oc > 0 ? 'optimal_only' : 'neither',
      };
    });
  }

  if (problemType === 'huffman_coding') {
    const syms = Array.isArray(instance.symbols)
      ? (instance.symbols as Array<{ id: number; symbol: string; frequency: number }>)
      : [];
    return syms.map(sym => ({
      label: sym.symbol || `Sym #${sym.id}`,
      detail: `freq=${sym.frequency}`,
      greedyCount: 1,
      optimalCount: null,
      status: 'untracked',
    }));
  }

  return [];
}

export function buildPipelineModel(snap: PipelineInputSnapshot): StageNodeModel[] {
  const {
    request,
    createdSummary,
    validationResult,
    validationErrorPayload,
    validateRttMs,
    createRttMs,
    runRttMs,
    problemMetadata,
    executionResult,
    counterexample,
    forensics,
    explanation,
    loadedDetail,
    activeHttpStage,
    errorStage,
    errorMessage,
  } = snap;

  const sr = executionResult?.search_result ?? null;
  const effStatus = executionResult?.status ?? loadedDetail?.status ?? createdSummary?.status ?? validationResult?.status ?? null;
  const isInvalid =
    (validationResult !== null && !validationResult.is_valid) ||
    effStatus === 'INVALID' ||
    errorStage === 'validation';

  const hasRun = sr !== null || (loadedDetail !== null && effStatus !== 'CREATED' && effStatus !== 'VALID' && effStatus !== 'INVALID' && effStatus !== 'VALIDATING');
  const hasCx = Boolean(sr?.has_counterexample || counterexample?.has_counterexample || loadedDetail?.summary?.has_counterexample);
  const terminalIssue =
    effStatus === 'FAILED' || effStatus === 'TIMED_OUT' || effStatus === 'CANCELLED' || errorStage === 'greedy';

  const stageRunning = (id: PipelineStageId) => activeHttpStage === id;

  // Stage 1: INPUT
  const s1Status: StageVisualStatus = stageRunning('input')
    ? 'running'
    : errorStage === 'input'
      ? 'failure'
      : createdSummary || loadedDetail
        ? 'success'
        : 'pending';

  // Stage 2: INPUT VALIDATION
  const s2Status: StageVisualStatus = stageRunning('validation')
    ? 'running'
    : isInvalid
      ? 'failure'
      : validationResult?.is_valid || (loadedDetail && loadedDetail.status !== 'CREATED')
        ? validationResult && validationResult.warnings.length > 0
          ? 'warning'
          : 'success'
        : 'pending';

  // Stage 3: ALGORITHM SELECTION
  const s3Status: StageVisualStatus = stageRunning('selection')
    ? 'running'
    : isInvalid
      ? 'skipped'
      : hasRun || validationResult?.is_valid
        ? 'success'
        : 'pending';

  // Stage 4: GREEDY EXECUTION
  const s4Status: StageVisualStatus = stageRunning('greedy')
    ? 'running'
    : isInvalid
      ? 'skipped'
      : terminalIssue && !sr
        ? 'failure'
        : sr
          ? sr.best_greedy?.feasible === false
            ? 'failure'
            : hasCx
              ? 'warning'
              : 'success'
          : hasRun
            ? 'warning'
            : 'pending';

  // Stage 5: OPTIMAL ORACLE CALCULATION
  const s5Status: StageVisualStatus = stageRunning('oracle') || stageRunning('greedy')
    ? 'running'
    : isInvalid
      ? 'skipped'
      : terminalIssue && !sr
        ? 'failure'
        : sr
          ? sr.best_oracle?.confidence === 'APPROXIMATION'
            ? 'warning'
            : 'success'
          : hasRun
            ? 'warning'
            : 'pending';

  // Stage 6: RESULT COMPARISON
  const s6Status: StageVisualStatus = stageRunning('greedy')
    ? 'running'
    : isInvalid
      ? 'skipped'
      : terminalIssue && !sr
        ? 'failure'
        : sr
          ? hasCx
            ? 'failure'
            : effStatus === 'SEARCH_INCOMPLETE'
              ? 'warning'
              : 'success'
          : hasRun
            ? 'warning'
            : 'pending';

  // Stage 7: COUNTEREXAMPLE DETECTION
  const s7Status: StageVisualStatus = stageRunning('greedy')
    ? 'running'
    : isInvalid
      ? 'skipped'
      : terminalIssue && !sr
        ? 'failure'
        : sr
          ? hasCx
            ? 'failure'
            : effStatus === 'SEARCH_INCOMPLETE'
              ? 'warning'
              : 'success'
          : hasRun
            ? 'warning'
            : 'pending';

  // Stage 8: EXPERIMENT SUMMARY
  const s8Status: StageVisualStatus = stageRunning('greedy')
    ? 'running'
    : errorStage === 'input' || errorStage === 'validation'
      ? 'failure'
      : terminalIssue && !sr
        ? 'failure'
        : effStatus === 'COMPLETED'
          ? 'failure'
          : effStatus === 'NO_COUNTEREXAMPLE'
            ? 'success'
            : effStatus === 'SEARCH_INCOMPLETE'
              ? 'warning'
              : effStatus === 'TIMED_OUT' || effStatus === 'FAILED'
                ? 'failure'
                : 'pending';

  const statusText = (s: StageVisualStatus, custom?: string) => {
    if (custom) return custom;
    switch (s) {
      case 'running':
        return 'PROCESSING';
      case 'success':
        return 'PASSED';
      case 'failure':
        return 'FAILED';
      case 'warning':
        return 'ATTENTION';
      case 'skipped':
        return 'SKIPPED';
      default:
        return 'PENDING';
    }
  };

  const stratLabel =
    problemMetadata?.strategies.find(s => s.id === (sr?.strategy_id ?? request.strategy_id))?.name ??
    (sr?.strategy_id ?? request.strategy_id);
  const oracleMeta = problemMetadata?.oracles.find(o => o.id === (sr?.oracle_id ?? request.oracle_id));
  const oracleLabel = oracleMeta?.name ?? (sr?.oracle_id ?? request.oracle_id);

  const v = counterexample?.final_verification ?? sr?.best_verification ?? null;
  const gMetrics = sr?.best_greedy?.metrics ?? null;
  const oMetrics = sr?.best_oracle?.metrics ?? null;
  const evaluated = sr?.instances_evaluated ?? loadedDetail?.summary?.instances_evaluated ?? 0;
  const cxCount = sr?.counterexamples_found ?? loadedDetail?.summary?.counterexamples_count ?? 0;

  return [
    {
      id: 'input',
      index: 0,
      code: '01',
      title: 'Input Configuration',
      shortTitle: 'Input',
      status: s1Status,
      statusLabel: statusText(s1Status, s1Status === 'success' ? 'PERSISTED' : undefined),
      durationText: createRttMs != null ? formatMs(createRttMs) : null,
      summaryText:
        createdSummary || loadedDetail
          ? `Experiment ${(createdSummary?.id ?? loadedDetail?.id) || ''} stored for ${request.problem_type}.`
          : `Ready to submit ${request.problem_type} specification to Spring Boot.`,
      explanation:
        'POST /api/v1/experiments persists the problem family, strategy_id, oracle_id, search mode/strategy, budget bounds, and search_space JSON in H2/JPA in status CREATED.',
      inputLabel: 'CreateExperimentRequest (Client → Backend)',
      inputData: request,
      outputLabel: 'ExperimentSummaryDTO (Backend Response)',
      outputData: createdSummary ?? loadedDetail ?? { status: 'Not yet submitted' },
      technicalNotes: [
        'Bean Validation checks required fields, numeric bounds (random_seed >= 0, max_candidates <= 10,000,000, max_time_ms <= 300,000), and search_space object structure before persisting.',
        `Search space bounds configured for ${request.problem_type}.`,
      ],
      endpointHint: 'POST /api/v1/experiments',
    },
    {
      id: 'validation',
      index: 1,
      code: '02',
      title: 'Input Validation',
      shortTitle: 'Validation',
      status: s2Status,
      statusLabel: statusText(s2Status, isInvalid ? 'REJECTED (422)' : s2Status === 'success' ? 'VALID' : undefined),
      durationText: validateRttMs != null ? formatMs(validateRttMs) : null,
      summaryText: validationResult
        ? validationResult.is_valid
          ? `Valid search space. Estimated space: ${formatNumber(validationResult.estimated_space_size)} candidates.`
          : `Rejected with ${validationResult.validation_errors.length} validation error(s).`
        : errorStage === 'validation'
          ? errorMessage || 'Validation rejected input.'
          : s2Status === 'success'
            ? 'Configuration passed ExperimentValidator checks before execution.'
            : 'Pending validation via ExperimentValidator.',
      explanation:
        'ExperimentValidator verifies system ceilings, registry strategy_id/oracle_id compatibility, range monotonicity (min <= max), cross-field constraints, and estimates combinatorial space cardinality.',
      inputLabel: 'Validated Configuration',
      inputData: {
        experiment_id: createdSummary?.id ?? loadedDetail?.id ?? 'draft',
        problem_type: request.problem_type,
        strategy_id: request.strategy_id,
        oracle_id: request.oracle_id,
        strategy: request.strategy,
        search_space: request.search_space,
      },
      outputLabel: 'ValidationResultDTO (200 / 422)',
      outputData: validationResult ?? validationErrorPayload ?? { status: effStatus ?? 'PENDING' },
      technicalNotes: [
        'EXHAUSTIVE strategy is rejected by backend if estimated_space_size exceeds 10^12 candidates.',
        'Cross-field checks prevent impossible ranges (e.g., Bin Packing capacity < size.min or Set Cover subset_size.min > universe_size.max).',
      ],
      endpointHint: 'POST /api/v1/experiments/{id}/validate',
    },
    {
      id: 'selection',
      index: 2,
      code: '03',
      title: 'Algorithm Selection',
      shortTitle: 'Algorithms',
      status: s3Status,
      statusLabel: statusText(s3Status, s3Status === 'success' ? 'DISPATCHED' : undefined),
      durationText: null,
      summaryText: `Heuristic "${stratLabel}" paired with "${oracleLabel}" under ${request.strategy}/${request.mode}.`,
      explanation:
        'Spring Boot builds EngineSearchConfigDTO ("schema_version": "2.0") and dispatches command "search" to C++ greedybreaker_cli, where SearchEngine::run resolves independent greedy & exact oracle implementations.',
      inputLabel: 'ProblemRegistry & Strategy Dispatch',
      inputData: {
        problem_type: request.problem_type,
        objective: problemMetadata?.objective ?? 'MINIMIZE / MAXIMIZE',
        strategy_id: sr?.strategy_id ?? request.strategy_id,
        oracle_id: sr?.oracle_id ?? request.oracle_id,
        mode: request.mode,
        strategy: request.strategy,
        random_seed: request.random_seed,
      },
      outputLabel: 'Selected Solver Pair',
      outputData: {
        greedy_heuristic: stratLabel,
        exact_oracle: oracleLabel,
        oracle_confidence: sr?.best_oracle?.confidence ?? oracleMeta?.confidence ?? 'EXACT',
        integrity_hash_expected: sr?.integrity_hash ?? loadedDetail?.summary?.integrity_hash ?? null,
      },
      technicalNotes: [
        'Exact oracles are strictly isolated from greedy decision logic across all 7 C++ problem modules.',
        'ReproducibilityService independently recomputes SHA-256 integrity_hash over canonical sorted JSON to verify configuration fidelity.',
      ],
      endpointHint: 'GET /api/v1/problems + POST /api/v1/experiments/{id}/run',
    },
    {
      id: 'greedy',
      index: 3,
      code: '04',
      title: 'Greedy Algorithm Execution',
      shortTitle: 'Greedy Exec',
      status: s4Status,
      statusLabel: statusText(
        s4Status,
        s4Status === 'warning'
          ? 'SUBOPTIMAL'
          : s4Status === 'failure'
            ? sr
              ? 'INFEASIBLE'
              : 'ERROR'
            : s4Status === 'success'
              ? 'EXECUTED'
              : undefined
      ),
      durationText: gMetrics ? formatMs(gMetrics.execution_time_ms) : null,
      summaryText: sr?.best_greedy
        ? `Witness value: ${formatValue(sr.best_greedy.objective_value)} (${sr.best_greedy.feasible ? 'FEASIBLE' : 'INFEASIBLE'}) in ${gMetrics ? `${gMetrics.states_evaluated} steps` : 'C++ trace'}.`
        : sr
          ? `Evaluated ${formatNumber(evaluated)} candidates with zero counterexamples; no witness trace emitted.`
          : terminalIssue
            ? errorMessage || executionResult?.search_result?.status_message || `Execution stopped with ${effStatus}.`
            : 'Awaiting POST /run execution in C++ engine.',
      explanation:
        sr?.best_greedy
          ? 'Shows the actual GreedyResult produced on the discovered counterexample instance, plus the full step-by-step DecisionTrace captured by the C++ solver.'
          : sr
            ? 'When all evaluated candidates match the exact oracle, SearchEngine::run returns aggregate telemetry without retaining an individual DecisionTrace.'
            : 'Executes inside greedybreaker_cli via EngineProcessSupervisor with bounded stream drains and hard wall-clock timeout.',
      inputLabel: 'Evaluated Witness Instance',
      inputData: sr?.best_instance ?? counterexample?.original_instance ?? { note: 'Retained only when a counterexample is found' },
      outputLabel: 'EngineGreedyResult & Trace Metrics',
      outputData: sr?.best_greedy ?? { evaluated_instances: evaluated, witness_trace_retained: false },
      technicalNotes: [
        'Greedy solvers record DecisionStep entries (action_description, heuristic_rule, state_before, state_after, cumulative_objective).',
        'Backend limit: candidates_considered inside C++ DecisionStep is currently omitted by Java EngineOutputDTO.EngineStep, and NO_COUNTEREXAMPLE runs do not persist per-instance traces.',
      ],
      endpointHint: 'POST /run + GET /result + GET /forensics',
    },
    {
      id: 'oracle',
      index: 4,
      code: '05',
      title: 'Optimal Solution Calculation',
      shortTitle: 'Oracle',
      status: s5Status,
      statusLabel: statusText(
        s5Status,
        sr?.best_oracle?.confidence === 'APPROXIMATION' ? 'APPROXIMATION' : s5Status === 'success' ? 'EXACT' : undefined
      ),
      durationText: oMetrics ? formatMs(oMetrics.execution_time_ms) : null,
      summaryText: sr?.best_oracle
        ? `${sr.best_oracle.oracle_method} produced optimal value ${formatValue(sr.best_oracle.optimal_value)} (${sr.best_oracle.confidence}).`
        : sr
          ? `Exact oracle "${oracleLabel}" checked all ${formatNumber(evaluated)} candidates with 0 discrepancies.`
          : 'Awaiting exact oracle verification in C++ engine.',
      explanation:
        'Independent exact oracle solves the instance using DP, BFS, Subset DP, Held-Karp, Exhaustive enumeration, or LP duality without calling greedy code.',
      inputLabel: 'Oracle Problem Input',
      inputData: sr?.best_instance ?? { oracle_id: sr?.oracle_id ?? request.oracle_id, instances_verified: evaluated },
      outputLabel: 'EngineOracleResult',
      outputData: sr?.best_oracle ?? { oracle_id: sr?.oracle_id ?? request.oracle_id, all_candidates_verified: evaluated > 0 },
      technicalNotes: [
        'Backend limit: Oracles emit final optimal certificates (confidence, optimal_value, oracle_method, solution_description, items_selected, metrics) rather than internal DP tables.',
        'If input bounds exceed exact caps (e.g., Huffman N > 14, Set Cover U > 20, Bin Packing N > 16), oracle switches to APPROXIMATION and refuses to emit false counterexamples.',
      ],
      endpointHint: 'POST /run + GET /result',
    },
    {
      id: 'comparison',
      index: 5,
      code: '06',
      title: 'Result Comparison',
      shortTitle: 'Comparison',
      status: s6Status,
      statusLabel: statusText(
        s6Status,
        hasCx ? 'GAP DETECTED' : s6Status === 'success' ? 'OPTIMAL MATCH' : undefined
      ),
      durationText: null,
      summaryText: v
        ? `Greedy=${formatValue(v.greedy_value)} vs Optimal=${formatValue(v.optimal_value)} | Gap=${formatValue(v.absolute_gap)} (${v.failure_percent.toFixed(1)}%).`
        : sr
          ? `0 discrepancies across ${formatNumber(evaluated)} comparisons (worst gap = 0).`
          : 'Compares Greedy objective vs Exact Oracle objective per candidate.',
      explanation:
        'core::verify() evaluates objective direction (MINIMIZE vs MAXIMIZE), feasibility flags, and exact oracle confidence to compute absolute_gap, relative_gap, and failure_percent.',
      inputLabel: 'Dual Objectives Compared',
      inputData: {
        objective: problemMetadata?.objective ?? 'MINIMIZE / MAXIMIZE',
        greedy_value: v?.greedy_value ?? sr?.best_greedy?.objective_value ?? null,
        optimal_value: v?.optimal_value ?? sr?.best_oracle?.optimal_value ?? null,
      },
      outputLabel: 'EngineVerificationResult',
      outputData: v ?? { status: sr ? 'ALL_OPTIMAL' : 'PENDING', worst_gap: sr?.worst_gap ?? 0 },
      technicalNotes: [
        'FEASIBILITY_FAILURE triggers if greedy fails on an instance where the exact oracle finds a finite valid solution.',
        'When both greedy and oracle deem an instance infeasible, core::verify() records no counterexample.',
      ],
      endpointHint: 'core::verify() inside greedybreaker_cli',
    },
    {
      id: 'counterexample',
      index: 6,
      code: '07',
      title: 'Counterexample Detection',
      shortTitle: 'Discovery',
      status: s7Status,
      statusLabel: statusText(
        s7Status,
        hasCx ? `${formatNumber(cxCount)} FOUND` : effStatus === 'SEARCH_INCOMPLETE' ? 'INCOMPLETE' : s7Status === 'success' ? 'NONE FOUND' : undefined
      ),
      durationText: sr ? formatMs(sr.elapsed_time_ms) : null,
      summaryText: sr
        ? hasCx
          ? `Discovered ${formatNumber(cxCount)} counterexample(s) in ${formatNumber(evaluated)} evals; ${counterexample && counterexample.reduction_steps > 0 ? `minimized over ${counterexample.reduction_steps} reduction steps.` : 'minimal witness verified.'}`
          : `Evaluated ${formatNumber(evaluated)} candidates (${sr.coverage}, ${(sr.coverage_ratio * 100).toFixed(2)}% coverage) with 0 counterexamples.`
        : 'Detects counterexamples across search sweep, shrinks via delta-minimization, and generates forensic trace.',
      explanation:
        'SearchEngine streams bounded/sampled candidates, selects best_instance per mode (ANY/SMALLEST/WORST/PROFILE), applies CounterexampleMinimizer (1-minimal reduction), and runs ForensicAnalyzer on minimal_instance.',
      inputLabel: 'Candidate Search Sweep Telemetry',
      inputData: sr
        ? {
            mode: sr.mode,
            strategy: sr.strategy,
            estimated_space_size: sr.estimated_space_size,
            instances_evaluated: sr.instances_evaluated,
            counterexamples_found: sr.counterexamples_found,
            passing_candidates: Math.max(0, sr.instances_evaluated - sr.counterexamples_found),
            coverage: sr.coverage,
            coverage_ratio: sr.coverage_ratio,
          }
        : { status: 'PENDING' },
      outputLabel: 'Minimization & Forensic Output',
      outputData: counterexample
        ? {
            counterexample,
            forensics_divergence: forensics
              ? {
                  divergence_step_index: forensics.divergence_step_index,
                  critical_greedy_action: forensics.critical_greedy_action,
                  optimal_alternative_action: forensics.optimal_alternative_action,
                  causal_consequence: forensics.causal_consequence,
                }
              : null,
          }
        : { has_counterexample: hasCx, message: sr?.status_message ?? 'None detected' },
      technicalNotes: [
        'Backend limit: SearchEngine::run returns aggregate evaluated/failed counts and the retained best_instance rather than a per-candidate log array.',
        'CounterexampleMinimizer performs iterative single-element deletions and parameter decrements while re-verifying failure on each step.',
      ],
      endpointHint: 'GET /counterexamples & GET /forensics',
    },
    {
      id: 'summary',
      index: 7,
      code: '08',
      title: 'Experiment Summary',
      shortTitle: 'Summary',
      status: s8Status,
      statusLabel: effStatus ?? statusText(s8Status),
      durationText: runRttMs != null ? formatMs(runRttMs) : sr ? formatMs(sr.elapsed_time_ms) : null,
      summaryText: sr
        ? `Terminal state ${effStatus}. SHA-256 integrity_hash & result_digest verified by backend before persistence.`
        : effStatus
          ? `Terminal status: ${effStatus}.`
          : 'Awaiting completed experiment run.',
      explanation:
        'ReproducibilityService independently verifies C++ SHA-256 integrity_hash and result_digest, persists Execution/Counterexample/Forensic entities in H2/PostgreSQL, and generates deterministic explanation text.',
      inputLabel: 'Persisted H2/JPA Verification Digests',
      inputData: {
        experiment_id: executionResult?.experiment_id ?? loadedDetail?.id ?? createdSummary?.id ?? null,
        status: effStatus,
        integrity_hash: sr?.integrity_hash ?? loadedDetail?.summary?.integrity_hash ?? null,
        result_digest: sr?.result_digest ?? loadedDetail?.summary?.result_digest ?? null,
      },
      outputLabel: 'Reproducibility & Deterministic Explanation',
      outputData: {
        reproducibility_token: executionResult?.reproducibility_token ?? sr?.reproducibility_token ?? null,
        explanation_summary: explanation?.explanation ?? null,
        explanation_source: explanation?.source ?? null,
      },
      technicalNotes: [
        'EXHAUSTIVE coverage is only emitted when the entire finite search space finishes without hitting max_candidates, max_time_ms, or ANY early stop.',
        'Experiments can be re-executed bit-for-bit via POST /api/v1/experiments/{id}/reproduce.',
      ],
      endpointHint: 'GET /experiments/{id} + GET /explanation',
    },
  ];
}
