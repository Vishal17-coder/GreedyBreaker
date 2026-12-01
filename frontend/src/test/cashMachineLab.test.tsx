import { fireEvent, render, screen, waitFor } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { CashMachineLabPage } from '../pages/CashMachineLabPage';
import { ThemeProvider } from '../components/ThemeProvider';
import { ToastProvider } from '../components/ToastProvider';

function renderCashMachineLab() {
  return render(
    <MemoryRouter>
      <ThemeProvider>
        <ToastProvider>
          <CashMachineLabPage />
        </ToastProvider>
      </ThemeProvider>
    </MemoryRouter>
  );
}

describe('CashMachineLabPage', () => {
  afterEach(() => {
    vi.restoreAllMocks();
  });

  it('audits reference currencies with provenance notices and repairs {1, 3, 4}', async () => {
    const mockFetch = vi.fn().mockImplementation((url: string) => {
      if (url.endsWith('/currencies/audit')) {
        return Promise.resolve({
          ok: true,
          json: async () => ({
            schema_version: '2.0',
            audited_count: 2,
            verification_notice: 'All reference denomination records are verified against central-bank, mint, and archival/literature references.',
            currencies: [
              {
                code: 'INR',
                name: 'Indian Rupee (Base 1 INR Units)',
                category: 'modern_fiat',
                minor_unit: 'rupee',
                source: 'Reserve Bank of India active whole-rupee coins and notes',
                source_name: 'Reserve Bank of India',
                reference_url: 'https://www.rbi.org.in/commonman/English/scripts/FAQs.aspx?Id=3158',
                verification_date: '2026-11-30',
                exclusions: '50 paise excluded as fractional minor unit under 1 INR scaling; INR 2000 withdrawn May 2023.',
                needs_verification: false,
                denominations: [1, 2, 5, 10, 20, 50, 100, 200, 500],
                verdict: 'CANONICAL',
                kozen_zaks_bound: 700,
                max_amount_checked: 699,
                amounts_checked: 699,
                smallest_counterexample: null,
                greedy_coins: [],
                optimal_coins: [],
                greedy_count: 0,
                optimal_count: 0,
                gap: 0,
                average_extra_coins: 0,
                max_extra_coins: 0,
                failed_amounts_count: 0,
                stats_checked_range: 699,
                theorem: 'Kozen-Zaks',
                complexity: 'O(nm)',
              },
              {
                code: 'SYNTH_134',
                name: 'Synthetic Textbook Counterexample {1, 3, 4}',
                category: 'synthetic',
                minor_unit: 'abstract unit',
                source: 'Synthetic Kozen-Zaks (1994) benchmark',
                source_name: 'Kozen & Zaks (1994)',
                reference_url: 'https://www.cs.cornell.edu/~kozen/Papers/change.pdf',
                verification_date: '2026-11-30',
                exclusions: 'Synthetic non-monetary counterexample.',
                needs_verification: false,
                denominations: [1, 3, 4],
                verdict: 'NON_CANONICAL',
                kozen_zaks_bound: 7,
                max_amount_checked: 6,
                amounts_checked: 6,
                smallest_counterexample: 6,
                greedy_coins: [4, 1, 1],
                optimal_coins: [3, 3],
                greedy_count: 3,
                optimal_count: 2,
                gap: 1,
                average_extra_coins: 0.167,
                max_extra_coins: 1,
                failed_amounts_count: 1,
                stats_checked_range: 6,
                theorem: 'Kozen-Zaks',
                complexity: 'O(nm)',
              },
            ],
          }),
        });
      }
      if (url.endsWith('/currencies/repair')) {
        return Promise.resolve({
          ok: true,
          json: async () => ({
            schema_version: '2.0',
            command: 'repair_coin',
            status: 'REPAIRED',
            original_denominations: [1, 3, 4],
            already_canonical: false,
            added_denomination: 2,
            repaired_denominations: [1, 2, 3, 4],
            candidates_tested: 1,
          }),
        });
      }
      return Promise.resolve({ ok: true, json: async () => ({}) });
    });

    vi.stubGlobal('fetch', mockFetch);
    renderCashMachineLab();

    await waitFor(() => {
      expect(screen.getByText(/INR — Indian Rupee/i)).toBeInTheDocument();
      expect(screen.getByText(/SYNTH_134/i)).toBeInTheDocument();
    });
    expect(screen.getByText(/Verified against central banks/i)).toBeInTheDocument();
    expect(screen.getAllByText(/verified \(2026-11-30\)/i).length).toBeGreaterThanOrEqual(2);

    fireEvent.click(screen.getByRole('button', { name: /Repair System/i }));

    await waitFor(() => {
      expect(screen.getAllByText(/REPAIRED/).length).toBeGreaterThanOrEqual(1);
      expect(screen.getByText(/"added": 2/)).toBeInTheDocument();
    });
  });

  it('runs bounded ATM audit and renders classic 500x1, 200x3, 100x0 @ 600 replay', async () => {
    const mockFetch = vi.fn().mockImplementation((url: string) => {
      if (url.endsWith('/currencies/audit')) {
        return Promise.resolve({
          ok: true,
          json: async () => ({
            schema_version: '2.0',
            audited_count: 0,
            verification_notice: 'Notice',
            currencies: [],
          }),
        });
      }
      if (url.endsWith('/atm/audit')) {
        return Promise.resolve({
          ok: true,
          json: async () => ({
            schema_version: '2.0',
            command: 'atm_audit',
            denominations: [500, 200, 100],
            counts: [1, 3, 0],
            min_amount: 600,
            max_amount: 600,
            step: 100,
            seed: 42,
            mc_trials: 30,
            greedy_fail_optimal_ok_count: 1,
            extra_note_count: 0,
            total_extra_notes: 0,
            outcomes: [
              {
                amount: 600,
                greedy_feasible: false,
                optimal_feasible: true,
                greedy_notes: 0,
                optimal_notes: 3,
                extra_notes: 0,
                greedy_breakdown: [1, 0, 0],
                optimal_breakdown: [0, 3, 0],
                outcome: 'GREEDY_FAILS_OPTIMAL_EXISTS',
              },
            ],
            monte_carlo: [
              {
                amount: 600,
                trials_run: 30,
                optimal_feasible_trials: 24,
                greedy_failures: 12,
                greedy_failure_rate: 0.5,
                avg_extra_notes: 0,
              },
            ],
          }),
        });
      }
      return Promise.resolve({ ok: true, json: async () => ({}) });
    });

    vi.stubGlobal('fetch', mockFetch);
    renderCashMachineLab();

    fireEvent.click(screen.getByRole('tab', { name: /Bounded ATM Cassette Simulator/i }));
    fireEvent.click(screen.getByRole('button', { name: /Preset: 500×1, 200×3, 100×0 @ 600/i }));

    await waitFor(() => {
      expect(screen.getAllByText(/GREEDY_FAILS_OPTIMAL_EXISTS/i).length).toBeGreaterThanOrEqual(1);
      expect(screen.getByText(/Worked Cash-Machine Failure Replay/i)).toBeInTheDocument();
      expect(screen.getByRole('img', { name: /Monte Carlo greedy failure rate/i })).toBeInTheDocument();
    });
  });
});
