import { useState, type ReactNode } from 'react';
import { useToast } from '../contexts/ToastContext';

type JsonToken = {
  kind: 'key' | 'str' | 'num' | 'bool' | 'null' | 'punct' | 'ws';
  text: string;
};

const TOKEN_PATTERN =
  /("(?:\\u[0-9a-fA-F]{4}|\\[^u]|[^\\"])*"(?:\s*:)?|\b(?:true|false)\b|\bnull\b|-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?|[{}[\],:]|\s+)/g;

function tokenizeJson(formatted: string): JsonToken[] {
  const tokens: JsonToken[] = [];
  let lastIndex = 0;

  for (const match of formatted.matchAll(TOKEN_PATTERN)) {
    const idx = match.index ?? 0;
    if (idx > lastIndex) {
      tokens.push({ kind: 'punct', text: formatted.slice(lastIndex, idx) });
    }
    const raw = match[0];
    lastIndex = idx + raw.length;

    if (/^\s+$/.test(raw)) {
      tokens.push({ kind: 'ws', text: raw });
    } else if (raw.startsWith('"')) {
      if (raw.endsWith(':')) {
        const keyPart = raw.slice(0, -1);
        tokens.push({ kind: 'key', text: keyPart });
        tokens.push({ kind: 'punct', text: ':' });
      } else {
        tokens.push({ kind: 'str', text: raw });
      }
    } else if (raw === 'true' || raw === 'false') {
      tokens.push({ kind: 'bool', text: raw });
    } else if (raw === 'null') {
      tokens.push({ kind: 'null', text: raw });
    } else if (/^[{}[\],:]$/.test(raw)) {
      tokens.push({ kind: 'punct', text: raw });
    } else {
      tokens.push({ kind: 'num', text: raw });
    }
  }

  if (lastIndex < formatted.length) {
    tokens.push({ kind: 'punct', text: formatted.slice(lastIndex) });
  }
  return tokens;
}

function formatSyntaxPayload(data: unknown): string {
  if (typeof data === 'string') {
    try {
      return JSON.stringify(JSON.parse(data), null, 2);
    } catch {
      return data;
    }
  }
  try {
    return JSON.stringify(data ?? null, null, 2);
  } catch {
    return String(data);
  }
}

export function SyntaxJson({
  data,
  label = 'JSON payload',
  maxHeight = 280,
}: {
  data: unknown;
  label?: string;
  maxHeight?: number;
}) {
  const [copied, setCopied] = useState(false);
  const { pushToast } = useToast();
  const formatted = formatSyntaxPayload(data);
  const tokens = tokenizeJson(formatted);

  const handleCopy = async () => {
    try {
      if (navigator.clipboard?.writeText) {
        await navigator.clipboard.writeText(formatted);
      }
      setCopied(true);
      pushToast({ title: 'Copied JSON', description: label, tone: 'success' });
      window.setTimeout(() => setCopied(false), 1600);
    } catch {
      pushToast({ title: 'Copy unavailable', description: 'Select text manually to copy.', tone: 'warn' });
    }
  };

  const rendered: ReactNode[] = tokens.map((tok, i) => {
    if (tok.kind === 'ws') return tok.text;
    return (
      <span key={i} className={`syn-${tok.kind}`}>
        {tok.text}
      </span>
    );
  });

  return (
    <div className="syn-block-wrap">
      <div className="syn-block-toolbar">
        <span className="syn-block-label">{label}</span>
        <button
          type="button"
          className="btn btn-ghost btn-sm"
          onClick={handleCopy}
          aria-label={`Copy ${label}`}
        >
          {copied ? '✓ Copied' : 'Copy'}
        </button>
      </div>
      <pre
        className="syn-block mono"
        style={{ maxHeight }}
        aria-label={label}
      >
        <code>{rendered}</code>
      </pre>
    </div>
  );
}
