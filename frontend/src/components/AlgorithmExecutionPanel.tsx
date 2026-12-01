import { useEffect, useState } from 'react';
import type {
  CounterexampleDTO,
  EngineTrace,
  ExecutionResult,
  ForensicReport,
  ProblemMetadata,
  ProblemType,
} from '../types';
import {
  buildElementComparison,
  classifyStepAction,
  type ElementDiffRow,
} from '../utils/visualizerModel';
import { EmptyState, InstanceViewer, StatTile } from './Shared';
import { SyntaxJson } from './SyntaxJson';
import { formatMs, formatNumber, formatValue } from '../utils/format';
import { resolveWitnessPresentation } from '../utils/witnessResolution';

export function AlgorithmExecutionPanel(props: {
  problemType: ProblemType;
  problemMetadata: ProblemMetadata | null;
  executionResult: ExecutionResult | null;
  counterexample: CounterexampleDTO | null;
  forensics: ForensicReport | null;
}) {
  return (
    <AlgorithmExecutionContent
      key={props.executionResult?.experiment_id ?? 'empty'}
      {...props}
    />
  );
}

function AlgorithmExecutionContent({
  problemType,
  problemMetadata,
  executionResult,
  counterexample,
  forensics,
}: {
  problemType: ProblemType;
  problemMetadata: ProblemMetadata | null;
  executionResult: ExecutionResult | null;
  counterexample: CounterexampleDTO | null;
  forensics: ForensicReport | null;
}) {
  const sr = executionResult?.search_result ?? null;
  const minimizedTrace: EngineTrace | null = forensics?.greedy_trace ?? null;
  const initialTrace: EngineTrace | null = sr?.best_greedy?.trace ?? null;

  const hasBothTraces =
    Boolean(minimizedTrace?.steps?.length) &&
    Boolean(initialTrace?.steps?.length) &&
    (counterexample?.reduction_steps ?? 0) > 0;

  const [traceSource, setTraceSource] = useState<'minimized' | 'initial'>('minimized');
  const effectiveSource: 'minimized' | 'initial' =
    (traceSource === 'initial' || !minimizedTrace?.steps?.length) && initialTrace?.steps?.length
      ? 'initial'
      : 'minimized';
  const activeTrace = effectiveSource === 'initial' ? initialTrace : minimizedTrace ?? initialTrace;

  const steps = activeTrace?.steps ?? [];
  const [stepIdx, setStepIdx] = useState(0);
  const [playing, setPlaying] = useState(false);

  useEffect(() => {
    if (!playing || steps.length <= 1) return;
    const timer = window.setInterval(() => {
      setStepIdx(prev => {
        if (prev >= steps.length - 1) {
          setPlaying(false);
          return prev;
        }
        return prev + 1;
      });
    }, 950);
    return () => window.clearInterval(timer);
  }, [playing, steps.length]);

  const status = executionResult?.status;

  if (!sr) {
    return (
      <section className="card mb-6" aria-label="Algorithm execution visualizer">
        <div className="card-header">
          <h2>Algorithm Execution &amp; Decision Comparison</h2>
        </div>
        <div className="card-body">
          <EmptyState
            icon="⚙"
            title={
              status === 'INVALID'
                ? 'Execution Blocked at Validation'
                : status === 'FAILED' || status === 'TIMED_OUT'
                  ? `Engine Stopped (${status})`
                  : 'Run an Experiment to Inspect Execution'
            }
            message={
              status
                ? 'No algorithm execution trace is available because the run did not complete with an engine search result.'
                : 'Submit or step through an experiment above to populate greedy intermediate steps, oracle optimality, and gap metrics.'
            }
          />
        </div>
      </section>
    );
  }

  if (!sr.has_counterexample) {
    return (
      <section className="card mb-6" aria-label="Algorithm execution visualizer">
        <div className="card-header">
          <div>
            <h2>Algorithm Execution &amp; Decision Comparison</h2>
            <p className="text-secondary text-sm">
              Strategy <code className="inline-token">{sr.strategy_id}</code> vs Oracle{' '}
              <code className="inline-token">{sr.oracle_id}</code>
            </p>
          </div>
          <span className="badge badge-success">ZERO COUNTEREXAMPLES FOUND</span>
        </div>
        <div className="card-body">
          <div className="metric-grid mb-4">
            <StatTile label="Candidates Evaluated" value={formatNumber(sr.instances_evaluated)} tone="success" />
            <StatTile label="Worst Gap Observed" value="0" tone="success" />
            <StatTile label="Search Time" value={formatMs(sr.elapsed_time_ms)} tone="primary" />
            <StatTile label="Coverage" value={sr.coverage === 'RANDOMIZED_SAMPLE' ? 'SAMPLED' : sr.coverage} />
          </div>
          <div className="viz-explanation-box">
            <strong>Backend Behavior Note:</strong> All {formatNumber(sr.instances_evaluated)} evaluated candidates matched
            the exact oracle within configured bounds. The C++ <code className="inline-token">SearchEngine::run</code>{' '}
            retains per-step traces only when a failing witness (<code className="inline-token">best_instance</code>) is discovered;
            so no synthetic step-by-step trace is fabricated here.
          </div>
        </div>
      </section>
    );
  }

  const resolved = resolveWitnessPresentation(executionResult, counterexample, forensics, effectiveSource);
  const witnessInstance = resolved.instance;
  const greedy = resolved.greedy;
  const oracle = resolved.oracle;
  const verification = resolved.verification;

  const clampedStep = Math.min(stepIdx, Math.max(0, steps.length - 1));
  const currentStep = steps[clampedStep];
  const divIdx = effectiveSource === 'minimized' ? forensics?.divergence_step_index : undefined;
  const isAtDiv = currentStep && divIdx !== undefined && divIdx >= 0 && currentStep.step_index === divIdx;

  const gVal = resolved.greedyValue ?? 0;
  const oVal = resolved.optimalValue ?? 0;
  const maxBar = Math.max(1, Math.abs(gVal), Math.abs(oVal));
  const greedyPct = Math.min(100, Math.round((Math.abs(gVal) / maxBar) * 100));
  const optimalPct = Math.min(100, Math.round((Math.abs(oVal) / maxBar) * 100));

  const elementRows: ElementDiffRow[] = buildElementComparison(
    problemType,
    witnessInstance,
    greedy,
    oracle
  );

  const selectedCount = steps.filter(s => classifyStepAction(s) === 'selected').length;
  const rejectedCount = steps.filter(s => classifyStepAction(s) === 'rejected').length;

  return (
    <section className="card mb-6" aria-label="Algorithm execution and comparison">
      <div className="card-header">
        <div>
          <h2 style={{ marginBottom: 2 }}>Algorithm Execution &amp; Optimal Comparison</h2>
          <p className="text-secondary text-sm">
            Real C++ solver trace ({problemMetadata?.objective ?? 'OBJECTIVE'}) comparing{' '}
            <code className="inline-token">{sr.strategy_id}</code> against{' '}
            <code className="inline-token">{sr.oracle_id}</code>.
          </p>
        </div>
        {hasBothTraces && (
          <div className="flex gap-2" role="group" aria-label="Select witness trace">
            <button
              type="button"
              className={`btn btn-sm ${traceSource === 'minimized' ? 'btn-primary' : 'btn-secondary'}`}
              onClick={() => {
                setPlaying(false);
                setStepIdx(0);
                setTraceSource('minimized');
              }}
            >
              Minimized Witness Trace
            </button>
            <button
              type="button"
              className={`btn btn-sm ${traceSource === 'initial' ? 'btn-primary' : 'btn-secondary'}`}
              onClick={() => {
                setPlaying(false);
                setStepIdx(0);
                setTraceSource('initial');
              }}
            >
              Initial Witness Trace
            </button>
          </div>
        )}
      </div>

      <div className="card-body">
        {/* Witness Input */}
        <div className="mb-6">
          <h3 className="mb-2">
            Witness Input ({traceSource === 'initial' ? 'Initial Counterexample' : 'Minimal Counterexample'})
          </h3>
          <div className="viz-io-grid">
            <div>
              <InstanceViewer instance={witnessInstance} ariaLabel="Witness problem input" />
            </div>
            <SyntaxJson label="Witness JSON Input" data={witnessInstance} maxHeight={200} />
          </div>
        </div>

        {/* Step-by-step Decision Trace */}
        {steps.length > 0 && currentStep && (
          <div className="viz-trace-panel mb-6">
            <div className="flex items-center justify-between gap-3 flex-wrap mb-3">
              <div>
                <h3 style={{ margin: 0 }}>Greedy Intermediate Decisions ({steps.length} recorded steps)</h3>
                <p className="text-xs text-secondary" style={{ marginTop: 2 }}>
                  Accepted steps: <strong>{selectedCount}</strong> · Rejected / feasibility failures:{' '}
                  <strong>{rejectedCount}</strong>
                </p>
              </div>
              <span className="badge badge-primary mono">
                Step {clampedStep + 1} / {steps.length}
              </span>
            </div>

            {/* Interactive Controls */}
            <div className="flex gap-2 flex-wrap mb-3">
              <button
                type="button"
                className="btn btn-primary btn-sm"
                onClick={() => {
                  if (!playing && clampedStep >= steps.length - 1) setStepIdx(0);
                  setPlaying(p => !p);
                }}
              >
                {playing ? '⏸ Pause Trace' : '▶ Play Trace'}
              </button>
              <button
                type="button"
                className="btn btn-secondary btn-sm"
                disabled={clampedStep <= 0}
                onClick={() => { setPlaying(false); setStepIdx(c => Math.max(0, c - 1)); }}
                aria-label="Previous decision step"
              >
                ← Prev Decision
              </button>
              <button
                type="button"
                className="btn btn-secondary btn-sm"
                disabled={clampedStep >= steps.length - 1}
                onClick={() => { setPlaying(false); setStepIdx(c => Math.min(steps.length - 1, c + 1)); }}
                aria-label="Next decision step"
              >
                Next Decision →
              </button>
              {divIdx !== undefined && divIdx >= 0 && divIdx < steps.length && (
                <button
                  type="button"
                  className="btn btn-secondary btn-sm"
                  onClick={() => { setPlaying(false); setStepIdx(divIdx); }}
                >
                  ⚠ Jump to Divergence (Step {divIdx + 1})
                </button>
              )}
              <button
                type="button"
                className="btn btn-ghost btn-sm"
                onClick={() => { setPlaying(false); setStepIdx(0); }}
              >
                ↺ Reset Trace
              </button>
            </div>

            {/* Clickable timeline */}
            <div className="viz-trace-pills" role="list" aria-label="Decision steps">
              {steps.map((s, idx) => {
                const kind = classifyStepAction(s);
                const divPt = divIdx !== undefined && s.step_index === divIdx;
                return (
                  <button
                    key={s.step_index}
                    type="button"
                    role="listitem"
                    onClick={() => { setPlaying(false); setStepIdx(idx); }}
                    className={`viz-decision-pill kind-${kind}${idx === clampedStep ? ' active' : ''}${divPt ? ' divergence' : ''}`}
                    title={s.action_description}
                    aria-current={idx === clampedStep ? 'step' : undefined}
                  >
                    #{idx + 1} {kind === 'rejected' ? '✕' : kind === 'override' ? '★' : '✓'}
                  </button>
                );
              })}
            </div>

            {/* Active step card + side-by-side step list */}
            <div className={`viz-step-spotlight kind-${classifyStepAction(currentStep)}${isAtDiv ? ' divergence' : ''}`}>
              <div className="flex items-center justify-between gap-2 flex-wrap mb-2">
                <div className="flex items-center gap-2 flex-wrap">
                  <span className="badge badge-neutral mono">Step {currentStep.step_index + 1}</span>
                  <span
                    className={`badge ${
                      classifyStepAction(currentStep) === 'rejected'
                        ? 'badge-danger'
                        : classifyStepAction(currentStep) === 'override'
                          ? 'badge-primary'
                          : 'badge-success'
                    }`}
                  >
                    {classifyStepAction(currentStep).toUpperCase()}
                  </span>
                  {isAtDiv && <span className="badge badge-danger">CRITICAL DIVERGENCE</span>}
                </div>
                <span className="text-xs text-secondary mono">
                  Cumulative Objective: <strong>{formatValue(currentStep.cumulative_objective)}</strong>
                </span>
              </div>
              <div className="replay-action">{currentStep.action_description}</div>
              <div className="text-sm text-secondary" style={{ marginTop: 4 }}>
                Rule: <em>{currentStep.heuristic_rule}</em>
              </div>
              <div className="replay-state-box mono">
                <span>Before: {currentStep.state_before || '—'}</span>
                <span>→</span>
                <span>After: {currentStep.state_after || '—'}</span>
              </div>
              {isAtDiv && forensics?.optimal_alternative_action && (
                <div className="viz-div-note text-sm">
                  <strong>Optimal Alternative:</strong> {forensics.optimal_alternative_action}
                  {forensics.causal_consequence ? ` — ${forensics.causal_consequence}` : ''}
                </div>
              )}
            </div>
          </div>
        )}

        {/* Final Solution Comparison */}
        <div className="solution-grid mb-6">
          <div className="solution-col greedy">
            <div className="solution-col-header">
              <span>Greedy Solution</span>
              <span className="badge badge-danger mono" style={{ marginLeft: 'auto' }}>
                {greedy?.feasible === false ? 'INFEASIBLE' : 'SUBOPTIMAL'}
              </span>
            </div>
            <div className="card-body">
              <div className="viz-sol-num mono" style={{ color: 'var(--color-danger)' }}>
                {formatValue(gVal)}
              </div>
              <div className="text-sm text-secondary mb-2">
                {greedy?.solution_description ?? 'Computed against initial witness instance'}
              </div>
              {greedy?.metrics && (
                <div className="text-xs text-tertiary mono mb-2">
                  Time: {formatMs(greedy.metrics.execution_time_ms)} ({greedy.metrics.execution_time_ns} ns) · States:{' '}
                  {greedy.metrics.states_evaluated}
                </div>
              )}
              {greedy?.items_selected && greedy.items_selected.length > 0 && (
                <div className="chip-row">
                  {greedy.items_selected.map((it, idx) => (
                    <span key={idx} className="chip mono">{String(it)}</span>
                  ))}
                </div>
              )}
            </div>
          </div>

          <div className="solution-col optimal">
            <div className="solution-col-header">
              <span>Exact Optimal Solution</span>
              <span className="badge badge-success mono" style={{ marginLeft: 'auto' }}>
                {oracle?.confidence ?? 'EXACT'}
              </span>
            </div>
            <div className="card-body">
              <div className="viz-sol-num mono" style={{ color: 'var(--color-success)' }}>
                {formatValue(oVal)}
              </div>
              <div className="text-sm text-secondary mb-2">
                {oracle?.solution_description ?? oracle?.oracle_method ?? 'Exact oracle result'}
              </div>
              {oracle?.metrics && (
                <div className="text-xs text-tertiary mono mb-2">
                  Time: {formatMs(oracle.metrics.execution_time_ms)} ({oracle.metrics.execution_time_ns} ns) · States:{' '}
                  {oracle.metrics.states_evaluated}
                </div>
              )}
              {oracle?.items_selected && oracle.items_selected.length > 0 && (
                <div className="chip-row">
                  {oracle.items_selected.map((it, idx) => (
                    <span key={idx} className="chip chip-highlight mono">{String(it)}</span>
                  ))}
                </div>
              )}
            </div>
          </div>
        </div>

        {/* Visual Gap Bars */}
        {verification && (
          <div className="viz-gap-box mb-6">
            <div className="flex items-center justify-between gap-3 flex-wrap mb-3">
              <strong>Objective Difference ({verification.status})</strong>
              <div className="flex gap-2 flex-wrap">
                <span className="badge badge-danger mono">Abs Gap: {formatValue(verification.absolute_gap)}</span>
                <span className="badge badge-warn mono">Rel Gap: {formatValue(verification.relative_gap)}</span>
                <span className="badge badge-neutral mono">Suboptimality: {verification.failure_percent.toFixed(1)}%</span>
              </div>
            </div>
            <div className="viz-bar-row">
              <span className="viz-bar-label text-xs mono">Greedy ({formatValue(gVal)})</span>
              <div className="viz-bar-track">
                <div className="viz-bar-fill greedy" style={{ width: `${greedyPct}%` }} />
              </div>
            </div>
            <div className="viz-bar-row">
              <span className="viz-bar-label text-xs mono">Optimal ({formatValue(oVal)})</span>
              <div className="viz-bar-track">
                <div className="viz-bar-fill optimal" style={{ width: `${optimalPct}%` }} />
              </div>
            </div>
          </div>
        )}

        {/* Selected vs Rejected Input Elements Diff */}
        {elementRows.length > 0 && (
          <div>
            <h3 className="mb-2">
              Input Element Selection Comparison
              {(counterexample?.reduction_steps ?? 0) > 0 && (
                <span className="text-xs text-secondary" style={{ marginLeft: 8, fontWeight: 400 }}>
                  (evaluated against initial retained witness)
                </span>
              )}
            </h3>
            <div className="table-scroll">
              <table className="data-table" aria-label="Selected and rejected element comparison">
                <thead>
                  <tr>
                    <th>Element</th>
                    <th>Parameters</th>
                    <th>Greedy Count / Pick</th>
                    <th>Oracle Count / Pick</th>
                    <th>Classification</th>
                  </tr>
                </thead>
                <tbody>
                  {elementRows.map((row, idx) => (
                    <tr key={idx}>
                      <td className="mono font-semibold">{row.label}</td>
                      <td className="mono text-xs text-secondary">{row.detail}</td>
                      <td className="mono">{row.greedyCount > 0 ? row.greedyCount : '0 (Skipped)'}</td>
                      <td className="mono">
                        {row.optimalCount === null ? 'Scalar only (not enumerated)' : row.optimalCount > 0 ? row.optimalCount : '0 (Excluded)'}
                      </td>
                      <td>
                        <span
                          className={`badge ${
                            row.status === 'both'
                              ? 'badge-success'
                              : row.status === 'greedy_only'
                                ? 'badge-danger'
                                : row.status === 'optimal_only'
                                  ? 'badge-primary'
                                  : 'badge-neutral'
                          }`}
                        >
                          {row.status === 'both'
                            ? 'MATCHED'
                            : row.status === 'greedy_only'
                              ? 'GREEDY MISTAKE'
                              : row.status === 'optimal_only'
                                ? 'MISSED BY GREEDY'
                                : row.status === 'neither'
                                  ? 'BOTH EXCLUDED'
                                  : 'ORACLE SCALAR'}
                        </span>
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </div>
        )}
      </div>
    </section>
  );
}
