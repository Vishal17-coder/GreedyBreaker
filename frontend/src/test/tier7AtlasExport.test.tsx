import { fireEvent, render, screen, waitFor } from '@testing-library/react';
import { MemoryRouter, Route, Routes } from 'react-router-dom';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { ExperimentDetailPage } from '../pages/ExperimentDetailPage';
import { ExperimentsPage } from '../pages/ExperimentsPage';
import { FailureAtlasPage } from '../pages/FailureAtlasPage';
import { ThemeProvider } from '../components/ThemeProvider';
import { ToastProvider } from '../components/ToastProvider';
import { getErrorMessage } from '../api';
import {
  buildCounterexampleGoogleTestExport,
  buildCounterexampleJsonExport,
  buildCounterexampleLatexExport,
} from '../utils/counterexampleExport';
import type { CounterexampleDTO, ExperimentDetail } from '../types';

const SAMPLE_EXP: ExperimentDetail = {
  id: 'exp-setcover-1',
  name: 'Set Cover Test',
  description: 'Chvatal witness',
  problem_type: 'set_cover',
  status: 'COMPLETED',
  created_at: '2026-11-30T00:00:00Z',
  updated_at: '2026-11-30T00:00:01Z',
  configuration: {
    strategy_id: 'max_newly_covered',
    oracle_id: 'subset_dp_exact',
    mode: 'ANY',
    strategy: 'GUIDED',
    random_seed: 42,
    max_candidates: 50,
    max_time_ms: 5000,
    search_space: {} as ExperimentDetail['configuration']['search_space'],
  },
  summary: {
    instances_evaluated: 1,
    counterexamples_count: 1,
    has_counterexample: true,
    worst_gap: 1.0,
    integrity_hash: 'abc123',
    result_digest: 'def456',
  },
};

const SAMPLE_CX: CounterexampleDTO = {
  experiment_id: 'exp-setcover-1',
  has_counterexample: true,
  reduction_steps: 1,
  reduction_percent: 24.4,
  minimality_status: '1-minimal verified',
  ordering_criteria: '1. Minimal element count',
  original_instance: { universe_size: 6, subsets: [{ id: 1, elements: [0, 2, 4] }] },
  minimal_instance: { universe_size: 6, subsets: [{ id: 1, elements: [0, 2, 4] }, { id: 2, elements: [1, 3, 5] }, { id: 3, elements: [0, 1, 2, 3] }] },
  final_verification: {
    status: 'OPTIMALITY_FAILURE',
    is_counterexample: true,
    greedy_value: 3,
    optimal_value: 2,
    absolute_gap: 1,
    relative_gap: 0.5,
    failure_percent: 50,
  },
};

describe('Tier 7 Witness Exporters & Failure Atlas', () => {
  afterEach(() => {
    vi.restoreAllMocks();
  });

  it('formats minimal counterexample exports cleanly into JSON, LaTeX, and GoogleTest C++', () => {
    const json = buildCounterexampleJsonExport(SAMPLE_EXP, SAMPLE_CX);
    expect(JSON.parse(json).integrity_hash).toBe('abc123');
    expect(json).toContain('max_newly_covered');

    const tex = buildCounterexampleLatexExport(SAMPLE_EXP, SAMPLE_CX);
    expect(tex).toContain('\\begin{tabular}');
    expect(tex).toContain('set\\_cover');

    const cpp = buildCounterexampleGoogleTestExport(SAMPLE_EXP, SAMPLE_CX);
    expect(cpp).toContain('TEST(ExportedCounterexampleTest, Regression_set_cover)');
    expect(cpp).toContain('EXPECT_DOUBLE_EQ(report.verification.optimal_value, 2)');
  });

  it('renders CounterexampleTab export tabs inside ExperimentDetailPage', async () => {
    vi.stubGlobal('fetch', vi.fn().mockImplementation((url: string) => {
      if (url.endsWith('/counterexamples')) return Promise.resolve({ ok: true, json: async () => SAMPLE_CX });
      if (url.endsWith('/results')) return Promise.resolve({ ok: true, json: async () => ({}) });
      if (url.endsWith('/forensics')) return Promise.resolve({ ok: true, json: async () => null });
      return Promise.resolve({ ok: true, json: async () => SAMPLE_EXP });
    }));

    render(
      <MemoryRouter initialEntries={['/experiments/exp-setcover-1?tab=counterexample']}>
        <ThemeProvider>
          <ToastProvider>
            <Routes>
              <Route path="/experiments/:id" element={<ExperimentDetailPage />} />
            </Routes>
          </ToastProvider>
        </ThemeProvider>
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Export Minimal Witness')).toBeInTheDocument();
    });

    fireEvent.click(screen.getByRole('tab', { name: 'GoogleTest Regression' }));
    expect(screen.getByText(/TEST\(ExportedCounterexampleTest, Regression_set_cover\)/)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('tab', { name: 'LaTeX Figure' }));
    expect(screen.getByText(/\\begin\{tabular\}/)).toBeInTheDocument();
  });

  it('filters FailureAtlasPage across problem families and loads live counterexamples', async () => {
    vi.stubGlobal('fetch', vi.fn().mockResolvedValue({
      ok: true,
      json: async () => ({
        content: [
          {
            id: 'exp-live-1',
            name: 'Live Bin Packing FFD Break',
            problem_type: 'bin_packing',
            status: 'COMPLETED',
            created_at: '2026-11-30T00:00:00Z',
            instances_evaluated: 10,
            counterexamples_found: 1,
            has_counterexample: true,
          },
        ],
      }),
    }));

    render(
      <MemoryRouter initialEntries={['/atlas?family=bin_packing']}>
        <ThemeProvider>
          <ToastProvider>
            <FailureAtlasPage />
          </ToastProvider>
        </ThemeProvider>
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Live Bin Packing FFD Break')).toBeInTheDocument();
    });
    expect(screen.getByText('Bin Packing Universal Decreasing Trap (6 Items)')).toBeInTheDocument();
    expect(screen.queryByText('Set Cover Chvatal Overlap Trap')).not.toBeInTheDocument();
  });

  it('escapes LaTeX macros, C++ raw-string delimiters, and surfaces 422 validation_errors cleanly', () => {
    const hostileExp: ExperimentDetail = {
      ...SAMPLE_EXP,
      name: 'Test \\input{/etc/passwd}\n$x^{2}$ ~_#%&{}',
      configuration: {
        ...SAMPLE_EXP.configuration!,
        strategy_id: 'strat"); system("id"); //',
      },
    };
    const hostileCx: CounterexampleDTO = {
      ...SAMPLE_CX,
      minimal_instance: { trap: ')GBJSON"; evil();' },
    };

    const tex = buildCounterexampleLatexExport(hostileExp, hostileCx);
    expect(tex).toContain('\\textbackslash{}input\\{/etc/passwd\\}');
    expect(tex).not.toContain('\n$');
    expect(tex).toContain('\\textasciicircum{}');
    expect(tex).toContain('\\textasciitilde{}');

    const cpp = buildCounterexampleGoogleTestExport(hostileExp, hostileCx);
    expect(cpp).toContain('R"GBJSON_X(');
    expect(cpp).toContain(')GBJSON_X"');
    expect(cpp).toContain('"strat\\"); system(\\"id\\"); //"');

    const msg422 = getErrorMessage({
      is_valid: false,
      validation_errors: [
        { field: 'symbol_count.max', message: 'Exceeds N <= 14 cap' },
      ],
    });
    expect(msg422).toContain('symbol_count.max: Exceeds N <= 14 cap');

    const msg400 = getErrorMessage({
      status: 400,
      detail: 'Request payload failed schema validation.',
      errors: ['name: Experiment name cannot exceed 255 characters'],
    });
    expect(msg400).toContain('Experiment name cannot exceed 255 characters');
  });

  it('keeps filter dropdown accessible when ExperimentsPage API request fails', async () => {
    vi.stubGlobal('fetch', vi.fn().mockResolvedValue({
      ok: false,
      status: 400,
      json: async () => ({ status: 400, detail: 'Invalid filter query' }),
    }));

    render(
      <MemoryRouter>
        <ThemeProvider>
          <ToastProvider>
            <ExperimentsPage />
          </ToastProvider>
        </ThemeProvider>
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Invalid filter query')).toBeInTheDocument();
    });
    expect(screen.getByLabelText('Problem Family')).toBeInTheDocument();
  });
});
