import { describe, it, expect, vi, beforeEach } from 'vitest';
import { render, screen, fireEvent, waitFor } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { AppRoutes } from '../App';
import { certifierApi, experimentsApi, problemsApi } from '../api';

vi.mock('../api', async () => {
  const actual = await vi.importActual<typeof import('../api')>('../api');
  return {
    ...actual,
    problemsApi: { list: vi.fn().mockResolvedValue([]), get: vi.fn() },
    experimentsApi: {
      list: vi.fn().mockResolvedValue({ content: [], page: 0, size: 50, total_elements: 0, total_pages: 0 }),
    },
    certifierApi: {
      certifyCoinSystem: vi.fn(),
      certifyMatroid: vi.fn(),
    },
  };
});

describe('Tier 3 Theory Certifier Page', () => {
  beforeEach(() => {
    vi.clearAllMocks();
    vi.mocked(problemsApi.list).mockResolvedValue([]);
    vi.mocked(experimentsApi.list).mockResolvedValue({
      content: [],
      page: 0,
      size: 50,
      total_elements: 0,
      total_pages: 0,
    });
  });

  it('certifies coin system {1,3,4} NON_CANONICAL with smallest witness and replay player', async () => {
    vi.mocked(certifierApi.certifyCoinSystem).mockResolvedValueOnce({
      schema_version: '2.0',
      command: 'certify_coin',
      denominations: [1, 3, 4],
      verdict: 'NON_CANONICAL',
      kozen_zaks_bound: 7,
      max_amount_checked: 6,
      amounts_checked: 6,
      complexity: 'O(K * (c_{n-1} + c_n))',
      theorem: 'Kozen-Zaks (1994)',
      smallest_counterexample: 6,
      greedy_coins: [4, 1, 1],
      optimal_coins: [3, 3],
      greedy_count: 3,
      optimal_count: 2,
      gap: 1,
    });

    render(
      <MemoryRouter initialEntries={['/certifier']}>
        <AppRoutes />
      </MemoryRouter>
    );

    fireEvent.click(screen.getByRole('button', { name: 'Certify Coin System' }));
    await waitFor(() => {
      expect(screen.getAllByText('NON_CANONICAL').length).toBeGreaterThanOrEqual(1);
    });
    expect(screen.getByText(/Smallest counterexample found at target 6/i)).toBeInTheDocument();
    expect(screen.getByText('Step 1 / 3')).toBeInTheDocument();
  });

  it('switches to Matroid tab and renders constructive witness for 3-edge path matchings', async () => {
    vi.mocked(certifierApi.certifyMatroid).mockResolvedValueOnce({
      schema_version: '2.0',
      command: 'certify_matroid',
      preset: 'path3_matchings',
      ground_set_size: 3,
      labels: ['e1', 'e2', 'e3'],
      independent_set_count: 5,
      verdict: 'NOT_MATROID',
      axiom_non_empty: true,
      axiom_hereditary: true,
      axiom_exchange: false,
      axiom_violated: 'EXCHANGE',
      violating_pair: { a: [1], b: [0, 2], k: 1 },
      witness_weights: [2, 3, 2],
      greedy_result: { selected: [1], value: 3 },
      optimal_result: { selected: [0, 2], value: 4 },
      random_weight_trials_count: 0,
      all_trials_matched: false,
      random_weight_trials: [],
      theorem: 'Edmonds-Rado Theorem',
    });

    render(
      <MemoryRouter initialEntries={['/certifier']}>
        <AppRoutes />
      </MemoryRouter>
    );

    fireEvent.click(screen.getByRole('tab', { name: /Matroid Independence Certifier/i }));
    fireEvent.click(screen.getByRole('button', { name: 'Verify Matroid Axioms' }));

    await waitFor(() => {
      expect(screen.getByText('NOT_MATROID')).toBeInTheDocument();
    });
    expect(screen.getByText(/Violated EXCHANGE axiom/i)).toBeInTheDocument();
    expect(screen.getByText('Gap: 1')).toBeInTheDocument();
  });
});
