import type {
  CounterexampleDTO,
  EngineGreedyResult,
  EngineOracleResult,
  EngineVerificationResult,
  ExecutionResult,
  ForensicReport,
} from '../types';

export interface ResolvedWitnessPresentation {
  instance: Record<string, unknown> | null;
  greedy: EngineGreedyResult | null;
  oracle: EngineOracleResult | null;
  verification: EngineVerificationResult | null;
  greedyValue: number | undefined;
  optimalValue: number | undefined;
  absoluteGap: number | undefined;
  failurePercent: number | undefined;
  greedyItemsSelected: number[] | undefined;
  oracleItemsSelected: number[] | undefined;
  greedyDescription: string | undefined;
  oracleDescription: string | undefined;
}

/**
 * Resolves witness instance, verification gap, selected items, and solution
 * descriptions consistently from the same witness (minimized vs initial), never
 * leaking pre-minimization SearchResult fields onto a minimized trace.
 */
export function resolveWitnessPresentation(
  executionResult: ExecutionResult | null,
  counterexample: CounterexampleDTO | null,
  forensics: ForensicReport | null,
  mode: 'minimized' | 'initial' = 'minimized'
): ResolvedWitnessPresentation {
  const sr = executionResult?.search_result ?? null;
  const isReduced = (counterexample?.reduction_steps ?? 0) > 0;

  if (mode === 'initial') {
    const greedy = sr?.best_greedy ?? null;
    const oracle = sr?.best_oracle ?? null;
    const verification = sr?.best_verification ?? counterexample?.final_verification ?? null;
    return {
      instance: sr?.best_instance ?? counterexample?.original_instance ?? counterexample?.minimal_instance ?? null,
      greedy,
      oracle,
      verification,
      greedyValue: verification?.greedy_value ?? greedy?.objective_value,
      optimalValue: verification?.optimal_value ?? oracle?.optimal_value,
      absoluteGap: verification?.absolute_gap,
      failurePercent: verification?.failure_percent,
      greedyItemsSelected: greedy?.items_selected,
      oracleItemsSelected: oracle?.items_selected,
      greedyDescription: greedy?.solution_description,
      oracleDescription: oracle?.solution_description,
    };
  }

  const instance =
    counterexample?.minimal_instance ??
    forensics?.instance_data ??
    (!isReduced ? sr?.best_instance ?? null : null);

  const verification: EngineVerificationResult | null =
    counterexample?.final_verification ??
    (forensics?.verification_status
      ? {
          status: forensics.verification_status,
          is_counterexample: true,
          greedy_value: forensics.greedy_objective ?? Number.POSITIVE_INFINITY,
          optimal_value: forensics.optimal_objective ?? 0,
          absolute_gap: forensics.absolute_gap ?? Number.POSITIVE_INFINITY,
          relative_gap: forensics.relative_gap ?? Number.POSITIVE_INFINITY,
          failure_percent: forensics.failure_percent ?? 100,
        }
      : !isReduced
        ? sr?.best_verification ?? null
        : null);

  const hasMinimizedForensics =
    forensics != null &&
    (forensics.greedy_solution != null ||
      forensics.optimal_solution != null ||
      forensics.greedy_items_selected != null ||
      forensics.oracle_items_selected != null ||
      forensics.greedy_feasible != null);

  const fallbackGreedy = !isReduced ? sr?.best_greedy ?? null : null;
  const fallbackOracle = !isReduced ? sr?.best_oracle ?? null : null;

  const greedy: EngineGreedyResult | null = hasMinimizedForensics
    ? {
        feasible: forensics.greedy_feasible ?? true,
        objective_value:
          forensics.greedy_objective ??
          verification?.greedy_value ??
          fallbackGreedy?.objective_value ??
          0,
        items_selected: forensics.greedy_items_selected ?? [],
        solution_description: forensics.greedy_solution ?? '',
        trace: forensics.greedy_trace,
      }
    : fallbackGreedy;

  const oracle: EngineOracleResult | null = hasMinimizedForensics
    ? {
        confidence: forensics.oracle_confidence ?? fallbackOracle?.confidence ?? 'EXACT',
        optimal_value:
          forensics.optimal_objective ??
          verification?.optimal_value ??
          fallbackOracle?.optimal_value ??
          0,
        items_selected: forensics.oracle_items_selected ?? [],
        oracle_method: forensics.optimal_method ?? fallbackOracle?.oracle_method ?? 'Exact Oracle',
        solution_description: forensics.optimal_solution ?? '',
      }
    : fallbackOracle;

  return {
    instance,
    greedy,
    oracle,
    verification,
    greedyValue: verification?.greedy_value ?? greedy?.objective_value,
    optimalValue: verification?.optimal_value ?? oracle?.optimal_value,
    absoluteGap: verification?.absolute_gap,
    failurePercent: verification?.failure_percent,
    greedyItemsSelected: greedy?.items_selected,
    oracleItemsSelected: oracle?.items_selected,
    greedyDescription: greedy?.solution_description || undefined,
    oracleDescription: oracle?.solution_description || undefined,
  };
}
