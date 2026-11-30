import { fireEvent, render, screen, waitFor } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { NewExperimentPage } from '../pages/NewExperimentPage';
import { ThemeProvider } from '../components/ThemeProvider';
import { ToastProvider } from '../components/ToastProvider';

describe('Tier 6 NewExperimentPage problem family wizard support', () => {
  afterEach(() => {
    vi.restoreAllMocks();
  });

  it('loads set_cover and bin_packing strategies and renders family-specific search space bounds', async () => {
    const mockFetch = vi.fn().mockImplementation((url: string) => {
      if (url.endsWith('/problems')) {
        return Promise.resolve({
          ok: true,
          json: async () => [
            {
              id: 'set_cover',
              name: 'Set Cover Problem',
              description: 'Minimum subset cover',
              objective: 'MINIMIZE',
              strategies: [
                { id: 'max_newly_covered', name: 'Max Newly Covered Elements', is_default: true },
              ],
              oracles: [
                { id: 'subset_dp_exact', name: 'Universe Bitmask Shortest-Path BFS', confidence: 'EXACT', is_default: true },
              ],
            },
            {
              id: 'bin_packing',
              name: 'Bin Packing Problem',
              description: 'Minimum bins',
              objective: 'MINIMIZE',
              strategies: [
                { id: 'first_fit_decreasing', name: 'First Fit Decreasing (FFD)', is_default: true },
                { id: 'best_fit_decreasing', name: 'Best Fit Decreasing (BFD)', is_default: false },
              ],
              oracles: [
                { id: 'held_karp_exact', name: 'Exact Subset DP', confidence: 'EXACT', is_default: true },
              ],
            },
          ],
        });
      }
      return Promise.resolve({ ok: true, json: async () => ({}) });
    });

    vi.stubGlobal('fetch', mockFetch);

    render(
      <MemoryRouter>
        <ThemeProvider>
          <ToastProvider>
            <NewExperimentPage />
          </ToastProvider>
        </ThemeProvider>
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Set Cover Problem')).toBeInTheDocument();
      expect(screen.getByText('Bin Packing Problem')).toBeInTheDocument();
    });

    // Select Bin Packing in Step 1, continue to Step 2, verify Bin Capacity Range (C) appears
    fireEvent.click(screen.getByText('Bin Packing Problem'));
    fireEvent.click(screen.getByRole('button', { name: /^Next/i }));

    await waitFor(() => {
      expect(screen.getByText(/Bin Capacity Range \(C\)/i)).toBeInTheDocument();
    });
  });
});
