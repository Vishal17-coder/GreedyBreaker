import { describe, it, expect, vi, beforeEach } from 'vitest';
import { render, screen, fireEvent, waitFor, within } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { AppRoutes } from '../App';
import { problemsApi, experimentsApi } from '../api';
import { AlgorithmExecutionPanel } from '../components/AlgorithmExecutionPanel';
import { classifyStepAction, buildElementComparison } from '../utils/visualizerModel';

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
      getExplanation: vi.fn(),
      reproduce: vi.fn(),
    },
  };
});

const SAMPLE_PROBLEMS = [
  {
    id: 'coin_change',
    name: 'Coin Change (Fewest Coins)',
    description: 'Find fewest coins.',
    objective: 'MINIMIZE' as const,
    strategies: [{ id: 'largest_denomination_first', name: 'Largest Denomination First', default: true }],
    oracles: [{ id: 'dp_exact', name: 'Dynamic Programming Exact', confidence: 'EXACT', default: true }],
  },
  {
    id: 'knapsack_01',
    name: '0/1 Knapsack Problem',
    description: 'Maximize item value.',
    objective: 'MAXIMIZE' as const,
    strategies: [{ id: 'value_density_descending', name: 'Value Density Descending', default: true }],
    oracles: [{ id: 'dp_exact', name: 'DP 2D Exact', confidence: 'EXACT', default: true }],
  },
];

describe('DOM Implementation Pipeline Visualizer', () => {
  beforeEach(() => {
    vi.clearAllMocks();
    window.localStorage.clear();
    document.documentElement.dataset.theme = 'dark';
    vi.mocked(problemsApi.list).mockResolvedValue(SAMPLE_PROBLEMS);
    vi.mocked(experimentsApi.list).mockResolvedValue({
      content: [],
      page: 0,
      size: 25,
      total_elements: 0,
      total_pages: 0,
    });
  });

  it('executes full pipeline from input through counterexample forensics and inspects stages', async () => {
    vi.mocked(experimentsApi.create).mockResolvedValue({
      id: 'exp-viz-01',
      name: 'Pipeline Visualizer — Coin Change',
      problem_type: 'coin_change',
      status: 'CREATED',
      has_counterexample: false,
      instances_evaluated: 0,
      created_at: '2026-12-01T10:00:00Z',
    });

    vi.mocked(experimentsApi.validate).mockResolvedValue({
      experiment_id: 'exp-viz-01',
      is_valid: true,
      status: 'VALID',
      estimated_space_size: 48,
      warnings: [],
      validation_errors: [],
    });

    vi.mocked(experimentsApi.run).mockResolvedValue({
      experiment_id: 'exp-viz-01',
      status: 'COMPLETED',
      reproducibility_token: { schema_version: '2.0', random_seed: 42 },
      search_result: {
        experiment_id: 'exp-viz-01',
        problem_type: 'coin_change',
        strategy_id: 'largest_denomination_first',
        oracle_id: 'dp_exact',
        mode: 'ANY',
        strategy: 'EXHAUSTIVE',
        has_counterexample: true,
        instances_evaluated: 17,
        counterexamples_found: 1,
        failure_rate: 1 / 17,
        worst_gap: 1,
        average_gap: 1,
        coverage: 'PARTIAL',
        coverage_ratio: 17 / 48,
        elapsed_time_ms: 4.2,
        estimated_space_size: 48,
        status_code: 0,
        status_message: 'Counterexample discovered',
        best_instance: { denominations: [1, 3, 4], target: 6 },
        best_greedy: {
          feasible: true,
          objective_value: 3,
          items_selected: [4, 1, 1],
          solution_description: 'Used 3 coins: [4, 1, 1]',
          metrics: { execution_time_ns: 12500, execution_time_ms: 0.0125, states_evaluated: 3 },
        },
        best_oracle: {
          confidence: 'EXACT',
          optimal_value: 2,
          items_selected: [3, 3],
          oracle_method: 'Unbounded Min-Coin DP',
          solution_description: 'Optimal 2 coins: [3, 3]',
          metrics: { execution_time_ns: 18200, execution_time_ms: 0.0182, states_evaluated: 6 },
        },
        best_verification: {
          status: 'OPTIMALITY_FAILURE',
          is_counterexample: true,
          greedy_value: 3,
          optimal_value: 2,
          absolute_gap: 1,
          relative_gap: 0.5,
          failure_percent: 50.0,
        },
        integrity_hash: 'aaaa1111bbbb2222cccc3333dddd4444eeee5555ffff66667777888899990000',
        result_digest: '1111222233334444555566667777888899990000aaaabbbbccccddddeeeeffff',
        reproducibility_token: { seed: 42 },
      },
    });

    vi.mocked(experimentsApi.getCounterexample).mockResolvedValue({
      experiment_id: 'exp-viz-01',
      has_counterexample: true,
      original_instance: { denominations: [1, 3, 4], target: 6 },
      minimal_instance: { denominations: [1, 3, 4], target: 6 },
      reduction_steps: 0,
      reduction_percent: 0,
      minimality_status: '1-minimal verified counterexample',
      ordering_criteria: 'Coin count then target',
      final_verification: {
        status: 'OPTIMALITY_FAILURE',
        is_counterexample: true,
        greedy_value: 3,
        optimal_value: 2,
        absolute_gap: 1,
        relative_gap: 0.5,
        failure_percent: 50.0,
      },
    });

    vi.mocked(experimentsApi.getForensics).mockResolvedValue({
      experiment_id: 'exp-viz-01',
      problem_type: 'coin_change',
      divergence_step_index: 0,
      critical_greedy_action: 'Selected coin 4',
      optimal_alternative_action: 'Optimal selection uses coin 3',
      causal_consequence: 'Greedily selecting coin 4 left residual 2 requiring 2 extra coins.',
      evidence_confidence: 'HIGH_CONFIDENCE_EVIDENCE',
      minimality_status: '1-minimal verified counterexample',
      greedy_trace: {
        total_steps: 3,
        steps: [
          {
            step_index: 0,
            action_description: 'Selected coin 4',
            heuristic_rule: 'Pick largest denomination <= remaining target',
            state_before: 'Remaining target: 6',
            state_after: 'Remaining target: 2',
            cumulative_objective: 1,
          },
          {
            step_index: 1,
            action_description: 'Selected coin 1',
            heuristic_rule: 'Pick largest denomination <= remaining target',
            state_before: 'Remaining target: 2',
            state_after: 'Remaining target: 1',
            cumulative_objective: 2,
          },
          {
            step_index: 2,
            action_description: 'Selected coin 1',
            heuristic_rule: 'Pick largest denomination <= remaining target',
            state_before: 'Remaining target: 1',
            state_after: 'Remaining target: 0',
            cumulative_objective: 3,
          },
        ],
      },
    });

    vi.mocked(experimentsApi.getExplanation).mockResolvedValue({
      experiment_id: 'exp-viz-01',
      problem_type: 'coin_change',
      status: 'COMPLETED',
      explanation: 'Greedy used 3 coins vs optimal 2 coins on {1,3,4} target 6.',
      sections: ['Greedy used 3 coins vs optimal 2 coins.'],
      source: 'TEMPLATE',
      disclaimer: 'Deterministic template explanation.',
    });

    render(
      <MemoryRouter initialEntries={['/visualizer']}>
        <AppRoutes />
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText(/Interactive Implementation & Counterexample Visualizer/i)).toBeInTheDocument();
    });

    // All 8 pipeline stage nodes are present
    expect(screen.getByTestId('pipeline-node-input')).toBeInTheDocument();
    expect(screen.getByTestId('pipeline-node-validation')).toBeInTheDocument();
    expect(screen.getByTestId('pipeline-node-selection')).toBeInTheDocument();
    expect(screen.getByTestId('pipeline-node-greedy')).toBeInTheDocument();
    expect(screen.getByTestId('pipeline-node-oracle')).toBeInTheDocument();
    expect(screen.getByTestId('pipeline-node-comparison')).toBeInTheDocument();
    expect(screen.getByTestId('pipeline-node-counterexample')).toBeInTheDocument();
    expect(screen.getByTestId('pipeline-node-summary')).toBeInTheDocument();

    fireEvent.click(screen.getByTestId('viz-run-full'));

    await waitFor(() => {
      expect(experimentsApi.run).toHaveBeenCalledWith('exp-viz-01');
      expect(screen.getByText('COUNTEREXAMPLE VERIFIED')).toBeInTheDocument();
    });

    // Expand technical details drawer
    fireEvent.click(screen.getByTestId('toggle-stage-tech'));
    expect(screen.getByTestId('stage-tech-drawer')).toBeInTheDocument();

    // Verify greedy trace step navigation & element selection comparison rendered real data
    const execSection = screen.getByLabelText('Algorithm execution and comparison');
    expect(within(execSection).getByText('Selected coin 4')).toBeInTheDocument();
    fireEvent.click(screen.getByRole('button', { name: 'Next decision step' }));
    expect(within(execSection).getByText('Selected coin 1')).toBeInTheDocument();
    expect(screen.getAllByText('GREEDY MISTAKE')).toHaveLength(2);
    expect(screen.getByText('MISSED BY GREEDY')).toBeInTheDocument();

    // Verify Counterexample Discovery Tree details
    const treeSection = screen.getByLabelText('Counterexample discovery tree');
    expect(within(treeSection).getByText('16 Passed Cases')).toBeInTheDocument();
    expect(within(treeSection).getByText('1 Failed Cases')).toBeInTheDocument();
    expect(within(treeSection).getByText('Optimal selection uses coin 3')).toBeInTheDocument();

    // Verify HTTP execution logs recorded real calls and can expand payload
    const inspectBtns = screen.getAllByRole('button', { name: /Inspect Payload/i });
    expect(inspectBtns.length).toBeGreaterThanOrEqual(4);
    fireEvent.click(inspectBtns[0]);
    expect(screen.getByLabelText('Response Payload')).toBeInTheDocument();

    // Prev stage navigation and Reset control
    fireEvent.click(screen.getByRole('button', { name: 'Previous pipeline stage' }));
    expect(screen.getByRole('region', { name: /Stage 07: Counterexample Detection/i })).toBeInTheDocument();

    fireEvent.click(screen.getByTestId('viz-reset'));
    expect(screen.queryByText('COUNTEREXAMPLE VERIFIED')).not.toBeInTheDocument();
  });

  it('supports step-by-step backend phase execution and handles HTTP 422 invalid input cleanly', async () => {
    vi.mocked(experimentsApi.create).mockResolvedValue({
      id: 'exp-bad-01',
      name: 'Invalid Test',
      problem_type: 'coin_change',
      status: 'CREATED',
      has_counterexample: false,
      instances_evaluated: 0,
      created_at: '2026-12-01T10:00:00Z',
    });
    vi.mocked(experimentsApi.validate).mockRejectedValue({
      experiment_id: 'exp-bad-01',
      is_valid: false,
      status: 'INVALID',
      estimated_space_size: 0,
      warnings: [],
      validation_errors: [
        {
          field: 'denomination_range',
          rejected_value: '{min: 20, max: 5}',
          message: 'Minimum value (20) cannot exceed maximum value (5) for range denomination_range.',
        },
      ],
    });

    render(
      <MemoryRouter initialEntries={['/visualizer']}>
        <AppRoutes />
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByTestId('viz-step-execute')).toBeInTheDocument();
    });

    // Step 1: create
    fireEvent.click(screen.getByTestId('viz-step-execute'));
    await waitFor(() => {
      expect(experimentsApi.create).toHaveBeenCalledTimes(1);
    });

    // Step 2: validate -> catches 422 ValidationResult
    fireEvent.click(screen.getByTestId('viz-step-execute'));
    await waitFor(() => {
      expect(screen.getByText(/Stage 2 Validation Failed \(HTTP 422/i)).toBeInTheDocument();
    });
    expect(experimentsApi.run).not.toHaveBeenCalled();
  });

  it('handles NO_COUNTEREXAMPLE runs honestly without fabricating traces', async () => {
    vi.mocked(experimentsApi.create).mockResolvedValue({
      id: 'exp-ok-01',
      name: 'Canonical Check',
      problem_type: 'coin_change',
      status: 'CREATED',
      has_counterexample: false,
      instances_evaluated: 0,
      created_at: '2026-12-01T10:00:00Z',
    });
    vi.mocked(experimentsApi.validate).mockResolvedValue({
      experiment_id: 'exp-ok-01',
      is_valid: true,
      status: 'VALID',
      estimated_space_size: 10,
      warnings: [],
      validation_errors: [],
    });
    vi.mocked(experimentsApi.run).mockResolvedValue({
      experiment_id: 'exp-ok-01',
      status: 'NO_COUNTEREXAMPLE',
      reproducibility_token: null,
      search_result: {
        experiment_id: 'exp-ok-01',
        problem_type: 'coin_change',
        strategy_id: 'largest_denomination_first',
        oracle_id: 'dp_exact',
        mode: 'ANY',
        strategy: 'EXHAUSTIVE',
        has_counterexample: false,
        instances_evaluated: 10,
        counterexamples_found: 0,
        failure_rate: 0,
        worst_gap: 0,
        average_gap: 0,
        coverage: 'EXHAUSTIVE',
        coverage_ratio: 1,
        elapsed_time_ms: 1.5,
        estimated_space_size: 10,
        status_code: 0,
        status_message: 'Exhaustive search found no counterexample',
        best_instance: null,
        best_greedy: null,
        best_oracle: null,
        best_verification: null,
        reproducibility_token: null,
      },
    });
    vi.mocked(experimentsApi.getExplanation).mockResolvedValue({
      experiment_id: 'exp-ok-01',
      problem_type: 'coin_change',
      status: 'NO_COUNTEREXAMPLE',
      explanation: 'No counterexample discovered across 10 instances.',
      sections: ['All 10 evaluated candidates matched optimal.'],
      source: 'TEMPLATE',
      disclaimer: 'Deterministic explanation.',
    });

    render(
      <MemoryRouter initialEntries={['/visualizer']}>
        <AppRoutes />
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByTestId('viz-run-full')).toBeInTheDocument();
    });

    fireEvent.click(screen.getByTestId('viz-run-full'));

    await waitFor(() => {
      expect(screen.getByText('ZERO COUNTEREXAMPLES FOUND')).toBeInTheDocument();
      expect(screen.getByText(/so no synthetic step-by-step trace is fabricated here/i)).toBeInTheDocument();
    });
    expect(experimentsApi.getCounterexample).not.toHaveBeenCalled();
  });

  it('classifies step actions and builds accurate element diffs from backend data', () => {
    expect(
      classifyStepAction({
        step_index: 0,
        action_description: 'Skipped Item 2 (exceeds capacity)',
        heuristic_rule: 'Density',
        state_before: 'cap=2',
        state_after: 'cap=2',
        cumulative_objective: 0,
      })
    ).toBe('rejected');

    const rows = buildElementComparison(
      'knapsack_01',
      {
        capacity: 4,
        items: [
          { id: 1, value: 13, weight: 2 },
          { id: 2, value: 20, weight: 4 },
        ],
      },
      {
        feasible: true,
        objective_value: 13,
        items_selected: [1],
        solution_description: 'Item 1',
      },
      {
        confidence: 'EXACT',
        optimal_value: 20,
        items_selected: [2],
        oracle_method: 'dp_exact',
        solution_description: 'Item 2',
      }
    );
    expect(rows).toHaveLength(2);
    expect(rows[0].status).toBe('greedy_only');
    expect(rows[1].status).toBe('optimal_only');
  });

  it('aligns element comparison and descriptions with minimized vs initial witness trace toggle', () => {
    const initialGreedyStep = {
      step_index: 0,
      action_description: 'Selected coin 8',
      heuristic_rule: 'Largest first',
      state_before: 'Remaining target: 17',
      state_after: 'Remaining target: 9',
      cumulative_objective: 1,
    };
    const minimizedGreedyStep = {
      step_index: 0,
      action_description: 'Selected coin 7',
      heuristic_rule: 'Largest first',
      state_before: 'Remaining target: 8',
      state_after: 'Remaining target: 1',
      cumulative_objective: 1,
    };

    render(
      <AlgorithmExecutionPanel
        problemType="coin_change"
        problemMetadata={SAMPLE_PROBLEMS[0]}
        executionResult={{
          experiment_id: 'exp-coin-min',
          status: 'COMPLETED',
          reproducibility_token: null,
          search_result: {
            experiment_id: 'exp-coin-min',
            problem_type: 'coin_change',
            strategy_id: 'largest_denomination_first',
            oracle_id: 'dp_exact',
            mode: 'ANY',
            strategy: 'EXHAUSTIVE',
            has_counterexample: true,
            instances_evaluated: 5,
            counterexamples_found: 1,
            failure_rate: 0.2,
            worst_gap: 1,
            average_gap: 1,
            coverage: 'PARTIAL',
            coverage_ratio: 0.1,
            elapsed_time_ms: 1.2,
            estimated_space_size: 50,
            status_code: 0,
            status_message: 'Found',
            best_instance: { denominations: [2, 7, 8], target: 17 },
            best_greedy: {
              feasible: true,
              objective_value: 2,
              items_selected: [8, 7, 2],
              solution_description: 'PRE_MIN_DESC_17',
              trace: { total_steps: 1, steps: [initialGreedyStep] },
            },
            best_oracle: {
              confidence: 'EXACT',
              optimal_value: 3,
              items_selected: [8, 7, 2],
              oracle_method: 'dp_exact',
              solution_description: 'PRE_MIN_ORACLE_17',
            },
            best_verification: {
              status: 'OPTIMALITY_FAILURE',
              is_counterexample: true,
              greedy_value: 4,
              optimal_value: 3,
              absolute_gap: 1,
              relative_gap: 1.33,
              failure_percent: 33.3,
            },
            reproducibility_token: null,
          },
        }}
        counterexample={{
          experiment_id: 'exp-coin-min',
          has_counterexample: true,
          original_instance: { denominations: [2, 7, 8], target: 17 },
          minimal_instance: { denominations: [2, 7], target: 8 },
          reduction_steps: 2,
          reduction_percent: 40,
          minimality_status: '1-minimal verified',
          ordering_criteria: 'Coin count',
          final_verification: {
            status: 'FEASIBILITY_FAILURE',
            is_counterexample: true,
            greedy_value: 0,
            optimal_value: 4,
            absolute_gap: 0,
            relative_gap: 1,
            failure_percent: 100,
          },
        }}
        forensics={{
          experiment_id: 'exp-coin-min',
          problem_type: 'coin_change',
          greedy_feasible: false,
          greedy_objective: null,
          optimal_objective: 4,
          greedy_items_selected: [],
          oracle_items_selected: [2, 2, 2, 2],
          greedy_solution: 'MIN_INFEASIBLE_DESC_8',
          optimal_solution: 'MIN_ORACLE_4_COINS',
          divergence_step_index: 0,
          critical_greedy_action: 'Selected coin 7',
          optimal_alternative_action: 'Optimal selection uses coin 2',
          causal_consequence: 'Dead-end on remainder 1.',
          evidence_confidence: 'HIGH_CONFIDENCE_EVIDENCE',
          minimality_status: '1-minimal verified',
          greedy_trace: { total_steps: 1, steps: [minimizedGreedyStep] },
        }}
      />
    );

    const execSection = screen.getByLabelText('Algorithm execution and comparison');
    expect(within(execSection).getByText('MIN_INFEASIBLE_DESC_8')).toBeInTheDocument();
    expect(within(execSection).getByText('MIN_ORACLE_4_COINS')).toBeInTheDocument();
    expect(within(execSection).queryByText('PRE_MIN_DESC_17')).not.toBeInTheDocument();
    expect(within(execSection).queryByText('Coin 8')).not.toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: 'Initial Witness Trace' }));
    expect(within(execSection).getByText('PRE_MIN_DESC_17')).toBeInTheDocument();
    expect(within(execSection).getByText('PRE_MIN_ORACLE_17')).toBeInTheDocument();
    expect(within(execSection).getByText('Coin 8')).toBeInTheDocument();
  });
});
