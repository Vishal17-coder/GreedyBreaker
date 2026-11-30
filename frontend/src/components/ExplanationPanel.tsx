import { useState, useEffect } from 'react';
import { chatApi, experimentsApi, getErrorMessage } from '../api';
import type { ChatMessage, ExplanationResponse, ExperimentStatus } from '../types';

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
  const [messages, setMessages] = useState<BubbleMsg[]>([]);
  const [input, setInput] = useState('');
  const [loading, setLoading] = useState(false);
  const [errorMsg, setErrorMsg] = useState('');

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
      .then((s) => { if (active) setChatEnabled(Boolean(s?.enabled)); })
      .catch(() => { if (active) setChatEnabled(false); });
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

    try {
      const payload: ChatMessage[] = nextMsgs
        .filter((m) => m.role === 'user')
        .map((m) => ({ role: 'user', text: m.text }));
      const res = await chatApi.ask(experimentId, payload);
      setMessages([
        ...nextMsgs,
        { role: 'assistant', text: res.reply, source: res.source, disclaimer: res.disclaimer },
      ]);
    } catch (e) {
      setErrorMsg(getErrorMessage(e));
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
          <p className="text-secondary text-sm">Loading stored forensic explanation…</p>
        ) : detError ? (
          <div className="alert alert-danger" role="alert">
            <div className="alert-content text-sm">{detError}</div>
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
          <div style={{ marginTop: 'var(--space-5)', paddingTop: 'var(--space-4)', borderTop: '1px solid var(--color-border-subtle)' }}>
            <h3 style={{ fontSize: '15px', marginBottom: 'var(--space-3)' }}>Ask AI to elaborate</h3>
            {messages.length > 0 && (
              <div className="explain-thread">
                {messages.map((m, idx) => (
                  <div key={idx} className={`explain-msg ${m.role}`}>
                    <div>{m.text}</div>
                    {m.role === 'assistant' && (
                      <div className="text-xs text-secondary" style={{ marginTop: 4 }}>
                        {m.source === 'LLM' ? 'AI-generated explanation, not a proof' : 'Deterministic explanation'}
                      </div>
                    )}
                  </div>
                ))}
                {loading && <div className="explain-msg assistant">Generating explanation…</div>}
              </div>
            )}
            {errorMsg && (
              <div className="alert alert-danger" style={{ marginTop: 8 }} role="alert">
                <div className="alert-content text-sm">{errorMsg}</div>
              </div>
            )}
            <div className="explain-input-row">
              <input
                type="text"
                className="input"
                value={input}
                maxLength={1000}
                placeholder="Ask AI to elaborate on this experiment's stored output…"
                onChange={(e) => setInput(e.target.value)}
                onKeyDown={(e) => e.key === 'Enter' && handleSend()}
              />
              <button type="button" className="btn btn-primary" onClick={handleSend} disabled={loading}>
                Ask
              </button>
            </div>
          </div>
        )}
      </div>
    </section>
  );
}
