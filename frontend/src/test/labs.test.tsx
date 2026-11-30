import { fireEvent, render, screen, waitFor } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { LabsPage } from '../pages/LabsPage';
import { ThemeProvider } from '../components/ThemeProvider';
import { ToastProvider } from '../components/ToastProvider';

function renderLabs() {
  return render(
    <MemoryRouter>
      <ThemeProvider>
        <ToastProvider>
          <LabsPage />
        </ToastProvider>
      </ThemeProvider>
    </MemoryRouter>
  );
}

describe('LabsPage', () => {
  afterEach(() => {
    vi.restoreAllMocks();
  });

  it('compares density greedy vs 1/2-approx and displays trajectory SVG with honesty disclaimer', async () => {
    const mockFetch = vi.fn().mockImplementation((_url: string, opts?: RequestInit) => {
      const bodyStr = String(opts?.body ?? '');
      const isHalf = bodyStr.includes('density_or_best_item');
      return Promise.resolve({
        ok: true,
        json: async () => ({
          schema_version: '2.0',
          command: 'ratio_hunt',
          problem_type: 'knapsack_01',
          strategy_id: isHalf ? 'density_or_best_item' : 'value_density_descending',
          oracle_id: 'dp_exact',
          objective_direction: 'MAXIMIZE',
          n: 4,
          scale_bound: 80,
          restarts: 6,
          steps_per_restart: 60,
          seed: 42,
          total_evaluations: 366,
          worst_ratio: isHalf ? 1.5 : 18.0,
          worst_gap: isHalf ? 20 : 68,
          greedy_value: isHalf ? 40 : 4,
          optimal_value: isHalf ? 60 : 72,
          unbounded_ratio_seen: false,
          best_instance: { capacity: 50, items: [{ id: 1, value: 4, weight: 1 }] },
          greedy_selection: [1],
          optimal_selection: [2],
          known_theoretical_bound: isHalf ? 'Theoretical guarantee <= 2.0' : 'Unbounded',
          theoretical_bound_numeric: isHalf ? 2.0 : null,
          disclaimer: 'Empirical seeded hill-climbing lower bound on worst-case ratio; NOT a formal mathematical proof.',
          trajectory: [
            { eval_index: 1, current_ratio: 1.5, best_ratio: 1.5 },
            { eval_index: 366, current_ratio: isHalf ? 1.5 : 18.0, best_ratio: isHalf ? 1.5 : 18.0 },
          ],
        }),
      });
    });

    vi.stubGlobal('fetch', mockFetch);
    renderLabs();

    fireEvent.click(screen.getByRole('button', { name: /Compare Density vs 1\/2-Approx/i }));

    await waitFor(() => {
      expect(screen.getByText('18.00x')).toBeInTheDocument();
      expect(screen.getByText('1.50x')).toBeInTheDocument();
      expect(screen.getByRole('img', { name: /Best observed approximation ratio trajectory/i })).toBeInTheDocument();
      expect(screen.getByText(/NOT a formal mathematical proof/i)).toBeInTheDocument();
    });
  });

  it('runs empirical complexity benchmark and plots log-log scaling curve with caveats', async () => {
    const mockFetch = vi.fn().mockResolvedValue({
      ok: true,
      json: async () => ({
        schema_version: '2.0',
        command: 'complexity_lab',
        problem_type: 'knapsack_01',
        strategy_id: 'value_density_descending',
        oracle_id: 'dp_exact',
        repeats: 7,
        seed: 42,
        empirical_greedy_slope: 1.08,
        greedy_r2: 0.991,
        empirical_oracle_slope: 1.94,
        oracle_r2: 0.998,
        theoretical_greedy: 'O(N log N)',
        theoretical_oracle: 'O(N * W)',
        caveat: 'Empirical log-log OLS slopes reflect container CPU scheduling; NOT a formal asymptotic proof.',
        points: [
          {
            n: 8,
            auxiliary_param: 96,
            batch_iterations: 16,
            greedy_median_ns: 900,
            greedy_iqr_ns: 40,
            oracle_median_ns: 3200,
            oracle_iqr_ns: 120,
            greedy_doubling_exponent: null,
            oracle_doubling_exponent: null,
          },
          {
            n: 16,
            auxiliary_param: 192,
            batch_iterations: 16,
            greedy_median_ns: 1900,
            greedy_iqr_ns: 80,
            oracle_median_ns: 12400,
            oracle_iqr_ns: 400,
            greedy_doubling_exponent: 1.08,
            oracle_doubling_exponent: 1.95,
          },
        ],
      }),
    });

    vi.stubGlobal('fetch', mockFetch);
    renderLabs();

    fireEvent.click(screen.getByRole('tab', { name: /Empirical Complexity Lab/i }));
    fireEvent.click(screen.getByRole('button', { name: /Run Complexity Benchmark/i }));

    await waitFor(() => {
      expect(screen.getByRole('img', { name: /Log-log empirical runtime scaling/i })).toBeInTheDocument();
      expect(screen.getByText(/NOT a formal asymptotic proof/i)).toBeInTheDocument();
      expect(screen.getAllByText(/N=16/).length).toBeGreaterThanOrEqual(1);
    });
  });
});
