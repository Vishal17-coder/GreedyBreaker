import { useState, useRef, useEffect } from 'react';
import { chatApi } from '../api';

type Msg = { role: 'user' | 'assistant'; text: string };

export default function ChatWidget({ context }: { context?: string }) {
  const [enabled, setEnabled] = useState(false);
  const [open, setOpen] = useState(false);
  const [messages, setMessages] = useState<Msg[]>([
    { role: 'assistant', text: 'Hi! Ask me how to run an experiment, what a result means, or how to fix an error.' },
  ]);
  const [input, setInput] = useState('');
  const [loading, setLoading] = useState(false);
  const endRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    let active = true;
    chatApi.getStatus()
      .then((s) => { if (active) setEnabled(Boolean(s?.enabled)); })
      .catch(() => { if (active) setEnabled(false); });
    return () => { active = false; };
  }, []);

  useEffect(() => { endRef.current?.scrollIntoView({ behavior: 'smooth' }); }, [messages, open]);

  if (!enabled) return null;

  async function send() {
    const text = input.trim();
    if (!text || loading) return;
    const next: Msg[] = [...messages, { role: 'user', text }];
    setMessages(next);
    setInput('');
    setLoading(true);
    try {
      const res = await fetch('/api/v1/chat', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ messages: next.slice(1), context }), // skip the greeting
      });
      if (!res.ok) {
        let msg = 'Something went wrong. Please try again.';
        try { const err = await res.json(); if (err.message) msg = err.message; } catch { /* ignore */ }
        throw new Error(msg);
      }
      const data = await res.json();
      setMessages([...next, { role: 'assistant', text: data.reply }]);
    } catch (e) {
      setMessages([...next, { role: 'assistant', text: (e as Error).message }]);
    } finally {
      setLoading(false);
    }
  }

  return (
    <>
      <button className="chat-fab" onClick={() => setOpen(!open)} aria-label="Toggle chat">
        {open ? '✕' : '💬'}
      </button>
      {open && (
        <div className="chat-panel">
          <div className="chat-header">Greedy Breaker Assistant</div>
          <div className="chat-body">
            {messages.map((m, i) => (
              <div key={i} className={`chat-msg ${m.role}`}>{m.text}</div>
            ))}
            {loading && <div className="chat-msg assistant">Thinking…</div>}
            <div ref={endRef} />
          </div>
          <div className="chat-input">
            <input
              value={input}
              onChange={(e) => setInput(e.target.value)}
              onKeyDown={(e) => e.key === 'Enter' && send()}
              placeholder="Ask a question…"
            />
            <button onClick={send} disabled={loading}>Send</button>
          </div>
        </div>
      )}
    </>
  );
}