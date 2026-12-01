// =============================================================================
// Greedy Breaker V2 — Domain Types
// Strictly derived from backend DTOs and API contract.
// =============================================================================

// --- Enums (mirror Java enums exactly) ------------------------------------

export type ProblemType =
  | 'coin_change'
  | 'knapsack_01'
  | 'activity_selection'
  | 'fractional_knapsack'
  | 'huffman_coding'
  | 'set_cover'
  | 'bin_packing';

export type ExperimentStatus =
  | 'CREATED'
  | 'VALIDATING'
  | 'VALID'
  | 'INVALID'
  | 'QUEUED'
  | 'RUNNING'
  | 'COMPLETED'
  | 'NO_COUNTEREXAMPLE'
  | 'SEARCH_INCOMPLETE'
  | 'TIMED_OUT'
  | 'FAILED'
  | 'CANCELLED';

export type SearchMode = 'ANY' | 'SMALLEST' | 'WORST' | 'PROFILE';

export type SearchStrategy = 'EXHAUSTIVE' | 'RANDOMIZED' | 'GUIDED' | 'HYBRID';

/** @remarks RANDOMIZED_SAMPLE is kept as a deprecated backward-compat alias for SAMPLED. */
export type SearchCoverage = 'EXHAUSTIVE' | 'PARTIAL' | 'SAMPLED' | 'RANDOMIZED_SAMPLE';

// --- Problem Registry -----------------------------------------------------

export interface StrategyInfo {
  id: string;
  name: string;
  default: boolean;
}

export interface OracleInfo {
  id: string;
  name: string;
  confidence: string;
  default: boolean;
}

export interface ProblemMetadata {
  id: string;
  name: string;
  description: string;
  objective: 'MINIMIZE' | 'MAXIMIZE';
  strategies: StrategyInfo[];
  oracles: OracleInfo[];
}

// --- Search Space (problem-specific) --------------------------------------
// The search_space is an opaque JSON object at the API level.
// We define specific typed shapes for each problem for the wizard UI.

export interface CoinChangeSearchSpace {
  denomination_count: { min: number; max: number };
  denomination_range: { min: number; max: number };
  target_range: { min: number; max: number };
}

export interface KnapsackSearchSpace {
  item_count: { min: number; max: number };
  weight_range: { min: number; max: number };
  value_range: { min: number; max: number };
  capacity_range: { min: number; max: number };
}

export interface ActivitySelectionSearchSpace {
  activity_count: { min: number; max: number };
  time_range: { min: number; max: number };
  duration_range: { min: number; max: number };
}

export interface FractionalKnapsackSearchSpace {
  item_count: { min: number; max: number };
  weight_range: { min: number; max: number };
  value_range: { min: number; max: number };
  capacity_range: { min: number; max: number };
}

export interface HuffmanSearchSpace {
  symbol_count: { min: number; max: number };
  frequency_range: { min: number; max: number };
}

export interface SetCoverSearchSpace {
  universe_size: { min: number; max: number };
  subset_count: { min: number; max: number };
  subset_size_range: { min: number; max: number };
}

export interface BinPackingSearchSpace {
  item_count: { min: number; max: number };
  size_range: { min: number; max: number };
  capacity_range: { min: number; max: number };
}

export type SearchSpace =
  | CoinChangeSearchSpace
  | KnapsackSearchSpace
  | ActivitySelectionSearchSpace
  | FractionalKnapsackSearchSpace
  | HuffmanSearchSpace
  | SetCoverSearchSpace
  | BinPackingSearchSpace
  | Record<string, unknown>;

// --- Create Experiment Request -------------------------------------------

export interface CreateExperimentRequest {
  name: string;
  description?: string;
  problem_type: ProblemType;
  strategy_id: string;
  oracle_id: string;
  mode: SearchMode;
  strategy: SearchStrategy;
  random_seed: number;
  max_candidates: number;
  max_time_ms: number;
  search_space: SearchSpace;
}

// --- Experiment Summary (list view) ---------------------------------------

export interface ExperimentSummary {
  id: string;
  name: string;
  problem_type: ProblemType;
  status: ExperimentStatus;
  has_counterexample: boolean;
  instances_evaluated: number;
  created_at: string;
}

// --- Experiment Detail (full view) ----------------------------------------

export interface ExperimentConfiguration {
  strategy_id: string;
  oracle_id: string;
  mode: SearchMode;
  strategy: SearchStrategy;
  random_seed: number;
  max_candidates: number;
  max_time_ms: number;
  search_space: SearchSpace;
}

export interface ExperimentSummaryStats {
  has_counterexample: boolean;
  counterexamples_count: number;
  instances_evaluated: number;
  worst_gap: number;
  integrity_hash?: string;
  result_digest?: string;
}

export interface ExperimentDetail {
  id: string;
  name: string;
  description?: string;
  problem_type: ProblemType;
  status: ExperimentStatus;
  parent_experiment_id?: string;
  configuration: ExperimentConfiguration;
  summary: ExperimentSummaryStats;
  created_at: string;
  updated_at: string;
}

// --- Execution Status (polling) -------------------------------------------

export interface ExecutionStatus {
  experiment_id: string;
  status: ExperimentStatus;
  instances_evaluated: number;
  counterexamples_found: number;
  elapsed_time_ms: number;
  message: string;
}

// --- Validation Result ----------------------------------------------------

export interface ValidationErrorItem {
  field: string;
  rejected_value: string;
  message: string;
}

export interface ValidationResult {
  experiment_id: string;
  is_valid: boolean;
  status: ExperimentStatus;
  estimated_space_size: number;
  warnings: string[];
  validation_errors: ValidationErrorItem[];
}

// --- Engine Output structures (from EngineOutputDTO) ----------------------

export interface EngineMetrics {
  execution_time_ns: number;
  execution_time_ms: number;
  states_evaluated: number;
}

export interface EngineGreedyResult {
  feasible: boolean;
  objective_value: number;
  items_selected: number[];
  solution_description: string;
  trace?: EngineTrace | null;
  metrics?: EngineMetrics | null;
}

export interface EngineOracleResult {
  confidence: string;
  optimal_value: number;
  items_selected: number[];
  oracle_method: string;
  solution_description: string;
  metrics?: EngineMetrics | null;
}

export interface EngineVerificationResult {
  status: string;
  is_counterexample: boolean;
  greedy_value: number;
  optimal_value: number;
  absolute_gap: number;
  relative_gap: number;
  failure_percent: number;
  summary?: string;
}

export interface EngineTraceStep {
  step_index: number;
  action_description: string;
  heuristic_rule: string;
  state_before: string;
  state_after: string;
  cumulative_objective: number;
}

export interface EngineTrace {
  total_steps: number;
  steps: EngineTraceStep[];
}

export interface EngineSearchResult {
  experiment_id: string;
  problem_type: string;
  strategy_id: string;
  oracle_id: string;
  mode: string;
  strategy: string;
  has_counterexample: boolean;
  instances_evaluated: number;
  counterexamples_found: number;
  failure_rate: number;
  worst_gap: number;
  average_gap: number;
  coverage: SearchCoverage;
  coverage_ratio: number;
  coverage_fraction?: number;
  elapsed_time_ms: number;
  estimated_space_size: number;
  space_size?: number;
  evaluated?: number;
  status_code: number;
  status_message: string;
  best_instance: Record<string, unknown> | null;
  best_greedy: EngineGreedyResult | null;
  best_oracle: EngineOracleResult | null;
  best_verification: EngineVerificationResult | null;
  integrity_hash?: string;
  result_digest?: string;
  reproducibility_token: Record<string, unknown> | null;
}

// --- Execution Result (from /result endpoint) -----------------------------

export interface ExecutionResult {
  experiment_id: string;
  status: ExperimentStatus;
  search_result: EngineSearchResult | null;
  reproducibility_token: Record<string, unknown> | null;
}

// --- Counterexample -------------------------------------------------------

export interface CounterexampleDTO {
  experiment_id: string;
  has_counterexample: boolean;
  original_instance: Record<string, unknown> | null;
  minimal_instance: Record<string, unknown> | null;
  reduction_steps: number;
  reduction_percent: number;
  minimality_status: string;
  ordering_criteria: string;
  final_verification: EngineVerificationResult | null;
}

// --- Forensic Report ------------------------------------------------------

export interface ForensicReport {
  experiment_id: string;
  problem_type: string;
  instance_data?: Record<string, unknown> | null;
  greedy_strategy?: string | null;
  greedy_feasible?: boolean | null;
  greedy_solution?: string | null;
  greedy_objective?: number | null;
  greedy_items_selected?: number[] | null;
  optimal_method?: string | null;
  oracle_confidence?: string | null;
  optimal_solution?: string | null;
  optimal_objective?: number | null;
  oracle_items_selected?: number[] | null;
  verification_status?: string | null;
  absolute_gap?: number | null;
  relative_gap?: number | null;
  failure_percent?: number | null;
  divergence_step_index: number;
  critical_greedy_action: string;
  optimal_alternative_action: string;
  causal_consequence: string;
  evidence_confidence: string;
  minimality_status: string;
  greedy_trace: EngineTrace | null;
}

// --- Reproduction Result --------------------------------------------------

export interface ReproductionResult {
  reproduction_experiment_id: string;
  original_experiment_id: string;
  status: ExperimentStatus;
  is_deterministic_match: boolean;
  hash_verified?: boolean;
  original_integrity_hash?: string;
  reproduction_integrity_hash?: string;
  original_result_digest?: string;
  reproduction_result_digest?: string;
  match_summary: string;
  created_at: string;
}

// --- Paginated Response ---------------------------------------------------

export interface PagedResponse<T> {
  content: T[];
  page?: number;
  number?: number;  // Spring Data uses "number" for page index
  size: number;
  total_elements?: number;
  totalElements?: number;
  total_pages?: number;
  totalPages?: number;
}

// --- API Error ------------------------------------------------------------

export interface ApiError {
  title?: string;
  status: number;
  detail: string;
  errors?: string[];
  timestamp?: string;
}

// --- Explanations & Chat --------------------------------------------------

export interface ChatStatus {
  enabled: boolean;
  providerConfigured: boolean;
}

export interface ChatMessage {
  role: 'user' | 'assistant';
  text: string;
}

export interface ChatResponse {
  experimentId: string;
  reply: string;
  source: 'LLM' | 'TEMPLATE';
  disclaimer: string;
}

export interface ExplanationResponse {
  experiment_id: string;
  problem_type: string;
  status: ExperimentStatus;
  explanation: string;
  sections: string[];
  source: 'TEMPLATE';
  disclaimer: string;
}

// --- UI Helpers -----------------------------------------------------------

/** Whether an experiment status is in a terminal (final) state */
export function isTerminalStatus(status: ExperimentStatus): boolean {
  return [
    'INVALID', 'COMPLETED', 'NO_COUNTEREXAMPLE',
    'SEARCH_INCOMPLETE', 'TIMED_OUT', 'FAILED', 'CANCELLED',
  ].includes(status);
}

/** Whether an experiment has a discovered counterexample */
export function hasCounterexample(status: ExperimentStatus): boolean {
  return status === 'COMPLETED';
}

/** Whether an experiment is actively running */
export function isRunning(status: ExperimentStatus): boolean {
  return ['CREATED', 'VALIDATING', 'VALID', 'QUEUED', 'RUNNING'].includes(status);
}

export const PROBLEM_LABELS: Record<ProblemType, string> = {
  coin_change: 'Coin Change',
  knapsack_01: '0/1 Knapsack',
  activity_selection: 'Activity Selection',
  fractional_knapsack: 'Fractional Knapsack',
  huffman_coding: 'Huffman Coding',
  set_cover: 'Set Cover',
  bin_packing: 'Bin Packing',
};

export const STATUS_LABELS: Record<ExperimentStatus, string> = {
  CREATED: 'Created',
  VALIDATING: 'Validating',
  VALID: 'Valid',
  INVALID: 'Invalid',
  QUEUED: 'Queued',
  RUNNING: 'Running',
  COMPLETED: 'Counterexample Found',
  NO_COUNTEREXAMPLE: 'No Counterexample',
  SEARCH_INCOMPLETE: 'Search Incomplete',
  TIMED_OUT: 'Timed Out',
  FAILED: 'Failed',
  CANCELLED: 'Cancelled',
};

export const SEARCH_MODE_INFO: Record<SearchMode, { label: string; description: string }> = {
  ANY: {
    label: 'ANY',
    description: 'Find the first verified counterexample discovered. Stops as soon as one is found.',
  },
  SMALLEST: {
    label: 'SMALLEST',
    description: 'Find the smallest verified counterexample under the configured ordering criteria.',
  },
  WORST: {
    label: 'WORST',
    description: 'Search for the largest observed objective gap within the configured search budget.',
  },
  PROFILE: {
    label: 'PROFILE',
    description: 'Measure empirical failure behavior across the configured search space. Does not claim correctness.',
  },
};

export const SEARCH_STRATEGY_INFO: Record<SearchStrategy, { label: string; description: string }> = {
  EXHAUSTIVE: {
    label: 'EXHAUSTIVE',
    description: 'Enumerate all candidate instances within the configured bounds. Coverage is complete for the bounded space.',
  },
  RANDOMIZED: {
    label: 'RANDOMIZED',
    description: 'Sample candidate instances uniformly at random. Coverage is partial; seed controls reproducibility.',
  },
  GUIDED: {
    label: 'GUIDED',
    description: 'Use heuristic guidance to focus candidate generation on promising regions of the search space.',
  },
  HYBRID: {
    label: 'HYBRID',
    description: 'Combine exhaustive enumeration with randomized sampling. Balances coverage and efficiency.',
  },
};

// --- Tier 3 Theory Certifiers --------------------------------------------

export interface CoinCertifyResponse {
  schema_version: string;
  command: string;
  denominations: number[];
  verdict: 'CANONICAL' | 'NON_CANONICAL';
  kozen_zaks_bound: number;
  max_amount_checked: number;
  amounts_checked: number;
  complexity: string;
  theorem: string;
  smallest_counterexample: number | null;
  greedy_coins: number[];
  optimal_coins: number[];
  greedy_count: number;
  optimal_count: number;
  gap: number;
}

export interface MatroidCertifyRequest {
  preset?: string;
  ground_set_size?: number;
  independent_sets?: number[][];
  labels?: string[];
  seed?: number;
  weight_trials?: number;
}

export interface MatroidTrialSummary {
  trial_index: number;
  weights: number[];
  greedy_set: number[];
  optimal_set: number[];
  greedy_value: number;
  optimal_value: number;
  matched: boolean;
}

export interface MatroidCertifyResponse {
  schema_version: string;
  command: string;
  preset: string;
  ground_set_size: number;
  labels: string[];
  independent_set_count: number;
  verdict: 'MATROID' | 'NOT_MATROID';
  axiom_non_empty: boolean;
  axiom_hereditary: boolean;
  axiom_exchange: boolean;
  axiom_violated: string;
  violating_pair: {
    a: number[];
    b: number[];
    k: number;
  };
  witness_weights: number[];
  greedy_result: {
    selected: number[];
    value: number;
  };
  optimal_result: {
    selected: number[];
    value: number;
  };
  random_weight_trials_count: number;
  all_trials_matched: boolean;
  random_weight_trials: MatroidTrialSummary[];
  theorem: string;
}

export interface CurrencyAuditEntry {
  code: string;
  name: string;
  category: string;
  minor_unit: string;
  source: string;
  source_name?: string;
  reference_url?: string;
  verification_date?: string;
  exclusions?: string;
  needs_verification: boolean;
  denominations: number[];
  verdict: 'CANONICAL' | 'NON_CANONICAL';
  kozen_zaks_bound: number;
  max_amount_checked: number;
  amounts_checked: number;
  smallest_counterexample: number | null;
  greedy_coins: number[];
  optimal_coins: number[];
  greedy_count: number;
  optimal_count: number;
  gap: number;
  average_extra_coins: number;
  max_extra_coins: number;
  failed_amounts_count: number;
  stats_checked_range: number;
  theorem: string;
  complexity: string;
}

export interface CurrencyAuditResponse {
  schema_version: string;
  audited_count: number;
  verification_notice: string;
  currencies: CurrencyAuditEntry[];
}

export interface CurrencyRepairResponse {
  schema_version: string;
  command: string;
  status: 'ALREADY_CANONICAL' | 'REPAIRED' | 'NO_SINGLE_REPAIR_IN_RANGE';
  original_denominations: number[];
  already_canonical: boolean;
  added_denomination: number | null;
  repaired_denominations: number[];
  candidates_tested: number;
}

export interface AtmAuditRequest {
  denominations: number[];
  counts: number[];
  minAmount: number;
  maxAmount: number;
  step: number;
  seed: number;
  mcTrials: number;
}

export interface AtmAmountOutcome {
  amount: number;
  greedy_feasible: boolean;
  optimal_feasible: boolean;
  greedy_notes: number;
  optimal_notes: number;
  extra_notes: number;
  greedy_breakdown: number[];
  optimal_breakdown: number[];
  outcome: 'OK' | 'GREEDY_FAILS_OPTIMAL_EXISTS' | 'EXTRA_NOTES' | 'BOTH_INFEASIBLE';
}

export interface AtmMonteCarloPoint {
  amount: number;
  trials_run: number;
  optimal_feasible_trials: number;
  greedy_failures: number;
  greedy_failure_rate: number;
  avg_extra_notes: number;
}

export interface AtmAuditResponse {
  schema_version: string;
  command: string;
  denominations: number[];
  counts: number[];
  min_amount: number;
  max_amount: number;
  step: number;
  seed: number;
  mc_trials: number;
  greedy_fail_optimal_ok_count: number;
  extra_note_count: number;
  total_extra_notes: number;
  outcomes: AtmAmountOutcome[];
  monte_carlo: AtmMonteCarloPoint[];
}

export interface RatioHuntRequest {
  problemType: string;
  strategyId?: string;
  n?: number;
  scaleBound?: number;
  restarts?: number;
  stepsPerRestart?: number;
  seed?: number;
}

export interface RatioTrajectoryPoint {
  eval_index: number;
  current_ratio: number;
  best_ratio: number;
}

export interface RatioHuntResponse {
  schema_version: string;
  command: string;
  problem_type: string;
  strategy_id: string;
  oracle_id: string;
  objective_direction: 'MINIMIZE' | 'MAXIMIZE';
  n: number;
  scale_bound: number;
  restarts: number;
  steps_per_restart: number;
  seed: number;
  total_evaluations: number;
  worst_ratio: number;
  worst_gap: number;
  greedy_value: number;
  optimal_value: number;
  unbounded_ratio_seen: boolean;
  best_instance: unknown;
  greedy_selection: number[];
  optimal_selection: number[];
  known_theoretical_bound: string;
  theoretical_bound_numeric: number | null;
  disclaimer: string;
  trajectory: RatioTrajectoryPoint[];
}

export interface ComplexityLabRequest {
  problemType: string;
  strategyId?: string;
  sizes?: number[];
  warmupIterations?: number;
  repeats?: number;
  seed?: number;
  timeoutMs?: number;
}

export interface ComplexityPoint {
  n: number;
  auxiliary_param: number;
  point_seed?: number;
  warmup_iterations?: number;
  repeats?: number;
  batch_iterations: number;
  oracle_batch_iterations?: number;
  greedy_median_ns: number;
  greedy_iqr_ns: number;
  greedy_q1_ns?: number;
  greedy_q3_ns?: number;
  greedy_min_ns?: number;
  greedy_max_ns?: number;
  oracle_median_ns: number;
  oracle_iqr_ns: number;
  oracle_q1_ns?: number;
  oracle_q3_ns?: number;
  oracle_min_ns?: number;
  oracle_max_ns?: number;
  greedy_doubling_exponent: number | null;
  oracle_doubling_exponent: number | null;
}

export interface ComplexityEngineEnvironment {
  os?: string;
  kernel_release?: string;
  architecture?: string;
  cpu_model?: string;
  logical_cpus?: number;
  compiler?: string;
  cpp_standard?: string;
  build_configuration?: string;
  containerized?: boolean;
  timer_clock?: string;
  anti_optimization_barrier?: string;
}

export interface ComplexityBackendEnvironment {
  java_version?: string;
  jvm_name?: string;
  jvm_vendor?: string;
  os_name?: string;
  os_arch?: string;
  available_processors?: number;
  spring_boot_version?: string;
  subprocess_transport?: string;
  ipc_roundtrip_ms?: number;
  jvm_warmup_note?: string;
}

export interface ComplexityLabResponse {
  schema_version: string;
  command: string;
  problem_type: string;
  strategy_id: string;
  oracle_id: string;
  sizes?: number[];
  warmup_iterations?: number;
  repeats: number;
  seed: number;
  timeout_ms?: number;
  empirical_greedy_slope: number;
  greedy_r2: number;
  empirical_oracle_slope: number;
  oracle_r2: number;
  regression_reliable?: boolean;
  regression_warning?: string;
  theoretical_greedy: string;
  theoretical_oracle: string;
  auxiliary_scaling_rule?: string;
  theoretical_model?: {
    greedy_big_o: string;
    oracle_big_o: string;
    auxiliary_scaling_rule: string;
    is_asymptotic_proof: boolean;
  };
  empirical_model?: {
    fit_method: string;
    greedy_exponent: number;
    greedy_r2: number;
    oracle_exponent: number;
    oracle_r2: number;
    points_count: number;
    underconstrained: boolean;
    regression_reliable: boolean;
    regression_warning: string;
  };
  caveat: string;
  methodology_warnings?: string[];
  environment?: ComplexityEngineEnvironment;
  runtime_environment?: {
    engine?: ComplexityEngineEnvironment;
    backend?: ComplexityBackendEnvironment;
  };
  benchmark_config?: Record<string, unknown>;
  config_digest?: string;
  points: ComplexityPoint[];
}
