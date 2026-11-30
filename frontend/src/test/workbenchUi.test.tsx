import { describe, it, expect, vi, beforeEach } from 'vitest';
import { render, screen, fireEvent, waitFor, act } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { AppRoutes } from '../App';
import { ReplayPlayer } from '../components/ReplayPlayer';
import { CodeBlock } from '../components/Shared';
import { ToastProvider } from '../components/ToastProvider';
import { problemsApi, experimentsApi } from '../api';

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

describe('Tier 2 Research Workbench UI Shell, Theme Toggle, Replay Player & States', () => {
  beforeEach(() => {
    vi.clearAllMocks();
    window.localStorage.clear();
    document.documentElement.dataset.theme = 'light';
    vi.mocked(problemsApi.list).mockResolvedValue([
      {
        id: 'coin_change',
        name: 'Coin Change',
        description: 'Fewest coins.',
        objective: 'MINIMIZE',
        strategies: [{ id: 'largest_denomination_first', name: 'Largest First', default: true }],
        oracles: [{ id: 'dp_exact', name: 'DP Exact', confidence: 'EXACT', default: true }],
      },
    ]);
    vi.mocked(experimentsApi.list).mockResolvedValue({
      content: [],
      page: 0,
      size: 50,
      total_elements: 0,
      total_pages: 0,
    });
  });

  it('renders AppShell navigation, respects prefers-color-scheme fallback, and toggles theme safely', async () => {
    const matchMock = vi.fn().mockReturnValue({ matches: true });
    Object.defineProperty(window, 'matchMedia', { writable: true, value: matchMock });

    render(
      <MemoryRouter initialEntries={['/']}>
        <AppRoutes />
      </MemoryRouter>
    );

    expect(screen.getByRole('navigation', { name: 'Main navigation' })).toBeInTheDocument();
    expect(document.documentElement.dataset.theme).toBe('dark');

    const toggle = screen.getByTestId('theme-toggle');
    fireEvent.click(toggle);
    expect(document.documentElement.dataset.theme).toBe('light');
    expect(window.localStorage.getItem('gb-workbench-theme')).toBe('light');

    // Mobile drawer menu toggle
    const menuBtn = screen.getByRole('button', { name: 'Toggle navigation menu' });
    expect(menuBtn).toHaveAttribute('aria-expanded', 'false');
    fireEvent.click(menuBtn);
    expect(menuBtn).toHaveAttribute('aria-expanded', 'true');

    await waitFor(() => {
      expect(screen.getByText('Problem Families')).toBeInTheDocument();
    });
  });

  it('shows ErrorState and retries when HomePage backend telemetry fails', async () => {
    vi.mocked(problemsApi.list).mockRejectedValueOnce({ status: 503, detail: 'Backend offline' });
    vi.mocked(experimentsApi.list).mockRejectedValueOnce({ status: 503, detail: 'Backend offline' });

    render(
      <MemoryRouter initialEntries={['/']}>
        <AppRoutes />
      </MemoryRouter>
    );

    await waitFor(() => {
      expect(screen.getByText('Could not reach backend telemetry')).toBeInTheDocument();
    });

    vi.mocked(problemsApi.list).mockResolvedValueOnce([]);
    vi.mocked(experimentsApi.list).mockResolvedValueOnce({
      content: [],
      page: 0,
      size: 50,
      total_elements: 0,
      total_pages: 0,
    });

    fireEvent.click(screen.getByRole('button', { name: 'Try Again' }));
    await waitFor(() => {
      expect(screen.getByText('No experiments recorded yet')).toBeInTheDocument();
    });
  });

  it('controls step-by-step ReplayPlayer via scrubber, navigation buttons, Jump to Divergence, and Play/Pause', () => {
    vi.useFakeTimers();

    render(
      <ReplayPlayer
        divergenceStepIndex={0}
        criticalGreedyAction="Picked coin 4"
        optimalAlternativeAction="Oracle picks coin 3"
        causalConsequence="Leaves remainder 2 requiring two 1-coins"
        greedyValue={3}
        optimalValue={2}
        absoluteGap={1}
        failurePercent={50}
        greedyItemsSelected={[4, 1, 1]}
        oracleItemsSelected={[3, 3]}
        steps={[
          {
            step_index: 0,
            action_description: 'Picked coin 4',
            heuristic_rule: 'Largest <= remaining',
            state_before: '6',
            state_after: '2',
            cumulative_objective: 1,
          },
          {
            step_index: 1,
            action_description: 'Picked coin 1',
            heuristic_rule: 'Largest <= remaining',
            state_before: '2',
            state_after: '1',
            cumulative_objective: 2,
          },
          {
            step_index: 2,
            action_description: 'Picked coin 1',
            heuristic_rule: 'Largest <= remaining',
            state_before: '1',
            state_after: '0',
            cumulative_objective: 3,
          },
        ]}
      />
    );

    expect(screen.getByText('Step 1 / 3')).toBeInTheDocument();
    expect(screen.getByText('Oracle picks coin 3')).toBeInTheDocument();
    expect(screen.getByText(/Gap: 1 \(50\.0%\)/)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: 'Next step' }));
    expect(screen.getByText('Step 2 / 3')).toBeInTheDocument();

    const scrubber = screen.getByLabelText('Replay step scrubber') as HTMLInputElement;
    fireEvent.change(scrubber, { target: { value: '2' } });
    expect(screen.getByText('Step 3 / 3')).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /Jump to Divergence/i }));
    expect(screen.getByText('Step 1 / 3')).toBeInTheDocument();

    const playBtn = screen.getByRole('button', { name: 'Play replay' });
    fireEvent.click(playBtn);
    act(() => {
      vi.advanceTimersByTime(1150);
    });
    expect(screen.getByText('Step 2 / 3')).toBeInTheDocument();

    vi.useRealTimers();
  });

  it('copies CodeBlock contents and displays accessible toast', async () => {
    const writeText = vi.fn().mockResolvedValue(undefined);
    Object.defineProperty(navigator, 'clipboard', { writable: true, value: { writeText } });

    render(
      <ToastProvider>
        <CodeBlock label="Sample Config" code='{"target":6}' />
      </ToastProvider>
    );

    fireEvent.click(screen.getByRole('button', { name: 'Copy Sample Config' }));
    await waitFor(() => {
      expect(screen.getByText('Copied to clipboard')).toBeInTheDocument();
    });
    expect(writeText).toHaveBeenCalledWith('{"target":6}');
  });
});
