import { useState } from 'react';
import { Link } from 'react-router-dom';
import type { ReactNode } from 'react';
import { useToast } from '../contexts/ToastContext';

// --- Breadcrumb -----------------------------------------------------------
export interface BreadcrumbItem {
  label: string;
  to?: string;
}

export function Breadcrumb({ items }: { items: BreadcrumbItem[] }) {
  return (
    <nav className="breadcrumb" aria-label="Breadcrumb">
      {items.map((item, i) => (
        <span key={i} className="flex items-center gap-2">
          {i > 0 && <span className="breadcrumb-sep" aria-hidden="true">/</span>}
          {item.to ? (
            <Link to={item.to}>{item.label}</Link>
          ) : (
            <span aria-current="page">{item.label}</span>
          )}
        </span>
      ))}
    </nav>
  );
}

// --- Loading & Skeletons --------------------------------------------------
export function Spinner({ size = 'default' }: { size?: 'default' | 'large' }) {
  return (
    <span
      className={`spinner${size === 'large' ? ' spinner-lg' : ''}`}
      role="status"
      aria-label="Loading"
    />
  );
}

export function SkeletonBlock({
  height = 18,
  width = '100%',
  className = '',
}: {
  height?: number | string;
  width?: number | string;
  className?: string;
}) {
  return (
    <div
      className={`skeleton ${className}`}
      style={{ height, width }}
      aria-hidden="true"
    />
  );
}

export function SkeletonCardList({ count = 3 }: { count?: number }) {
  return (
    <div className="skeleton-stack" role="status" aria-label="Loading content">
      {Array.from({ length: count }).map((_, i) => (
        <div key={i} className="card">
          <div className="card-body">
            <SkeletonBlock height={20} width="38%" />
            <div style={{ height: 10 }} />
            <SkeletonBlock height={14} width="76%" />
            <div style={{ height: 8 }} />
            <SkeletonBlock height={14} width="54%" />
          </div>
        </div>
      ))}
    </div>
  );
}

export function LoadingPage({ message = 'Loading…' }: { message?: string }) {
  return (
    <div className="loading-page" role="status" aria-label={message}>
      <div className="container">
        <div className="flex items-center gap-3 mb-4">
          <Spinner size="large" />
          <span className="text-secondary text-sm">{message}</span>
        </div>
        <SkeletonCardList count={2} />
      </div>
    </div>
  );
}

// --- Error & Empty States -------------------------------------------------
export function ErrorState({
  title = 'Something went wrong',
  message,
  onRetry,
}: {
  title?: string;
  message: string;
  onRetry?: () => void;
}) {
  return (
    <div className="empty-state" role="alert">
      <div className="empty-state-icon" aria-hidden="true">⛔</div>
      <h2>{title}</h2>
      <p>{message}</p>
      {onRetry && (
        <div className="empty-state-actions">
          <button type="button" className="btn btn-secondary" onClick={onRetry}>
            Try Again
          </button>
        </div>
      )}
    </div>
  );
}

export function EmptyState({
  icon,
  title,
  message,
  actions,
}: {
  icon?: string;
  title: string;
  message: string;
  actions?: ReactNode;
}) {
  return (
    <div className="empty-state">
      {icon && <div className="empty-state-icon" aria-hidden="true">{icon}</div>}
      <h2>{title}</h2>
      <p>{message}</p>
      {actions && <div className="empty-state-actions">{actions}</div>}
    </div>
  );
}

// --- Card Primitives ------------------------------------------------------
export function Card({
  children,
  className = '',
}: {
  children: ReactNode;
  className?: string;
}) {
  return <div className={`card ${className}`}>{children}</div>;
}

export function CardHeader({ children, className = '' }: { children: ReactNode; className?: string }) {
  return <div className={`card-header ${className}`}>{children}</div>;
}

export function CardBody({ children, className = '' }: { children: ReactNode; className?: string }) {
  return <div className={`card-body ${className}`}>{children}</div>;
}

export function CardFooter({ children, className = '' }: { children: ReactNode; className?: string }) {
  return <div className={`card-footer ${className}`}>{children}</div>;
}

// --- StatTile / MetricCard ------------------------------------------------
export function StatTile({
  label,
  value,
  note,
  tone = 'default',
  valueStyle,
}: {
  label: string;
  value: string | number;
  note?: string;
  tone?: 'default' | 'primary' | 'warn' | 'success' | 'danger';
  valueStyle?: React.CSSProperties;
}) {
  return (
    <div className={`metric-card metric-tone-${tone}`}>
      <div className="metric-label">{label}</div>
      <div className="metric-value" style={valueStyle}>
        {value}
      </div>
      {note && <div className="metric-note">{note}</div>}
    </div>
  );
}

export const MetricCard = StatTile;

// --- Badge ----------------------------------------------------------------
export type BadgeVariant = 'neutral' | 'primary' | 'success' | 'warn' | 'danger' | 'counterexample' | 'no-counterexample';

export function Badge({
  variant = 'neutral',
  children,
  className = '',
}: {
  variant?: BadgeVariant;
  children: ReactNode;
  className?: string;
}) {
  return <span className={`badge badge-${variant} ${className}`}>{children}</span>;
}

export function ObjectiveBadge({ objective }: { objective: 'MINIMIZE' | 'MAXIMIZE' }) {
  return (
    <Badge variant={objective === 'MINIMIZE' ? 'primary' : 'success'}>
      {objective}
    </Badge>
  );
}

// --- Tabs -----------------------------------------------------------------
export interface TabItem<T extends string> {
  id: T;
  label: string;
}

export function Tabs<T extends string>({
  tabs,
  activeTab,
  onChange,
  ariaLabel = 'Section tabs',
}: {
  tabs: TabItem<T>[];
  activeTab: T;
  onChange: (id: T) => void;
  ariaLabel?: string;
}) {
  return (
    <div role="tablist" aria-label={ariaLabel} className="tab-list">
      {tabs.map(t => (
        <button
          key={t.id}
          type="button"
          id={`tab-${t.id}`}
          role="tab"
          aria-selected={activeTab === t.id}
          aria-controls={`tabpanel-${t.id}`}
          className={`tab-trigger${activeTab === t.id ? ' active' : ''}`}
          onClick={() => onChange(t.id)}
        >
          {t.label}
        </button>
      ))}
    </div>
  );
}

// --- Table ----------------------------------------------------------------
export function DataTable({
  ariaLabel,
  children,
  className = '',
}: {
  ariaLabel: string;
  children: ReactNode;
  className?: string;
}) {
  return (
    <div className="table-scroll">
      <table className={`data-table ${className}`} aria-label={ariaLabel}>
        {children}
      </table>
    </div>
  );
}

// --- CodeBlock with Copy Button -------------------------------------------
export function CodeBlock({
  code,
  label = 'Code snippet',
}: {
  code: string;
  label?: string;
}) {
  const [copied, setCopied] = useState(false);
  const { pushToast } = useToast();

  const handleCopy = async () => {
    try {
      if (navigator.clipboard?.writeText) {
        await navigator.clipboard.writeText(code);
      }
      setCopied(true);
      pushToast({ title: 'Copied to clipboard', description: label, tone: 'success' });
      window.setTimeout(() => setCopied(false), 1800);
    } catch {
      pushToast({ title: 'Copy unavailable', description: 'Select text manually to copy.', tone: 'warn' });
    }
  };

  return (
    <div className="code-block-wrap">
      <div className="code-block-toolbar">
        <span className="code-block-label">{label}</span>
        <button
          type="button"
          className="btn btn-ghost btn-sm"
          onClick={handleCopy}
          aria-label={`Copy ${label}`}
        >
          {copied ? '✓ Copied' : 'Copy'}
        </button>
      </div>
      <pre className="code-block">{code}</pre>
    </div>
  );
}

// --- InstanceViewer -------------------------------------------------------
export function InstanceViewer({
  instance,
  ariaLabel = 'Problem instance parameters',
}: {
  instance: unknown;
  ariaLabel?: string;
}) {
  if (instance === null || instance === undefined) return null;
  if (typeof instance !== 'object') {
    return <span className="mono">{String(instance)}</span>;
  }

  const entries = Object.entries(instance as Record<string, unknown>);
  return (
    <div className="instance-display" role="region" aria-label={ariaLabel}>
      {entries.map(([key, value]) => (
        <div key={key} className="instance-row">
          <span className="instance-key">{key.replace(/_/g, ' ')}</span>
          <div className="instance-val">
            {Array.isArray(value) ? (
              <div className="chip-row">
                {value.map((v, idx) => (
                  <span key={idx} className="chip mono">
                    {typeof v === 'object' && v !== null ? JSON.stringify(v) : String(v)}
                  </span>
                ))}
              </div>
            ) : (
              <span className="chip chip-highlight mono">{String(value)}</span>
            )}
          </div>
        </div>
      ))}
    </div>
  );
}

// --- Section & Inline Token ----------------------------------------------
export function SectionTitle({
  children,
  subtitle,
}: {
  children: ReactNode;
  subtitle?: string;
}) {
  return (
    <div style={{ marginBottom: 'var(--space-4)' }}>
      <h2>{children}</h2>
      {subtitle && (
        <p className="text-secondary" style={{ marginTop: 'var(--space-1)' }}>
          {subtitle}
        </p>
      )}
    </div>
  );
}

export function Token({ children }: { children: ReactNode }) {
  return <code className="inline-token">{children}</code>;
}
