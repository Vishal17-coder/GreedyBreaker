import { useState, useEffect } from 'react';
import { chatApi, experimentsApi, getErrorMessage, isApiError } from '../api';
import type { ChatMessage, ExplanationResponse, ExperimentStatus } from '../types';
import { Spinner } from './Shared';

interface BubbleMsg {
  role: 'user' | 'assistant';
  text: string;
  source?: 'LLM' | 'TEMPLATE';
  disclaimer?: string;
}

export function ExplanationPanel({
  experimentId,
  status,
}: {
  experimentId: string;
  status: ExperimentStatus;
}) {
  const [deterministic, setDeterministic] = useState<ExplanationResponse | null>(null);
  const [detLoading, setDetLoading] = useState(true);
  const [detError, setDetError] = useState('');

  const [chatEnabled, setChatEnabled] = useState(false);
  const [providerConfigured, setProviderConfigured] = useState(false);
  const [messages, setMessages] = useState<BubbleMsg[]>([]);
  const [input, setInput] = useState('');
  const [loading, setLoading] = useState(false);
  const [errorMsg, setErrorMsg] = useState('');
  const [rateLimited, setRateLimited] = useState(false);

  const loadDeterministic = () => {
    setDetLoading(true);
    setDetError('');
    experimentsApi.getExplanation(experimentId)
      .then((res) => {
        setDeterministic(res);
      })
      .catch((e) => {
        setDetError(getErrorMessage(e));
      })
      .finally(() => {
        setDetLoading(false);
      });
  };

  useEffect(() => {
    let active = true;
    experimentsApi.getExplanation(experimentId)
      .then((res) => {
        if (active) {
          setDeterministic(res);
          setDetError('');
        }
      })
      .catch((e) => {
        if (active) setDetError(getErrorMessage(e));
      })
      .finally(() => {
        if (active) setDetLoading(false);
      });
    return () => { active = false; };
  }, [experimentId, status]);

  useEffect(() => {
    let active = true;
    chatApi.getStatus()
      .then((s) => {
        if (active) {
          setChatEnabled(Boolean(s?.enabled));
          setProviderConfigured(Boolean(s?.providerConfigured));
        }
      })
      .catch(() => {
        if (active) {
          setChatEnabled(false);
          setProviderConfigured(false);
        }
      });
    return () => { active = false; };
  }, []);

  async function handleSend() {
    const trimmed = input.trim();
    if (!trimmed || loading) return;
    const nextMsgs: BubbleMsg[] = [...messages, { role: 'user', text: trimmed }];
    setMessages(nextMsgs);
    setInput('');
    setLoading(true);
    setErrorMsg('');
    setRateLimited(false);

    try {
      const payload: ChatMessage[] = nextMsgs
        .filter((m) => m.role === 'user')
        .slice(-10)
        .map((m) => ({ role: 'user', text: m.text }));
      const res = await chatApi.ask(experimentId, payload);
      setMessages([
        ...nextMsgs,
        { role: 'assistant', text: res.reply, source: res.source, disclaimer: res.disclaimer },
      ]);
    } catch (e) {
      if (isApiError(e) && e.status === 429) {
        setRateLimited(true);
        setErrorMsg('Rate limit exceeded (maximum 10 requests/minute). Please wait before sending another question.');
      } else {
        setErrorMsg(getErrorMessage(e));
      }
    } finally {
      setLoading(false);
    }
  }

  return (
    <section className="card" style={{ marginTop: 'var(--space-6)' }} aria-label="Explain this result">
      <div className="card-header">
        <h2>Explain this result</h2>
        <span className="badge badge-neutral">Deterministic explanation</span>
      </div>
      <div className="card-body">
        {detLoading ? (
          <div className="flex items-center gap-2 text-secondary text-sm" role="status">
            <Spinner />
            <span>Building deterministic explanation from stored forensics…</span>
          </div>
        ) : detError ? (
          <div className="alert alert-danger" role="alert">
            <div className="alert-content text-sm">
              <div>{detError}</div>
              <button type="button" className="btn btn-secondary btn-sm" style={{ marginTop: 8 }} onClick={loadDeterministic}>
                Retry Explanation
              </button>
            </div>
          </div>
        ) : deterministic ? (
          <div>
            <p style={{ marginBottom: 'var(--space-3)' }}>{deterministic.explanation}</p>
            {deterministic.sections && deterministic.sections.length > 0 && (
              <ul className="text-sm text-secondary" style={{ paddingLeft: '18px', margin: '0 0 var(--space-3) 0' }}>
                {deterministic.sections.map((sec, idx) => (
                  <li key={idx} style={{ marginBottom: 4 }}>{sec}</li>
                ))}
              </ul>
            )}
            <div className="text-xs text-secondary">{deterministic.disclaimer}</div>
          </div>
        ) : null}

        {chatEnabled && (
          <div
            style={{
              marginTop: 'var(--space-5)',
              paddingTop: 'var(--space-4)',
              borderTop: '1px solid var(--color-border-subtle)',
            }}
          >
            <div className="flex items-center justify-between flex-wrap gap-2" style={{ marginBottom: 'var(--space-3)' }}>
              <h3 style={{ fontSize: '15px', margin: 0 }}>Ask AI to elaborate</h3>
              {!providerConfigured && (
                <span className="badge badge-neutral">No AI key configured — template fallback active</span>
              )}
            </div>

            {messages.length > 0 && (
              <div className="explain-thread">
                {messages.map((m, idx) => (
                  <div key={idx} className={`explain-msg ${m.role}`}>
                    <div>{m.text}</div>
                    {m.role === 'assistant' && (
                      <div style={{ marginTop: 6 }}>
                        <span
                          className={`badge ${m.source === 'LLM' ? 'badge-primary' : 'badge-neutral'}`}
                          style={{ fontSize: '11px' }}
                        >
                          {m.source === 'LLM'
                            ? 'AI-generated explanation, not a proof'
                            : 'Deterministic explanation'}
                        </span>
                      </div>
                    )}
                  </div>
                ))}
                {loading && (
                  <div className="explain-msg assistant flex items-center gap-2" role="status">
                    <Spinner />
                    <span>Generating explanation…</span>
                  </div>
                )}
              </div>
            )}

            {rateLimited && errorMsg ? (
              <div className="alert alert-counterexample" style={{ marginTop: 8 }} role="alert">
                <span className="alert-icon" aria-hidden="true">⏱</span>
                <div className="alert-content text-sm">{errorMsg}</div>
              </div>
            ) : errorMsg ? (
              <div className="alert alert-danger" style={{ marginTop: 8 }} role="alert">
                <span className="alert-icon" aria-hidden="true">⛔</span>
                <div className="alert-content text-sm">{errorMsg}</div>
              </div>
            ) : null}

            <div className="explain-input-row">
              <input
                type="text"
                className="input"
                value={input}
                maxLength={1000}
                aria-label="Ask AI to elaborate question"
                placeholder="Ask AI to elaborate on this experiment's stored output…"
                onChange={(e) => setInput(e.target.value)}
                onKeyDown={(e) => e.key === 'Enter' && handleSend()}
              />
              <button type="button" className="btn btn-primary" onClick={handleSend} disabled={loading}>
                {loading ? 'Sending…' : 'Ask'}
              </button>
            </div>
          </div>
        )}
      </div>
    </section>
  );
}
