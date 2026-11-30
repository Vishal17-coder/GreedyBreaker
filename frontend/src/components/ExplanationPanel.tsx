import { useState, useEffect } from 'react';
import { chatApi, getErrorMessage } from '../api';
import type { ChatMessage } from '../types';

interface BubbleMsg {
  role: 'user' | 'assistant';
  text: string;
  source?: 'LLM' | 'TEMPLATE';
  disclaimer?: string;
}

export function ExplanationPanel({ experimentId }: { experimentId: string }) {
  const [chatEnabled, setChatEnabled] = useState(false);
  const [messages, setMessages] = useState<BubbleMsg[]>([]);
  const [input, setInput] = useState('');
  const [loading, setLoading] = useState(false);
  const [errorMsg, setErrorMsg] = useState('');

  useEffect(() => {
    let active = true;
    chatApi.getStatus()
      .then((s) => { if (active) setChatEnabled(Boolean(s?.enabled)); })
      .catch(() => { if (active) setChatEnabled(false); });
    return () => { active = false; };
  }, []);

  if (!chatEnabled) return null;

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
      </div>
      <div className="card-body">
        <div className="explain-thread">
          {messages.map((m, idx) => (
            <div key={idx} className={`explain-msg ${m.role}`}>
              <div>{m.text}</div>
              {m.disclaimer && <div className="text-xs text-secondary" style={{ marginTop: 4 }}>{m.disclaimer}</div>}
            </div>
          ))}
          {loading && <div className="explain-msg assistant">Generating explanation…</div>}
        </div>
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
    </section>
  );
}
