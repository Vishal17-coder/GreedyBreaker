import { useEffect, useState } from 'react';
import type { EngineTraceStep } from '../types';
import { formatValue } from '../utils/format';

interface ReplayPlayerProps {
  steps: EngineTraceStep[];
  divergenceStepIndex?: number;
  criticalGreedyAction?: string;
  optimalAlternativeAction?: string;
  causalConsequence?: string;
  greedyValue?: number | null;
  optimalValue?: number | null;
  absoluteGap?: number | null;
  failurePercent?: number | null;
  greedyItemsSelected?: unknown[];
  oracleItemsSelected?: unknown[];
  greedyDescription?: string;
  oracleDescription?: string;
}

export function ReplayPlayer({
  steps,
  divergenceStepIndex,
  criticalGreedyAction,
  optimalAlternativeAction,
  causalConsequence,
  greedyValue,
  optimalValue,
  absoluteGap,
  failurePercent,
  greedyItemsSelected,
  oracleItemsSelected,
  greedyDescription,
  oracleDescription,
}: ReplayPlayerProps) {
  const [currentStep, setCurrentStep] = useState(0);
  const [playing, setPlaying] = useState(false);

  useEffect(() => {
    if (!playing || steps.length <= 1) return;
    const timer = window.setInterval(() => {
      setCurrentStep(prev => {
        if (prev >= steps.length - 1) {
          setPlaying(false);
          return prev;
        }
        return prev + 1;
      });
    }, 1100);
    return () => window.clearInterval(timer);
  }, [playing, steps.length]);

  if (!steps || steps.length === 0) {
    return null;
  }

  const clamped = Math.min(currentStep, steps.length - 1);
  const step = steps[clamped];
  const isAtDivergence = divergenceStepIndex !== undefined && step.step_index === divergenceStepIndex;

  const gVal = greedyValue ?? 0;
  const oVal = optimalValue ?? 0;
  const maxVal = Math.max(1, Math.abs(gVal), Math.abs(oVal));
  const greedyBarW = Math.round((Math.abs(gVal) / maxVal) * 210);
  const optimalBarW = Math.round((Math.abs(oVal) / maxVal) * 210);

  return (
    <section className="card replay-card" aria-label="Forensic execution replay player">
      <div className="card-header">
        <div>
          <h2 style={{ marginBottom: 2 }}>Step-by-Step Replay Player</h2>
          <p className="text-secondary text-sm">
            Scrub through recorded greedy decisions and inspect the exact divergence against the oracle.
          </p>
        </div>
        <span className="badge badge-primary mono">
          Step {clamped + 1} / {steps.length}
        </span>
      </div>

      <div className="card-body">
        {/* Controls & Scrubber */}
        <div className="replay-controls">
          <div className="flex gap-2 flex-wrap">
            <button
              type="button"
              className="btn btn-primary btn-sm"
              onClick={() => {
                if (!playing && clamped >= steps.length - 1) setCurrentStep(0);
                setPlaying(p => !p);
              }}
              aria-pressed={playing}
              aria-label={playing ? 'Pause replay' : 'Play replay'}
            >
              {playing ? '⏸ Pause' : '▶ Play'}
            </button>
            <button
              type="button"
              className="btn btn-secondary btn-sm"
              disabled={clamped <= 0}
              onClick={() => { setPlaying(false); setCurrentStep(c => Math.max(0, c - 1)); }}
              aria-label="Previous step"
            >
              ← Prev
            </button>
            <button
              type="button"
              className="btn btn-secondary btn-sm"
              disabled={clamped >= steps.length - 1}
              onClick={() => { setPlaying(false); setCurrentStep(c => Math.min(steps.length - 1, c + 1)); }}
              aria-label="Next step"
            >
              Next →
            </button>
            {divergenceStepIndex !== undefined && divergenceStepIndex >= 0 && divergenceStepIndex < steps.length && (
              <button
                type="button"
                className="btn btn-secondary btn-sm"
                onClick={() => { setPlaying(false); setCurrentStep(divergenceStepIndex); }}
              >
                ⚠ Jump to Divergence (Step {divergenceStepIndex + 1})
              </button>
            )}
            <button
              type="button"
              className="btn btn-ghost btn-sm"
              onClick={() => { setPlaying(false); setCurrentStep(0); }}
              aria-label="Reset replay"
            >
              ↺ Reset
            </button>
          </div>

          <div className="replay-scrubber-row">
            <label htmlFor="replay-scrubber" className="text-xs text-secondary font-semibold">
              Timeline
            </label>
            <input
              id="replay-scrubber"
              type="range"
              min={0}
              max={steps.length - 1}
              value={clamped}
              onChange={e => {
                setPlaying(false);
                setCurrentStep(Number(e.target.value));
              }}
              aria-label="Replay step scrubber"
              className="replay-range"
            />
          </div>

          {/* Step track */}
          <div className="replay-track" role="list" aria-label="Execution step track">
            {steps.map((s, idx) => {
              const divPt = divergenceStepIndex === s.step_index;
              const visited = idx <= clamped;
              const active = idx === clamped;
              return (
                <button
                  key={s.step_index}
                  type="button"
                  role="listitem"
                  onClick={() => { setPlaying(false); setCurrentStep(idx); }}
                  className={`replay-dot${visited ? ' visited' : ''}${active ? ' active' : ''}${divPt ? ' divergence' : ''}`}
                  aria-label={`Jump to step ${idx + 1}${divPt ? ' (divergence)' : ''}`}
                  aria-current={active ? 'step' : undefined}
                  title={s.action_description}
                >
                  {idx + 1}
                </button>
              );
            })}
          </div>
        </div>

        {/* Active Step Comparison */}
        <div className={`replay-stage${isAtDivergence ? ' divergence' : ''}`}>
          <div className="replay-pane">
            <div className="replay-pane-header">
              <span className="badge badge-warn">Greedy Heuristic Step {step.step_index + 1}</span>
              {isAtDivergence && <span className="badge badge-danger">Critical Divergence</span>}
            </div>
            <div className="replay-action">{step.action_description}</div>
            <div className="text-sm text-secondary" style={{ marginTop: 6 }}>
              Rule: <em>{step.heuristic_rule}</em>
            </div>
            <div className="replay-state-box mono">
              <span>Before: {step.state_before}</span>
              <span>→</span>
              <span>After: {step.state_after}</span>
            </div>
            <div className="text-xs text-secondary" style={{ marginTop: 8 }}>
              Cumulative greedy objective: <strong className="mono">{formatValue(step.cumulative_objective)}</strong>
            </div>
          </div>

          <div className="replay-pane">
            <div className="replay-pane-header">
              <span className="badge badge-success">Exact Oracle Reference</span>
            </div>
            {isAtDivergence ? (
              <>
                <div className="replay-action">
                  {optimalAlternativeAction || 'Oracle takes an alternative global optimum path'}
                </div>
                {criticalGreedyAction && (
                  <div className="text-xs text-secondary" style={{ marginTop: 6 }}>
                    Greedy chose: <span className="mono">{criticalGreedyAction}</span>
                  </div>
                )}
                {causalConsequence && (
                  <div className="replay-consequence text-sm">
                    {causalConsequence}
                  </div>
                )}
              </>
            ) : (
              <p className="text-sm text-secondary" style={{ marginTop: 4 }}>
                {divergenceStepIndex !== undefined && clamped > divergenceStepIndex
                  ? `Greedy diverged earlier at Step ${divergenceStepIndex + 1}; remaining choices cannot recover optimal value ${formatValue(optimalValue)}.`
                  : divergenceStepIndex !== undefined
                    ? `No divergence detected yet at Step ${step.step_index + 1}. Advance to Step ${divergenceStepIndex + 1} to inspect the branch point.`
                    : 'Compare the final greedy selection against the exact oracle solution below.'}
              </p>
            )}
          </div>
        </div>

        {/* Side-by-Side Final Solutions & Objective Gap SVG */}
        {greedyValue != null && optimalValue != null && (
          <div className="replay-final">
            <div className="replay-final-header">
              <h3 style={{ margin: 0 }}>Final Solution & Objective Gap</h3>
              {absoluteGap != null && (
                <span className="badge badge-counterexample mono">
                  Gap: {formatValue(absoluteGap)}
                  {failurePercent != null ? ` (${failurePercent.toFixed(1)}%)` : ''}
                </span>
              )}
            </div>

            <div className="replay-final-grid">
              <div className="replay-sol-box greedy">
                <div className="text-xs text-secondary font-semibold uppercase">Greedy Final</div>
                <div className="replay-sol-val mono">{formatValue(greedyValue)}</div>
                {greedyDescription && <div className="text-sm mono">{greedyDescription}</div>}
                {greedyItemsSelected && greedyItemsSelected.length > 0 && (
                  <div className="chip-row" style={{ marginTop: 8 }}>
                    {greedyItemsSelected.map((it, idx) => (
                      <span key={idx} className="chip mono">{typeof it === 'object' ? JSON.stringify(it) : String(it)}</span>
                    ))}
                  </div>
                )}
              </div>

              <div className="replay-sol-box optimal">
                <div className="text-xs text-secondary font-semibold uppercase">Oracle Optimal</div>
                <div className="replay-sol-val mono">{formatValue(optimalValue)}</div>
                {oracleDescription && <div className="text-sm mono">{oracleDescription}</div>}
                {oracleItemsSelected && oracleItemsSelected.length > 0 && (
                  <div className="chip-row" style={{ marginTop: 8 }}>
                    {oracleItemsSelected.map((it, idx) => (
                      <span key={idx} className="chip chip-highlight mono">{typeof it === 'object' ? JSON.stringify(it) : String(it)}</span>
                    ))}
                  </div>
                )}
              </div>

              <div className="replay-chart-box" aria-label="Objective comparison chart">
                <svg viewBox="0 0 280 94" width="100%" height="94" role="img" aria-label={`Greedy ${formatValue(greedyValue)} vs Optimal ${formatValue(optimalValue)}`}>
                  <text x="4" y="24" fill="currentColor" fontSize="11" fontFamily="var(--font-mono)">Greedy</text>
                  <rect x="64" y="12" width={greedyBarW} height="18" rx="4" fill="var(--color-warn)" />
                  <text x={68 + greedyBarW} y="25" fill="currentColor" fontSize="11" fontFamily="var(--font-mono)">{formatValue(greedyValue)}</text>

                  <text x="4" y="64" fill="currentColor" fontSize="11" fontFamily="var(--font-mono)">Oracle</text>
                  <rect x="64" y="52" width={optimalBarW} height="18" rx="4" fill="var(--color-success)" />
                  <text x={68 + optimalBarW} y="65" fill="currentColor" fontSize="11" fontFamily="var(--font-mono)">{formatValue(optimalValue)}</text>
                </svg>
              </div>
            </div>
          </div>
        )}
      </div>
    </section>
  );
}
