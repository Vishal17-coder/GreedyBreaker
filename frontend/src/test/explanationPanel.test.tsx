import { describe, it, expect, vi, beforeEach } from 'vitest';
import { render, screen, fireEvent, waitFor } from '@testing-library/react';
import { ExplanationPanel } from '../components/ExplanationPanel';
import { chatApi, experimentsApi } from '../api';

vi.mock('../api', async () => {
  const actual = await vi.importActual<typeof import('../api')>('../api');
  return {
    ...actual,
    chatApi: {
      getStatus: vi.fn(),
      ask: vi.fn(),
    },
    experimentsApi: {
      getExplanation: vi.fn(),
    },
  };
});

describe('H8/H9 ExplanationPanel UI States', () => {
  beforeEach(() => {
    vi.clearAllMocks();
  });

  it('shows loading state initially and renders deterministic explanation with chat hidden when disabled', async () => {
    let resolveExp!: (val: Awaited<ReturnType<typeof experimentsApi.getExplanation>>) => void;
    vi.mocked(experimentsApi.getExplanation).mockReturnValue(
      new Promise((r) => { resolveExp = r; })
    );
    vi.mocked(chatApi.getStatus).mockResolvedValue({ enabled: false, providerConfigured: false });

    render(<ExplanationPanel experimentId="exp-1" status="COMPLETED" />);
    expect(screen.getByText(/Building deterministic explanation/i)).toBeInTheDocument();

    resolveExp({
      experiment_id: 'exp-1',
      problem_type: 'coin_change',
      status: 'COMPLETED',
      explanation: 'Greedy chose [4, 1, 1] vs exact [3, 3].',
      sections: ['Forensic Divergence (Step 0): Selected coin 4'],
      source: 'TEMPLATE',
      disclaimer: 'Deterministic explanation from stored forensics data, not a mathematical proof',
    });

    await waitFor(() => {
      expect(screen.getByText('Greedy chose [4, 1, 1] vs exact [3, 3].')).toBeInTheDocument();
    });
    expect(screen.getByText('Deterministic explanation')).toBeInTheDocument();
    expect(screen.queryByText('Ask AI to elaborate')).not.toBeInTheDocument();
  });

  it('shows error state and retries deterministic explanation', async () => {
    vi.mocked(chatApi.getStatus).mockResolvedValue({ enabled: false, providerConfigured: false });
    vi.mocked(experimentsApi.getExplanation)
      .mockRejectedValueOnce({ status: 500, detail: 'Temporary storage read issue' })
      .mockResolvedValueOnce({
        experiment_id: 'exp-1',
        problem_type: 'coin_change',
        status: 'NO_COUNTEREXAMPLE',
        explanation: 'Recovered deterministic explanation.',
        sections: [],
        source: 'TEMPLATE',
        disclaimer: 'Deterministic explanation from stored forensics data, not a mathematical proof',
      });

    render(<ExplanationPanel experimentId="exp-1" status="NO_COUNTEREXAMPLE" />);
    await waitFor(() => {
      expect(screen.getByText('Temporary storage read issue')).toBeInTheDocument();
    });

    fireEvent.click(screen.getByRole('button', { name: 'Retry Explanation' }));
    await waitFor(() => {
      expect(screen.getByText('Recovered deterministic explanation.')).toBeInTheDocument();
    });
  });

  it('displays AI-generated label on LLM reply, deterministic label on fallback, and handles 429 rate limits', async () => {
    vi.mocked(experimentsApi.getExplanation).mockResolvedValue({
      experiment_id: 'exp-1',
      problem_type: 'coin_change',
      status: 'COMPLETED',
      explanation: 'Stored deterministic summary.',
      sections: [],
      source: 'TEMPLATE',
      disclaimer: 'Deterministic explanation from stored forensics data, not a mathematical proof',
    });
    vi.mocked(chatApi.getStatus).mockResolvedValue({ enabled: true, providerConfigured: true });

    render(<ExplanationPanel experimentId="exp-1" status="COMPLETED" />);
    await waitFor(() => {
      expect(screen.getByText('Ask AI to elaborate')).toBeInTheDocument();
    });

    // 1. LLM response shows AI-generated label
    vi.mocked(chatApi.ask).mockResolvedValueOnce({
      experimentId: 'exp-1',
      reply: 'Picking coin 4 leaves remainder 2.',
      source: 'LLM',
      disclaimer: 'AI-generated explanation, not a proof',
    });
    const input = screen.getByLabelText('Ask AI to elaborate question');
    fireEvent.change(input, { target: { value: 'Why did coin 4 lose?' } });
    fireEvent.click(screen.getByRole('button', { name: 'Ask' }));

    await waitFor(() => {
      expect(screen.getByText('Picking coin 4 leaves remainder 2.')).toBeInTheDocument();
    });
    expect(screen.getByText('AI-generated explanation, not a proof')).toBeInTheDocument();

    // 2. Fallback TEMPLATE reply inside chat shows Deterministic explanation label
    vi.mocked(chatApi.ask).mockResolvedValueOnce({
      experimentId: 'exp-1',
      reply: 'Fallback template response.',
      source: 'TEMPLATE',
      disclaimer: 'Deterministic explanation from stored forensics data, not a mathematical proof',
    });
    fireEvent.change(input, { target: { value: 'Show step 0' } });
    fireEvent.click(screen.getByRole('button', { name: 'Ask' }));

    await waitFor(() => {
      expect(screen.getByText('Fallback template response.')).toBeInTheDocument();
    });
    expect(screen.getAllByText('Deterministic explanation').length).toBeGreaterThanOrEqual(2);

    // 3. 429 rate-limit error
    vi.mocked(chatApi.ask).mockRejectedValueOnce({ status: 429, detail: 'Too many requests' });
    fireEvent.change(input, { target: { value: 'Another question' } });
    fireEvent.click(screen.getByRole('button', { name: 'Ask' }));

    await waitFor(() => {
      expect(screen.getByText(/Rate limit exceeded \(maximum 10 requests\/minute\)/i)).toBeInTheDocument();
    });
  });
});
