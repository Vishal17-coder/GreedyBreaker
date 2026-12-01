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

  it('runs empirical complexity benchmark and plots log-log scaling curve with environment & caveats', async () => {
    const mockFetch = vi.fn().mockResolvedValue({
      ok: true,
      json: async () => ({
        schema_version: '2.0',
        command: 'complexity_lab',
        problem_type: 'knapsack_01',
        strategy_id: 'value_density_descending',
        oracle_id: 'dp_exact',
        warmup_iterations: 3,
        repeats: 7,
        seed: 42,
        timeout_ms: 15000,
        empirical_greedy_slope: 1.08,
        greedy_r2: 0.991,
        empirical_oracle_slope: 1.94,
        oracle_r2: 0.998,
        regression_reliable: false,
        regression_warning: 'Underconstrained regression: only 2 ladder points were provided.',
        theoretical_greedy: 'O(N log N)',
        theoretical_oracle: 'O(N * W)',
        auxiliary_scaling_rule: 'W = 12 * N',
        theoretical_model: {
          greedy_big_o: 'O(N log N)',
          oracle_big_o: 'O(N * W)',
          auxiliary_scaling_rule: 'W = 12 * N',
          is_asymptotic_proof: false,
        },
        caveat: 'Empirical log-log OLS slopes reflect container CPU scheduling; NOT a formal asymptotic proof.',
        methodology_warnings: [
          'CPU Scheduling & Frequency Scaling: affects finite-N variance.',
          'Docker Virtualization & JVM Warm-up: container limits add noise.',
        ],
        environment: {
          os: 'Linux',
          compiler: 'GNU g++ 14.4.0',
          cpu_model: 'Test CPU',
          logical_cpus: 8,
        },
        runtime_environment: {
          engine: { os: 'Linux', compiler: 'GNU g++ 14.4.0', cpu_model: 'Test CPU', logical_cpus: 8 },
          backend: { java_version: '21.0.12.1', ipc_roundtrip_ms: 14.2 },
        },
        benchmark_config: { problem_type: 'knapsack_01', sizes: [8, 16], repeats: 7, warmup_iterations: 3, seed: 42 },
        config_digest: '0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef',
        points: [
          {
            n: 8,
            auxiliary_param: 96,
            batch_iterations: 16,
            oracle_batch_iterations: 4,
            greedy_median_ns: 900,
            greedy_iqr_ns: 40,
            greedy_q1_ns: 880,
            greedy_q3_ns: 920,
            oracle_median_ns: 3200,
            oracle_iqr_ns: 120,
            oracle_q1_ns: 3140,
            oracle_q3_ns: 3260,
            greedy_doubling_exponent: null,
            oracle_doubling_exponent: null,
          },
          {
            n: 16,
            auxiliary_param: 192,
            batch_iterations: 16,
            oracle_batch_iterations: 4,
            greedy_median_ns: 1900,
            greedy_iqr_ns: 80,
            greedy_q1_ns: 1860,
            greedy_q3_ns: 1940,
            oracle_median_ns: 12400,
            oracle_iqr_ns: 400,
            oracle_q1_ns: 12200,
            oracle_q3_ns: 12600,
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
      expect(screen.getByText(/Underconstrained regression/i)).toBeInTheDocument();
      expect(screen.getByText(/Theoretical Complexity Bounds/i)).toBeInTheDocument();
      expect(screen.getByText(/Benchmark Environment, Caveats & Reproducibility/i)).toBeInTheDocument();
      expect(screen.getAllByText(/N=16/).length).toBeGreaterThanOrEqual(1);
    });
  });

  it('rejects non-ascending size progression client-side and surfaces timeout errors', async () => {
    const mockFetch = vi.fn().mockResolvedValue({
      ok: false,
      status: 408,
      json: async () => ({
        title: 'Request Timeout',
        status: 408,
        detail: 'Complexity benchmark timed out after 1 ms',
      }),
    });
    vi.stubGlobal('fetch', mockFetch);
    renderLabs();

    fireEvent.click(screen.getByRole('tab', { name: /Empirical Complexity Lab/i }));
    const sizesInput = screen.getByLabelText(/Input Size Progression/i);
    fireEvent.change(sizesInput, { target: { value: '32, 16' } });
    fireEvent.click(screen.getByRole('button', { name: /Run Complexity Benchmark/i }));

    await waitFor(() => {
      expect(screen.getByText(/strictly ascending without duplicates/i)).toBeInTheDocument();
    });
    expect(mockFetch).not.toHaveBeenCalled();

    fireEvent.change(sizesInput, { target: { value: '8, 16, 32, 64' } });
    fireEvent.click(screen.getByRole('button', { name: /Run Complexity Benchmark/i }));

    await waitFor(() => {
      expect(screen.getByText(/Complexity benchmark timed out after 1 ms/i)).toBeInTheDocument();
    });
  });
});
