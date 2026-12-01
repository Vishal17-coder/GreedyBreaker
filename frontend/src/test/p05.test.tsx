import { describe, it, expect, vi, beforeEach } from 'vitest';
import { render, screen, fireEvent, waitFor } from '@testing-library/react';
import { MemoryRouter, Routes, Route } from 'react-router-dom';
import { AppRoutes } from '../App';
import { ExperimentDetailPage } from '../pages/ExperimentDetailPage';
import { NewExperimentPage } from '../pages/NewExperimentPage';
import { problemsApi, experimentsApi } from '../api';
import type { ExperimentStatus, ProblemMetadata } from '../types';

vi.mock('../api', async () => {
  const actual = await vi.importActual<typeof import('../api')>('../api');
  return {
    ...actual,
    problemsApi: {
      list: vi.fn(),
      get: vi.fn(),
    },
    experimentsApi: {
      list: vi.fn(),
      get: vi.fn(),
      create: vi.fn(),
      validate: vi.fn(),
      run: vi.fn(),
      getStatus: vi.fn(),
      getResult: vi.fn(),
      getCounterexample: vi.fn(),
      getForensics: vi.fn(),
      getExplanation: vi.fn().mockResolvedValue({
        experiment_id: 'exp-mock',
        problem_type: 'coin_change',
        status: 'COMPLETED',
        explanation: 'Mock deterministic explanation.',
        sections: [],
        source: 'TEMPLATE',
        disclaimer: 'Deterministic explanation from stored forensics data, not a mathematical proof',
      }),
      reproduce: vi.fn(),
    },
    chatApi: {
      getStatus: vi.fn().mockResolvedValue({ enabled: false, providerConfigured: false }),
      ask: vi.fn(),
    },
  };
});

const MOCK_PROBLEMS: ProblemMetadata[] = [
  {
    id: 'coin_change',
    name: 'Coin Change (Fewest Coins)',
    description: 'Minimize coin count for a target amount.',
    objective: 'MINIMIZE',
    strategies: [{ id: 'largest_denomination_first', name: 'Largest First', default: true }],
    oracles: [{ id: 'dp_exact', name: 'Dynamic Programming Exact', confidence: 'EXACT', default: true }],
  },
  {
    id: 'activity_selection',
    name: 'Activity Selection Problem',
    description: 'Maximize non-overlapping intervals.',
    objective: 'MAXIMIZE',
    strategies: [
      { id: 'earliest_finish_time', name: 'Earliest Finish Time', default: true },
      { id: 'shortest_interval', name: 'Shortest Interval', default: false },
    ],
    oracles: [{ id: 'dp_exact', name: 'Interval DP O(N log N)', confidence: 'EXACT', default: true }],
  },
];

describe('P0.5 Frontend Correctness & Terminal States', () => {
  beforeEach(() => {
    vi.clearAllMocks();
    vi.mocked(problemsApi.list).mockResolvedValue(MOCK_PROBLEMS);
  });

  it('routes /problems/:problemId to ProblemDetailPage', async () => {
    vi.mocked(problemsApi.get).mockResolvedValue(MOCK_PROBLEMS[0]);

    render(
      <MemoryRouter initialEntries={['/problems/coin_change']}>
        <AppRoutes />
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByRole('heading', { name: 'Coin Change (Fewest Coins)' })).toBeInTheDocument();
    });
    expect(screen.getByText('largest_denomination_first')).toBeInTheDocument();
    expect(screen.getByText('Dynamic Programming Exact')).toBeInTheDocument();
  });

  it.each<ExperimentStatus>([
    'SEARCH_INCOMPLETE',
    'TIMED_OUT',
    'FAILED',
    'INVALID',
    'CANCELLED',
  ])('renders %s terminal state across Overview, Counterexample, and Forensics without spinning forever', async (termStatus) => {
    vi.mocked(experimentsApi.get).mockResolvedValue({
      id: 'exp-term-1',
      name: `Test ${termStatus}`,
      problem_type: 'coin_change',
      status: termStatus,
      configuration: {
        strategy_id: 'largest_denomination_first',
        oracle_id: 'dp_exact',
        mode: 'PROFILE',
        strategy: 'EXHAUSTIVE',
        random_seed: 42,
        max_candidates: 10,
        max_time_ms: 5000,
        search_space: {
          denomination_count: { min: 3, max: 3 },
          denomination_range: { min: 1, max: 6 },
          target_range: { min: 5, max: 6 },
        },
      },
      summary: {
        has_counterexample: false,
        counterexamples_count: 0,
        instances_evaluated: 5,
        worst_gap: 0,
      },
      created_at: '2026-01-01T00:00:00Z',
      updated_at: '2026-01-01T00:00:01Z',
    });

    vi.mocked(experimentsApi.getResult).mockResolvedValue({
      experiment_id: 'exp-term-1',
      status: termStatus,
      search_result: {
        experiment_id: 'exp-term-1',
        problem_type: 'coin_change',
        strategy_id: 'largest_denomination_first',
        oracle_id: 'dp_exact',
        mode: 'PROFILE',
        strategy: 'EXHAUSTIVE',
        has_counterexample: false,
        instances_evaluated: 5,
        evaluated: 5,
        counterexamples_found: 0,
        failure_rate: 0,
        worst_gap: 0,
        average_gap: 0,
        coverage: 'PARTIAL',
        coverage_ratio: 0.125,
        elapsed_time_ms: 12.5,
        estimated_space_size: 40,
        space_size: 40,
        status_code: 2,
        status_message: `Engine stopped cleanly in state ${termStatus}`,
        best_instance: null,
        best_greedy: null,
        best_oracle: null,
        best_verification: null,
        reproducibility_token: null,
      },
      reproducibility_token: null,
    });

    render(
      <MemoryRouter initialEntries={['/experiments/exp-term-1']}>
        <Routes>
          <Route path="/experiments/:id" element={<ExperimentDetailPage />} />
        </Routes>
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText(`Engine stopped cleanly in state ${termStatus}`, { exact: false })).toBeInTheDocument();
    });
    expect(screen.queryByText(/Loading counterexample/i)).not.toBeInTheDocument();

    // Switch to Counterexample tab
    fireEvent.click(screen.getByRole('tab', { name: 'Counterexample' }));
    expect(screen.queryByText(/Loading counterexample data/i)).not.toBeInTheDocument();
    expect(screen.getByText('Configure New Experiment')).toBeInTheDocument();

    // Switch to Forensic Divergence tab
    fireEvent.click(screen.getByRole('tab', { name: 'Forensic Divergence' }));
    expect(screen.queryByText(/Loading forensic report/i)).not.toBeInTheDocument();
    expect(screen.getByText('Configure New Experiment')).toBeInTheDocument();
  });

  it('displays minimized witness in Overview and SHA-256 hashes + verification in Reproducibility', async () => {
    const mockHash = 'a'.repeat(64);
    const mockDigest = 'b'.repeat(64);

    vi.mocked(experimentsApi.get).mockResolvedValue({
      id: 'exp-done-1',
      name: 'Completed Witness Test',
      problem_type: 'coin_change',
      status: 'COMPLETED',
      configuration: {
        strategy_id: 'largest_denomination_first',
        oracle_id: 'dp_exact',
        mode: 'ANY',
        strategy: 'RANDOMIZED',
        random_seed: 42,
        max_candidates: 100,
        max_time_ms: 5000,
        search_space: {
          denomination_count: { min: 3, max: 3 },
          denomination_range: { min: 1, max: 10 },
          target_range: { min: 1, max: 12 },
        },
      },
      summary: {
        has_counterexample: true,
        counterexamples_count: 1,
        instances_evaluated: 12,
        worst_gap: 1,
        integrity_hash: mockHash,
        result_digest: mockDigest,
      },
      created_at: '2026-01-01T00:00:00Z',
      updated_at: '2026-01-01T00:00:01Z',
    });

    vi.mocked(experimentsApi.getResult).mockResolvedValue({
      experiment_id: 'exp-done-1',
      status: 'COMPLETED',
      search_result: {
        experiment_id: 'exp-done-1',
        problem_type: 'coin_change',
        strategy_id: 'largest_denomination_first',
        oracle_id: 'dp_exact',
        mode: 'ANY',
        strategy: 'RANDOMIZED',
        has_counterexample: true,
        instances_evaluated: 12,
        counterexamples_found: 1,
        failure_rate: 1 / 12,
        worst_gap: 1,
        average_gap: 1,
        coverage: 'SAMPLED',
        coverage_ratio: 0.01,
        elapsed_time_ms: 4.2,
        estimated_space_size: 1200,
        status_code: 0,
        status_message: 'OK',
        best_instance: { denominations: [1, 3, 4, 99], target: 6 },
        best_greedy: { feasible: true, objective_value: 3, items_selected: [4, 1, 1], solution_description: '3 coins' },
        best_oracle: { optimal_value: 2, oracle_method: 'DP', confidence: 'EXACT', items_selected: [3, 3], solution_description: '2 coins' },
        best_verification: { status: 'OPTIMALITY_FAILURE', is_counterexample: true, greedy_value: 3, optimal_value: 2, absolute_gap: 1, relative_gap: 1.5, failure_percent: 50 },
        integrity_hash: mockHash,
        result_digest: mockDigest,
        reproducibility_token: { schema_version: '2.0', integrity_hash: mockHash, result_digest: mockDigest },
      },
      reproducibility_token: { schema_version: '2.0', integrity_hash: mockHash, result_digest: mockDigest },
    });

    vi.mocked(experimentsApi.getCounterexample).mockResolvedValue({
      experiment_id: 'exp-done-1',
      has_counterexample: true,
      original_instance: { denominations: [1, 3, 4, 99], target: 6 },
      minimal_instance: { denominations: [1, 3, 4], target: 6 },
      reduction_steps: 1,
      reduction_percent: 25,
      minimality_status: '1-minimal verified',
      ordering_criteria: 'Coin count',
      final_verification: { status: 'OPTIMALITY_FAILURE', is_counterexample: true, greedy_value: 3, optimal_value: 2, absolute_gap: 1, relative_gap: 1.5, failure_percent: 50 },
    });

    vi.mocked(experimentsApi.getForensics).mockResolvedValue({
      experiment_id: 'exp-done-1',
      problem_type: 'coin_change',
      divergence_step_index: 0,
      critical_greedy_action: 'Picked coin 4',
      optimal_alternative_action: 'Pick coin 3',
      causal_consequence: 'Leaves remainder 2',
      evidence_confidence: 'HIGH_CONFIDENCE_EVIDENCE',
      minimality_status: '1-minimal verified',
      greedy_trace: null,
    });

    vi.mocked(experimentsApi.reproduce).mockResolvedValue({
      reproduction_experiment_id: 'exp-repro-99',
      original_experiment_id: 'exp-done-1',
      status: 'COMPLETED',
      is_deterministic_match: true,
      hash_verified: true,
      original_integrity_hash: mockHash,
      reproduction_integrity_hash: mockHash,
      original_result_digest: mockDigest,
      reproduction_result_digest: mockDigest,
      match_summary: 'SHA-256 verified',
      created_at: '2026-01-01T00:00:02Z',
    });

    render(
      <MemoryRouter initialEntries={['/experiments/exp-done-1']}>
        <Routes>
          <Route path="/experiments/:id" element={<ExperimentDetailPage />} />
        </Routes>
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Discovered Counterexample Instance (Minimal Witness)')).toBeInTheDocument();
    });
    const witnessBlock = screen.getByLabelText('Problem instance parameters');
    expect(witnessBlock.textContent).not.toContain('99');
    expect(witnessBlock.textContent).toContain('4');

    fireEvent.click(screen.getByRole('tab', { name: 'Reproducibility' }));
    expect(screen.getByText(mockHash)).toBeInTheDocument();
    expect(screen.getByText(mockDigest)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /Reproduce this experiment/i }));
    await waitFor(() => {
      expect(screen.getByText('SHA-256 Hash Check: VERIFIED')).toBeInTheDocument();
    });
  });

  it('allows time_range.min to be 0 for activity_selection in NewExperimentPage', async () => {
    render(
      <MemoryRouter>
        <NewExperimentPage />
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Activity Selection Problem')).toBeInTheDocument();
    });

    fireEvent.click(screen.getByRole('radio', { name: /Activity Selection Problem/i }));
    fireEvent.click(screen.getByRole('button', { name: /Next →/i }));

    const timeMinInput = screen.getByLabelText('Min', { selector: '#time_range-min' }) as HTMLInputElement;
    expect(timeMinInput.min).toBe('0');
    expect(timeMinInput.value).toBe('0');

    fireEvent.change(timeMinInput, { target: { value: '3' } });
    expect(timeMinInput.value).toBe('3');
    fireEvent.change(timeMinInput, { target: { value: '0' } });
    expect(timeMinInput.value).toBe('0');
  });

  it('uses minimized forensics and final_verification instead of pre-minimization search_result on minimized counterexamples', async () => {
    vi.mocked(experimentsApi.get).mockResolvedValue({
      id: 'exp-min-ui',
      name: 'Minimized Witness UI Test',
      problem_type: 'knapsack_01',
      status: 'COMPLETED',
      created_at: '2026-01-01T00:00:00Z',
      updated_at: '2026-01-01T00:00:01Z',
      summary: {
        has_counterexample: true,
        counterexamples_count: 1,
        instances_evaluated: 5,
        worst_gap: 60,
      },
      configuration: {
        strategy_id: 'value_density_descending',
        oracle_id: 'dp_exact',
        mode: 'ANY',
        strategy: 'EXHAUSTIVE',
        random_seed: 12345,
        max_candidates: 100,
        max_time_ms: 5000,
        search_space: {},
      },
    });

    vi.mocked(experimentsApi.getResult).mockResolvedValue({
      experiment_id: 'exp-min-ui',
      status: 'COMPLETED',
      reproducibility_token: null,
      search_result: {
        experiment_id: 'exp-min-ui',
        problem_type: 'knapsack_01',
        strategy_id: 'value_density_descending',
        oracle_id: 'dp_exact',
        mode: 'ANY',
        strategy: 'EXHAUSTIVE',
        has_counterexample: true,
        instances_evaluated: 5,
        counterexamples_found: 1,
        failure_rate: 0.2,
        worst_gap: 60,
        average_gap: 60,
        coverage: 'PARTIAL',
        coverage_ratio: 0.1,
        elapsed_time_ms: 3.1,
        estimated_space_size: 50,
        status_code: 0,
        status_message: 'Found',
        best_instance: { capacity: 55, items: [{ id: 1, value: 60, weight: 10 }, { id: 4, value: 100, weight: 5 }] },
        best_greedy: {
          feasible: true,
          objective_value: 260,
          items_selected: [4, 1, 2],
          solution_description: 'UNMINIMIZED_GREEDY_260',
        },
        best_oracle: {
          confidence: 'EXACT',
          optimal_value: 320,
          items_selected: [4, 2, 3],
          oracle_method: 'dp_exact',
          solution_description: 'UNMINIMIZED_ORACLE_320',
        },
        best_verification: {
          status: 'OPTIMALITY_FAILURE',
          is_counterexample: true,
          greedy_value: 260,
          optimal_value: 320,
          absolute_gap: 60,
          relative_gap: 1.23,
          failure_percent: 18.75,
        },
        reproducibility_token: null,
      },
    });

    vi.mocked(experimentsApi.getCounterexample).mockResolvedValue({
      experiment_id: 'exp-min-ui',
      has_counterexample: true,
      original_instance: { capacity: 55, items: [{ id: 1, value: 60, weight: 10 }, { id: 4, value: 100, weight: 5 }] },
      minimal_instance: { capacity: 50, items: [{ id: 1, value: 60, weight: 10 }, { id: 2, value: 100, weight: 20 }, { id: 3, value: 120, weight: 30 }] },
      reduction_steps: 1,
      reduction_percent: 25,
      minimality_status: '1-minimal verified',
      ordering_criteria: 'Item count',
      final_verification: {
        status: 'OPTIMALITY_FAILURE',
        is_counterexample: true,
        greedy_value: 160,
        optimal_value: 220,
        absolute_gap: 60,
        relative_gap: 1.375,
        failure_percent: 27.27,
      },
    });

    vi.mocked(experimentsApi.getForensics).mockResolvedValue({
      experiment_id: 'exp-min-ui',
      problem_type: 'knapsack_01',
      greedy_feasible: true,
      greedy_objective: 160,
      optimal_objective: 220,
      greedy_items_selected: [1, 2],
      oracle_items_selected: [2, 3],
      greedy_solution: 'MINIMIZED_GREEDY_160',
      optimal_solution: 'MINIMIZED_ORACLE_220',
      divergence_step_index: 0,
      critical_greedy_action: 'Selected Item 1 (value 60)',
      optimal_alternative_action: 'Optimal solution excludes item 1',
      causal_consequence: 'Stranded capacity 20.',
      evidence_confidence: 'HIGH_CONFIDENCE_EVIDENCE',
      minimality_status: '1-minimal verified',
      greedy_trace: {
        total_steps: 1,
        steps: [
          {
            step_index: 0,
            action_description: 'Selected Item 1 (value 60)',
            heuristic_rule: 'Value density',
            state_before: 'cap=50',
            state_after: 'cap=40',
            cumulative_objective: 60,
          },
        ],
      },
    });

    render(
      <MemoryRouter initialEntries={['/experiments/exp-min-ui']}>
        <Routes>
          <Route path="/experiments/:id" element={<ExperimentDetailPage />} />
        </Routes>
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Counterexample Discovered & Verified')).toBeInTheDocument();
    });
    expect(screen.getAllByText('160').length).toBeGreaterThanOrEqual(2);
    expect(screen.getAllByText('220').length).toBeGreaterThanOrEqual(2);
    expect(screen.queryByText('UNMINIMIZED_GREEDY_260')).not.toBeInTheDocument();
    expect(screen.queryByText('UNMINIMIZED_ORACLE_320')).not.toBeInTheDocument();
    expect(screen.getByText('MINIMIZED_GREEDY_160')).toBeInTheDocument();
    expect(screen.getByText('MINIMIZED_ORACLE_220')).toBeInTheDocument();

    fireEvent.click(screen.getByRole('tab', { name: 'Counterexample' }));
    expect(screen.getByText('MINIMIZED_GREEDY_160')).toBeInTheDocument();
    expect(screen.getByText('MINIMIZED_ORACLE_220')).toBeInTheDocument();
    expect(screen.queryByText('UNMINIMIZED_GREEDY_260')).not.toBeInTheDocument();
    expect(screen.queryByText('UNMINIMIZED_ORACLE_320')).not.toBeInTheDocument();

    fireEvent.click(screen.getByRole('tab', { name: 'Forensic Divergence' }));
    expect(screen.getByText('MINIMIZED_GREEDY_160')).toBeInTheDocument();
    expect(screen.getByText('MINIMIZED_ORACLE_220')).toBeInTheDocument();
    expect(screen.queryByText('UNMINIMIZED_GREEDY_260')).not.toBeInTheDocument();
  });
});
