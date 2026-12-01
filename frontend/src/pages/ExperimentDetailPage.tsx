import { useState, useEffect, useCallback } from 'react';
import { useParams, useSearchParams, Link } from 'react-router-dom';
import { experimentsApi, getErrorMessage } from '../api';
import {
  buildCounterexampleGoogleTestExport,
  buildCounterexampleJsonExport,
  buildCounterexampleLatexExport,
} from '../utils/counterexampleExport';
import { resolveWitnessPresentation } from '../utils/witnessResolution';
import type {
  ExperimentDetail,
  ExperimentStatus,
  ExecutionStatus,
  ExecutionResult,
  CounterexampleDTO,
  ForensicReport,
  ReproductionResult,
} from '../types';
import {
  PROBLEM_LABELS,
  SEARCH_MODE_INFO,
  SEARCH_STRATEGY_INFO,
  isTerminalStatus,
  isRunning,
} from '../types';
import { StatusBadge } from '../components/StatusBadge';
import { ExplanationPanel } from '../components/ExplanationPanel';
import { ReplayPlayer } from '../components/ReplayPlayer';
import {
  Breadcrumb,
  Card,
  CardBody,
  CardHeader,
  CodeBlock,
  DataTable,
  EmptyState,
  ErrorState,
  InstanceViewer,
  LoadingPage,
  Spinner,
  StatTile,
  Tabs,
  Token,
} from '../components/Shared';
import { useToast } from '../contexts/ToastContext';
import { formatDate, formatMs, formatNumber, formatValue } from '../utils/format';

type Tab = 'overview' | 'counterexample' | 'forensics' | 'evidence' | 'reproducibility';

const NON_SUCCESS_TERMINAL_STATUSES: ReadonlySet<string> = new Set([
  'SEARCH_INCOMPLETE',
  'TIMED_OUT',
  'FAILED',
  'INVALID',
  'CANCELLED',
]);

function getTerminalIssueInfo(status: string, executionResult: ExecutionResult | null) {
  const sr = executionResult?.search_result;
  const msg = sr?.status_message;
  const evaluated = sr?.evaluated ?? sr?.instances_evaluated;
  const spaceSize = sr?.space_size ?? sr?.estimated_space_size;
  const progressSuffix =
    evaluated != null && spaceSize != null && spaceSize > 0
      ? ` Evaluated ${formatNumber(evaluated)} of ${formatNumber(spaceSize)} bounded instances (${(sr!.coverage_ratio * 100).toFixed(2)}%).`
      : '';

  switch (status) {
    case 'SEARCH_INCOMPLETE':
      return {
        icon: '⚠',
        title: 'Search Incomplete — Candidate Evaluation Cap Reached',
        message: (msg || 'The exhaustive search reached its candidate limit before finishing the bounded search space.') + progressSuffix,
        canRetry: true,
      };
    case 'TIMED_OUT':
      return {
        icon: '⏱',
        title: 'Execution Timed Out',
        message: (msg || 'The engine exceeded its wall-clock time budget before finishing.') + progressSuffix,
        canRetry: true,
      };
    case 'FAILED':
      return {
        icon: '⛔',
        title: 'Execution Failed',
        message: msg || 'The engine execution terminated unexpectedly or encountered an internal error.',
        canRetry: true,
      };
    case 'INVALID':
      return {
        icon: '⛔',
        title: 'Invalid Experiment Configuration',
        message: msg || 'This configuration failed validation checks and cannot be executed.',
        canRetry: false,
      };
    case 'CANCELLED':
    default:
      return {
        icon: 'ℹ',
        title: 'Experiment Cancelled',
        message: msg || 'Execution was cancelled before completion.',
        canRetry: true,
      };
  }
}

function TerminalIssueEmptyState({
  status,
  executionResult,
  onRetry,
  retrying,
}: {
  status: string;
  executionResult: ExecutionResult | null;
  onRetry?: () => void;
  retrying?: boolean;
}) {
  const info = getTerminalIssueInfo(status, executionResult);
  return (
    <EmptyState
      icon={info.icon}
      title={info.title}
      message={info.message}
      actions={
        <div className="flex gap-3 justify-center flex-wrap">
          {info.canRetry && onRetry && (
            <button type="button" className="btn btn-primary" onClick={onRetry} disabled={retrying}>
              {retrying ? 'Retrying…' : '⟳ Retry Experiment'}
            </button>
          )}
          <Link to="/experiments/new" className="btn btn-secondary">
            Configure New Experiment
          </Link>
        </div>
      }
    />
  );
}

function OverviewTab({
  experiment,
  executionResult,
  counterexample,
  forensics,
  onSelectTab,
  onRetry,
  retrying,
}: {
  experiment: ExperimentDetail;
  executionResult: ExecutionResult | null;
  counterexample: CounterexampleDTO | null;
  forensics: ForensicReport | null;
  onSelectTab: (tab: Tab) => void;
  onRetry: () => void;
  retrying: boolean;
}) {
  const { summary, status } = experiment;
  const sr = executionResult?.search_result;
  const hasCounterexample = status === 'COMPLETED' && (summary?.has_counterexample || sr?.has_counterexample);
  const noCounterexample = status === 'NO_COUNTEREXAMPLE';
  const hasTerminalIssue = NON_SUCCESS_TERMINAL_STATUSES.has(status);
  const issueInfo = hasTerminalIssue ? getTerminalIssueInfo(status, executionResult) : null;
  const witness = resolveWitnessPresentation(executionResult, counterexample, forensics, 'minimized');
  const witnessInstance = witness.instance;
  const traceSteps = forensics?.greedy_trace?.steps ?? [];

  return (
    <div>
      {hasCounterexample && witness.verification && (
        <div className="alert alert-counterexample mb-6" role="status">
          <span className="alert-icon" aria-hidden="true">⚠</span>
          <div className="alert-content">
            <h2 style={{ fontSize: '18px', margin: 0 }}>Counterexample Discovered &amp; Verified</h2>
            <p className="text-sm text-secondary" style={{ marginTop: 6 }}>
              Greedy achieved <strong>{formatValue(witness.verification.greedy_value)}</strong> while exact oracle achieved{' '}
              <strong>{formatValue(witness.verification.optimal_value)}</strong> (suboptimality gap:{' '}
              <strong>{formatValue(witness.verification.absolute_gap)}</strong>).
            </p>
            <div className="flex gap-3 flex-wrap mt-4">
              <button type="button" className="btn btn-primary btn-sm" onClick={() => onSelectTab('counterexample')}>
                Inspect Witness →
              </button>
              <button type="button" className="btn btn-secondary btn-sm" onClick={() => onSelectTab('forensics')}>
                Open Replay &amp; Forensics →
              </button>
            </div>
          </div>
        </div>
      )}

      {noCounterexample && (
        <div className="alert alert-no-counterexample mb-6" role="status">
          <span className="alert-icon" aria-hidden="true">ℹ</span>
          <div className="alert-content">
            <h2 style={{ fontSize: '18px', margin: 0 }}>No Counterexample Discovered Within Configured Bounds</h2>
            <p className="text-sm text-secondary" style={{ marginTop: 6 }}>
              Evaluated {formatNumber(summary?.instances_evaluated ?? 0)} bounded candidates with zero optimality discrepancies against the exact oracle.
            </p>
          </div>
        </div>
      )}

      {hasTerminalIssue && issueInfo && (
        <div className={`alert ${status === 'FAILED' || status === 'INVALID' ? 'alert-danger' : 'alert-counterexample'} mb-6`} role="alert">
          <span className="alert-icon" aria-hidden="true">{issueInfo.icon}</span>
          <div className="alert-content">
            <h2 style={{ fontSize: '18px', margin: 0 }}>{issueInfo.title}</h2>
            <p className="text-sm text-secondary" style={{ marginTop: 6 }}>{issueInfo.message}</p>
            <div className="flex gap-3 flex-wrap mt-4">
              {issueInfo.canRetry && (
                <button type="button" className="btn btn-primary btn-sm" onClick={onRetry} disabled={retrying}>
                  {retrying ? 'Retrying…' : '⟳ Retry Experiment'}
                </button>
              )}
              <Link to="/experiments/new" className="btn btn-secondary btn-sm">
                Configure New Experiment
              </Link>
              <button type="button" className="btn btn-secondary btn-sm" onClick={() => onSelectTab('evidence')}>
                View Search Evidence &amp; Bounds →
              </button>
            </div>
          </div>
        </div>
      )}

      {/* Telemetry Summary Tiles */}
      <div className="metric-grid mb-6">
        <StatTile label="Candidates Evaluated" value={formatNumber(summary?.instances_evaluated ?? 0)} tone="primary" />
        <StatTile label="Counterexamples" value={formatNumber(summary?.counterexamples_count ?? 0)} tone={hasCounterexample ? 'warn' : 'success'} />
        <StatTile label="Worst Gap" value={summary?.worst_gap?.toFixed(4) ?? '—'} />
        <StatTile
          label="Coverage"
          value={sr ? (sr.coverage === 'RANDOMIZED_SAMPLE' ? 'SAMPLED' : sr.coverage) : '—'}
          note={sr ? `${(sr.coverage_ratio * 100).toFixed(2)}% of estimated space` : undefined}
        />
      </div>

      {/* Minimal Witness */}
      {hasCounterexample && witnessInstance && (
        <Card className="mb-6">
          <CardHeader>
            <h2>Discovered Counterexample Instance (Minimal Witness)</h2>
          </CardHeader>
          <CardBody>
            <p className="text-secondary text-sm mb-4">
              Verified problem instance that triggered suboptimality:
            </p>
            <InstanceViewer instance={witnessInstance} />
          </CardBody>
        </Card>
      )}

      {/* Inline Replay Player preview when steps are present */}
      {hasCounterexample && traceSteps.length > 0 && (
        <ReplayPlayer
          steps={traceSteps}
          divergenceStepIndex={forensics?.divergence_step_index}
          criticalGreedyAction={forensics?.critical_greedy_action}
          optimalAlternativeAction={forensics?.optimal_alternative_action}
          causalConsequence={forensics?.causal_consequence}
          greedyValue={witness.greedyValue}
          optimalValue={witness.optimalValue}
          absoluteGap={witness.absoluteGap}
          failurePercent={witness.failurePercent}
          greedyItemsSelected={witness.greedyItemsSelected}
          oracleItemsSelected={witness.oracleItemsSelected}
          greedyDescription={witness.greedyDescription}
          oracleDescription={witness.oracleDescription}
        />
      )}

      {/* Detailed summary table */}
      <Card className="mb-6">
        <CardHeader><h2>Execution Summary</h2></CardHeader>
        <DataTable ariaLabel="Experiment execution summary">
          <tbody>
            <tr>
              <td className="text-secondary text-sm">Candidates Evaluated</td>
              <td className="mono">{formatNumber(summary?.instances_evaluated ?? 0)}</td>
            </tr>
            <tr>
              <td className="text-secondary text-sm">Counterexamples Found</td>
              <td className="mono">{formatNumber(summary?.counterexamples_count ?? 0)}</td>
            </tr>
            <tr>
              <td className="text-secondary text-sm">Worst Gap Observed</td>
              <td className="mono">{summary?.worst_gap?.toFixed(4) ?? '—'}</td>
            </tr>
            {sr && (
              <>
                <tr>
                  <td className="text-secondary text-sm">Failure Rate</td>
                  <td className="mono">{(sr.failure_rate * 100).toFixed(4)}%</td>
                </tr>
                <tr>
                  <td className="text-secondary text-sm">Elapsed Time</td>
                  <td className="mono">{formatMs(sr.elapsed_time_ms)}</td>
                </tr>
                <tr>
                  <td className="text-secondary text-sm">Estimated Space</td>
                  <td className="mono">{formatNumber(sr.estimated_space_size)}</td>
                </tr>
              </>
            )}
          </tbody>
        </DataTable>
      </Card>

      <ExplanationPanel experimentId={experiment.id} status={experiment.status} />
    </div>
  );
}

function downloadTextFile(filename: string, content: string) {
  try {
    const blob = new Blob([content], { type: 'text/plain;charset=utf-8' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = filename;
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);
  } catch {
    // Fallback gracefully in restricted environments
  }
}

function CounterexampleTab({
  experiment,
  cx,
  forensics,
  status,
  executionResult,
  onRetry,
  retrying,
}: {
  experiment: ExperimentDetail;
  cx: CounterexampleDTO | null;
  forensics?: ForensicReport | null;
  status: string;
  executionResult: ExecutionResult | null;
  onRetry: () => void;
  retrying: boolean;
}) {
  const [exportFormat, setExportFormat] = useState<'json' | 'latex' | 'gtest'>('json');
  if (status === 'NO_COUNTEREXAMPLE') {
    return (
      <EmptyState
        icon="ℹ"
        title="No Counterexample Discovered in Configured Bounds"
        message="No counterexample was discovered within the configured search space."
      />
    );
  }
  if (!cx && NON_SUCCESS_TERMINAL_STATUSES.has(status)) {
    return <TerminalIssueEmptyState status={status} executionResult={executionResult} onRetry={onRetry} retrying={retrying} />;
  }
  if (!cx) {
    if (isTerminalStatus(status as ExperimentStatus)) {
      return <EmptyState icon="ℹ" title="Counterexample Data Unavailable" message="No counterexample payload returned." />;
    }
    return <LoadingPage message="Loading counterexample data…" />;
  }
  if (!cx.has_counterexample) {
    return <EmptyState icon="ℹ" title="No Counterexample in This Experiment" message="All evaluated candidates matched optimal." />;
  }

  const v = cx.final_verification;
  const witness = resolveWitnessPresentation(executionResult, cx, forensics ?? null, 'minimized');

  return (
    <div>
      <Card className="mb-6">
        <CardHeader><h2>Minimal Counterexample Instance</h2></CardHeader>
        <CardBody>
          <p className="text-secondary text-sm mb-4">
            <strong>{cx.minimality_status ?? 'Smallest verified counterexample under the configured ordering.'}</strong>
            {cx.ordering_criteria && <span style={{ display: 'block', marginTop: 4 }}>Ordering: {cx.ordering_criteria}</span>}
          </p>
          <InstanceViewer instance={cx.minimal_instance} />
        </CardBody>
      </Card>

      {v && (
        <div className="solution-grid mb-6">
          <div className="solution-col greedy">
            <div className="solution-col-header">⚠ Greedy Solution (Suboptimal)</div>
            <DataTable ariaLabel="Greedy solution details">
              <tbody>
                <tr>
                  <td className="text-secondary text-sm">Objective Value</td>
                  <td className="mono font-bold" style={{ color: 'var(--color-warn)' }}>{formatValue(v.greedy_value)}</td>
                </tr>
                {witness.greedyDescription && (
                  <tr>
                    <td className="text-secondary text-sm">Selected Elements</td>
                    <td className="mono">{witness.greedyDescription}</td>
                  </tr>
                )}
              </tbody>
            </DataTable>
          </div>

          <div className="solution-col optimal">
            <div className="solution-col-header">✓ Exact Optimal Solution</div>
            <DataTable ariaLabel="Optimal solution details">
              <tbody>
                <tr>
                  <td className="text-secondary text-sm">Objective Value</td>
                  <td className="mono font-bold" style={{ color: 'var(--color-success)' }}>{formatValue(v.optimal_value)}</td>
                </tr>
                {witness.oracleDescription && (
                  <tr>
                    <td className="text-secondary text-sm">Selected Elements</td>
                    <td className="mono">{witness.oracleDescription}</td>
                  </tr>
                )}
              </tbody>
            </DataTable>
          </div>
        </div>
      )}

      {v && (
        <div className="metric-grid mb-6">
          <StatTile label="Absolute Gap" value={formatValue(v.absolute_gap)} tone="warn" />
          <StatTile label="Relative Gap" value={formatValue(v.relative_gap)} />
          <StatTile label="Suboptimality" value={`${v.failure_percent.toFixed(1)}%`} />
          <StatTile label="Failure Type" value={v.status.replace('_', ' ')} />
        </div>
      )}

      {cx.reduction_steps > 0 && (
        <Card className="mb-6">
          <CardHeader><h2>Delta-Reduction Minimization Record</h2></CardHeader>
          <CardBody>
            <div className="solution-grid">
              <div>
                <h3 className="mb-2">Original Candidate</h3>
                <InstanceViewer instance={cx.original_instance} ariaLabel="Original candidate instance" />
              </div>
              <div>
                <h3 className="mb-2">Minimal Instance ({cx.reduction_steps} pass{cx.reduction_steps !== 1 ? 'es' : ''})</h3>
                <InstanceViewer instance={cx.minimal_instance} ariaLabel="Minimized candidate instance" />
              </div>
            </div>
          </CardBody>
        </Card>
      )}

      {(() => {
        const exportCode =
          exportFormat === 'json'
            ? buildCounterexampleJsonExport(experiment, cx)
            : exportFormat === 'latex'
              ? buildCounterexampleLatexExport(experiment, cx)
              : buildCounterexampleGoogleTestExport(experiment, cx);
        const ext = exportFormat === 'json' ? 'json' : exportFormat === 'latex' ? 'tex' : 'cpp';
        const fname = `${experiment.id}-witness.${ext}`;
        return (
          <Card>
            <CardHeader>
              <h2>Export Minimal Witness</h2>
              <button
                type="button"
                className="btn btn-secondary btn-sm"
                onClick={() => downloadTextFile(fname, exportCode)}
              >
                Download .{ext}
              </button>
            </CardHeader>
            <CardBody>
              <Tabs
                ariaLabel="Witness export format"
                activeTab={exportFormat}
                onChange={setExportFormat}
                tabs={[
                  { id: 'json', label: 'JSON Witness' },
                  { id: 'latex', label: 'LaTeX Figure' },
                  { id: 'gtest', label: 'GoogleTest Regression' },
                ]}
              />
              <div className="mt-4">
                <CodeBlock
                  label={`Exported ${exportFormat.toUpperCase()} (${fname})`}
                  code={exportCode}
                />
              </div>
            </CardBody>
          </Card>
        );
      })()}
    </div>
  );
}

function ForensicsTab({
  report,
  counterexample,
  status,
  executionResult,
  onRetry,
  retrying,
}: {
  report: ForensicReport | null;
  counterexample?: CounterexampleDTO | null;
  status: string;
  executionResult: ExecutionResult | null;
  onRetry: () => void;
  retrying: boolean;
}) {
  if (status === 'NO_COUNTEREXAMPLE') {
    return (
      <EmptyState
        icon="ℹ"
        title="No Divergence Trace Available"
        message="Greedy decisions matched exact optimality across the configured bounds."
      />
    );
  }
  if (!report && NON_SUCCESS_TERMINAL_STATUSES.has(status)) {
    return <TerminalIssueEmptyState status={status} executionResult={executionResult} onRetry={onRetry} retrying={retrying} />;
  }
  if (!report) {
    if (isTerminalStatus(status as ExperimentStatus)) {
      return <EmptyState icon="ℹ" title="Forensic Report Unavailable" message="No forensic divergence report was generated for this run." />;
    }
    return <LoadingPage message="Loading forensic report…" />;
  }

  const trace = report.greedy_trace;
  const witness = resolveWitnessPresentation(executionResult, counterexample ?? null, report, 'minimized');

  return (
    <div>
      {trace && trace.steps?.length > 0 && (
        <ReplayPlayer
          steps={trace.steps}
          divergenceStepIndex={report.divergence_step_index}
          criticalGreedyAction={report.critical_greedy_action}
          optimalAlternativeAction={report.optimal_alternative_action}
          causalConsequence={report.causal_consequence}
          greedyValue={witness.greedyValue}
          optimalValue={witness.optimalValue}
          absoluteGap={witness.absoluteGap}
          failurePercent={witness.failurePercent}
          greedyItemsSelected={witness.greedyItemsSelected}
          oracleItemsSelected={witness.oracleItemsSelected}
          greedyDescription={witness.greedyDescription}
          oracleDescription={witness.oracleDescription}
        />
      )}

      <Card className="mb-6">
        <CardHeader>
          <h2>Algorithmic Forensic Investigation</h2>
          <span className="badge badge-counterexample">
            {report.evidence_confidence?.replace(/_/g, ' ') ?? 'Verified Divergence'}
          </span>
        </CardHeader>
        <CardBody>
          <div className="quick-grid mb-4">
            <div className="instance-row" style={{ flexDirection: 'column', gap: 6 }}>
              <span className="instance-key">1. What Did Greedy Do?</span>
              <span className="mono text-sm">{report.critical_greedy_action}</span>
            </div>
            <div className="instance-row" style={{ flexDirection: 'column', gap: 6 }}>
              <span className="instance-key">2. Where Did It Diverge?</span>
              <span className="text-sm">Divergence at Step <strong>{report.divergence_step_index + 1}</strong></span>
            </div>
            <div className="instance-row" style={{ flexDirection: 'column', gap: 6 }}>
              <span className="instance-key">3. What Alternative Existed?</span>
              <span className="mono text-sm">{report.optimal_alternative_action}</span>
            </div>
            <div className="instance-row" style={{ flexDirection: 'column', gap: 6 }}>
              <span className="instance-key">4. Observed Consequence</span>
              <span className="text-sm">{report.causal_consequence}</span>
            </div>
          </div>
        </CardBody>
      </Card>

      {trace && trace.steps?.length > 0 && (
        <Card>
          <CardHeader><h2>Full Decision Trace ({trace.total_steps} steps)</h2></CardHeader>
          <CardBody>
            <div className="trace-list" role="list" aria-label="Greedy algorithm decision steps">
              {trace.steps.map(step => {
                const isDiv = step.step_index === report.divergence_step_index;
                return (
                  <div key={step.step_index} className={`trace-item${isDiv ? ' divergence' : ''}`} role="listitem">
                    <div className="trace-step-number">{step.step_index + 1}</div>
                    <div>
                      {isDiv && <span className="badge badge-counterexample mb-1">⚠ Critical Divergence Point</span>}
                      <div className="trace-action">{step.action_description}</div>
                      <div className="trace-state">Rule: <em>{step.heuristic_rule}</em></div>
                      <div className="trace-state">Before: {step.state_before} → After: {step.state_after}</div>
                      <div className="trace-state">Cumulative objective: <Token>{step.cumulative_objective}</Token></div>
                    </div>
                  </div>
                );
              })}
            </div>
          </CardBody>
        </Card>
      )}
    </div>
  );
}

function EvidenceTab({
  experiment,
  executionResult,
}: {
  experiment: ExperimentDetail;
  executionResult: ExecutionResult | null;
}) {
  const cfg = experiment.configuration;
  const sr = executionResult?.search_result;

  return (
    <div>
      <Card className="mb-6">
        <CardHeader><h2>Search Audit &amp; Execution Evidence</h2></CardHeader>
        <DataTable ariaLabel="Search audit metrics">
          <thead>
            <tr>
              <th>Metric</th>
              <th>Value</th>
              <th>Interpretation</th>
            </tr>
          </thead>
          <tbody>
            <tr>
              <td>Search Strategy</td>
              <td className="mono">{cfg?.strategy ?? '—'}</td>
              <td className="text-secondary text-sm">{cfg?.strategy ? SEARCH_STRATEGY_INFO[cfg.strategy]?.description : '—'}</td>
            </tr>
            <tr>
              <td>Search Mode</td>
              <td className="mono">{cfg?.mode ?? '—'}</td>
              <td className="text-secondary text-sm">{cfg?.mode ? SEARCH_MODE_INFO[cfg.mode]?.description : '—'}</td>
            </tr>
            {sr && (
              <>
                <tr>
                  <td>Candidates Evaluated</td>
                  <td className="mono">{formatNumber(sr.instances_evaluated)}</td>
                  <td className="text-secondary text-sm">Instances tested against exact oracle</td>
                </tr>
                <tr>
                  <td>Estimated Space Size</td>
                  <td className="mono">{formatNumber(sr.estimated_space_size)}</td>
                  <td className="text-secondary text-sm">Total combinations in configured bounds</td>
                </tr>
                <tr>
                  <td>Coverage</td>
                  <td><span className="badge badge-neutral">{sr.coverage === 'RANDOMIZED_SAMPLE' ? 'SAMPLED' : sr.coverage}</span></td>
                  <td className="text-secondary text-sm">{(sr.coverage_ratio * 100).toFixed(2)}% of estimated space</td>
                </tr>
                <tr>
                  <td>Elapsed Time</td>
                  <td className="mono">{formatMs(sr.elapsed_time_ms)}</td>
                  <td className="text-secondary text-sm">C++20 engine execution duration</td>
                </tr>
              </>
            )}
            <tr>
              <td>PRNG Seed</td>
              <td className="mono">{cfg?.random_seed ?? '—'}</td>
              <td className="text-secondary text-sm">Deterministic generator seed</td>
            </tr>
          </tbody>
        </DataTable>
      </Card>

      <CodeBlock label="Search Space Bounds JSON" code={JSON.stringify(cfg?.search_space ?? {}, null, 2)} />
    </div>
  );
}

function ReproducibilityTab({
  experiment,
  executionResult,
  onReproduce,
  reproducing,
  reproductionResult,
  reproductionError,
}: {
  experiment: ExperimentDetail;
  executionResult: ExecutionResult | null;
  onReproduce: () => void;
  reproducing: boolean;
  reproductionResult: ReproductionResult | null;
  reproductionError: string;
}) {
  const cfg = experiment.configuration;
  const token = executionResult?.reproducibility_token ?? experiment;
  const integrityHash = executionResult?.search_result?.integrity_hash ?? experiment.summary?.integrity_hash;
  const resultDigest = executionResult?.search_result?.result_digest ?? experiment.summary?.result_digest;

  return (
    <div>
      <Card className="mb-4">
        <CardHeader><h2>Deterministic Reproducibility Audit</h2></CardHeader>
        <CardBody>
          <p className="text-secondary mb-4">
            Re-running creates a new immutable child record linked via <Token>parent_experiment_id</Token> and verifies both FIPS 180-4 SHA-256 digests.
          </p>
          <DataTable ariaLabel="Reproducibility parameters" className="mb-4">
            <tbody>
              <tr>
                <td className="text-secondary text-sm">Experiment ID</td>
                <td className="mono">{experiment.id}</td>
              </tr>
              <tr>
                <td className="text-secondary text-sm">Strategy / Oracle</td>
                <td className="mono">{cfg?.strategy_id} / {cfg?.oracle_id}</td>
              </tr>
              <tr>
                <td className="text-secondary text-sm">Random Seed</td>
                <td className="mono">{cfg?.random_seed}</td>
              </tr>
              {integrityHash && (
                <tr>
                  <td className="text-secondary text-sm">Integrity Hash (SHA-256)</td>
                  <td className="mono text-xs" style={{ wordBreak: 'break-all' }}>{integrityHash}</td>
                </tr>
              )}
              {resultDigest && (
                <tr>
                  <td className="text-secondary text-sm">Result Digest (SHA-256)</td>
                  <td className="mono text-xs" style={{ wordBreak: 'break-all' }}>{resultDigest}</td>
                </tr>
              )}
            </tbody>
          </DataTable>

          {reproductionResult ? (
            <div className={`alert ${reproductionResult.is_deterministic_match ? 'alert-success' : 'alert-counterexample'} mb-4`} role="status">
              <span className="alert-icon" aria-hidden="true">{reproductionResult.is_deterministic_match ? '✓' : '⚠'}</span>
              <div className="alert-content">
                <div className="alert-title">
                  {reproductionResult.is_deterministic_match
                    ? 'Reproduction Complete: Deterministic Match Confirmed'
                    : 'Reproduction Complete: Results Differ'}
                </div>
                <div className="text-sm mt-4">{reproductionResult.match_summary}</div>
                {reproductionResult.hash_verified !== undefined && (
                  <div className="text-xs mono mt-4">
                    SHA-256 Hash Check: {reproductionResult.hash_verified ? 'VERIFIED' : 'MISMATCH'}
                  </div>
                )}
              </div>
            </div>
          ) : reproductionError ? (
            <div className="alert alert-danger mb-4" role="alert">
              <span className="alert-icon" aria-hidden="true">⛔</span>
              <div className="alert-content text-sm">{reproductionError}</div>
            </div>
          ) : null}

          <button
            type="button"
            id="reproduce-experiment"
            className="btn btn-primary"
            onClick={onReproduce}
            disabled={reproducing || !isTerminalStatus(experiment.status)}
            aria-label="Reproduce this experiment as a new linked run"
          >
            {reproducing ? <><Spinner /> Reproducing…</> : '⟳ Reproduce Experiment'}
          </button>
        </CardBody>
      </Card>

      {token && <CodeBlock label="Raw Reproducibility Token" code={JSON.stringify(token, null, 2)} />}
    </div>
  );
}

export function ExperimentDetailPage() {
  const { id } = useParams<{ id: string }>();
  const [searchParams] = useSearchParams();
  const { pushToast } = useToast();

  const initialTabParam = searchParams.get('tab');
  const initialTab: Tab =
    initialTabParam === 'counterexample' ||
    initialTabParam === 'forensics' ||
    initialTabParam === 'evidence' ||
    initialTabParam === 'reproducibility'
      ? initialTabParam
      : 'overview';

  const [experiment, setExperiment] = useState<ExperimentDetail | null>(null);
  const [executionStatus, setExecutionStatus] = useState<ExecutionStatus | null>(null);
  const [executionResult, setExecutionResult] = useState<ExecutionResult | null>(null);
  const [counterexample, setCounterexample] = useState<CounterexampleDTO | null>(null);
  const [forensics, setForensics] = useState<ForensicReport | null>(null);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState('');
  const [tab, setTab] = useState<Tab>(initialTab);

  const [reproducing, setReproducing] = useState(false);
  const [reproductionResult, setReproductionResult] = useState<ReproductionResult | null>(null);
  const [reproductionError, setReproductionError] = useState('');
  const [retrying, setRetrying] = useState(false);

  const fetchAllData = useCallback(async (expId: string) => {
    const exp = await experimentsApi.get(expId);
    if (isTerminalStatus(exp.status)) {
      const [result, cx, fr] = await Promise.all([
        experimentsApi.getResult(expId).catch(() => null),
        exp.status === 'COMPLETED' ? experimentsApi.getCounterexample(expId).catch(() => null) : Promise.resolve(null),
        exp.status === 'COMPLETED' ? experimentsApi.getForensics(expId).catch(() => null) : Promise.resolve(null),
      ]);
      return { exp, result, cx, fr, statusSnapshot: null as ExecutionStatus | null };
    }
    const statusSnapshot = isRunning(exp.status)
      ? await experimentsApi.getStatus(expId).catch(() => null)
      : null;
    return { exp, result: null, cx: null, fr: null, statusSnapshot };
  }, []);

  const applyFetchedData = useCallback((payload: Awaited<ReturnType<typeof fetchAllData>>) => {
    setExperiment(payload.exp);
    setExecutionResult(payload.result);
    setCounterexample(payload.cx);
    setForensics(payload.fr);
    if (payload.statusSnapshot) setExecutionStatus(payload.statusSnapshot);
  }, []);

  useEffect(() => {
    if (!id) return;
    let active = true;
    fetchAllData(id)
      .then(payload => { if (active) applyFetchedData(payload); })
      .catch(e => { if (active) setError(getErrorMessage(e)); })
      .finally(() => { if (active) setLoading(false); });
    return () => { active = false; };
  }, [id, fetchAllData, applyFetchedData]);

  useEffect(() => {
    if (!id || !experiment || isTerminalStatus(experiment.status)) return;
    const interval = window.setInterval(async () => {
      try {
        const status = await experimentsApi.getStatus(id);
        setExecutionStatus(status);
        if (isTerminalStatus(status.status)) {
          window.clearInterval(interval);
          const payload = await fetchAllData(id);
          applyFetchedData(payload);
        }
      } catch {
        window.clearInterval(interval);
      }
    }, 2000);
    return () => window.clearInterval(interval);
  }, [id, experiment, fetchAllData, applyFetchedData]);

  const handleRetry = useCallback(async () => {
    if (!id) return;
    setRetrying(true);
    setError('');
    try {
      await experimentsApi.run(id);
      const payload = await fetchAllData(id);
      applyFetchedData(payload);
    } catch (e) {
      setError(getErrorMessage(e));
    } finally {
      setRetrying(false);
    }
  }, [id, fetchAllData, applyFetchedData]);

  const handleReproduce = useCallback(async () => {
    if (!id) return;
    setReproducing(true);
    setReproductionError('');
    try {
      const res = await experimentsApi.reproduce(id);
      setReproductionResult(res);
      pushToast({
        title: res.is_deterministic_match ? 'SHA-256 verification passed' : 'Reproduction differed',
        description: res.reproduction_experiment_id,
        tone: res.is_deterministic_match ? 'success' : 'warn',
      });
    } catch (e) {
      setReproductionError(getErrorMessage(e));
    } finally {
      setReproducing(false);
    }
  }, [id, pushToast]);

  if (loading) return <LoadingPage message="Loading experiment…" />;
  if (error) {
    return (
      <main id="main-content" className="page-content">
        <div className="container">
          <ErrorState title="Failed to load experiment" message={error} onRetry={() => window.location.reload()} />
        </div>
      </main>
    );
  }
  if (!experiment) return null;

  const isActive = isRunning(experiment.status);
  const tabs: { id: Tab; label: string }[] = [
    { id: 'overview', label: 'Overview' },
    { id: 'counterexample', label: 'Counterexample' },
    { id: 'forensics', label: 'Forensic Divergence' },
    { id: 'evidence', label: 'Evidence & Limits' },
    { id: 'reproducibility', label: 'Reproducibility' },
  ];

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Experiments', to: '/experiments' }, { label: experiment.name }]} />

        <Card className="mb-4">
          <CardBody>
            <div className="flex items-start justify-between flex-wrap gap-4">
              <div>
                <div className="flex items-center flex-wrap gap-2 mb-2">
                  <span className="badge badge-neutral">{PROBLEM_LABELS[experiment.problem_type]}</span>
                  <StatusBadge status={experiment.status} />
                  {experiment.parent_experiment_id && <span className="badge badge-primary">Reproduction</span>}
                </div>
                <h1 style={{ fontSize: '21px', marginBottom: 6 }}>{experiment.name}</h1>
                <div className="flex gap-4 flex-wrap text-xs text-tertiary">
                  <span>ID: <code className="mono">{experiment.id}</code></span>
                  <span>Created: {formatDate(experiment.created_at)}</span>
                  <span>Strategy: <code className="mono">{experiment.configuration?.strategy_id}</code></span>
                  <span>Seed: <code className="mono">{experiment.configuration?.random_seed}</code></span>
                </div>
              </div>
              <div className="flex gap-2 flex-wrap">
                <Link to={`/visualizer?experimentId=${encodeURIComponent(experiment.id)}`} className="btn btn-secondary btn-sm">
                  Pipeline Visualizer →
                </Link>
                {isTerminalStatus(experiment.status) && (
                  <button type="button" className="btn btn-secondary btn-sm" onClick={handleReproduce} disabled={reproducing}>
                    {reproducing ? <Spinner /> : '⟳ Reproduce'}
                  </button>
                )}
              </div>
            </div>
          </CardBody>
        </Card>

        {isActive ? (
          <Card>
            <CardBody>
              <div className="flex items-center gap-3 mb-4">
                <Spinner size="large" />
                <div>
                  <h2>Experiment Running</h2>
                  <p className="text-secondary text-sm">Status: {executionStatus?.status ?? experiment.status}</p>
                </div>
              </div>
            </CardBody>
          </Card>
        ) : (
          <>
            <Tabs tabs={tabs} activeTab={tab} onChange={setTab} ariaLabel="Experiment result sections" />
            <div style={{ marginTop: 'var(--space-6)' }}>
              {tab === 'overview' && (
                <div id="tabpanel-overview" role="tabpanel" aria-labelledby="tab-overview">
                  <OverviewTab
                    experiment={experiment}
                    executionResult={executionResult}
                    counterexample={counterexample}
                    forensics={forensics}
                    onSelectTab={setTab}
                    onRetry={handleRetry}
                    retrying={retrying}
                  />
                </div>
              )}
              {tab === 'counterexample' && (
                <div id="tabpanel-counterexample" role="tabpanel" aria-labelledby="tab-counterexample">
                  <CounterexampleTab
                    experiment={experiment}
                    cx={counterexample}
                    forensics={forensics}
                    status={experiment.status}
                    executionResult={executionResult}
                    onRetry={handleRetry}
                    retrying={retrying}
                  />
                </div>
              )}
              {tab === 'forensics' && (
                <div id="tabpanel-forensics" role="tabpanel" aria-labelledby="tab-forensics">
                  <ForensicsTab
                    report={forensics}
                    counterexample={counterexample}
                    status={experiment.status}
                    executionResult={executionResult}
                    onRetry={handleRetry}
                    retrying={retrying}
                  />
                </div>
              )}
              {tab === 'evidence' && (
                <div id="tabpanel-evidence" role="tabpanel" aria-labelledby="tab-evidence">
                  <EvidenceTab experiment={experiment} executionResult={executionResult} />
                </div>
              )}
              {tab === 'reproducibility' && (
                <div id="tabpanel-reproducibility" role="tabpanel" aria-labelledby="tab-reproducibility">
                  <ReproducibilityTab
                    experiment={experiment}
                    executionResult={executionResult}
                    onReproduce={handleReproduce}
                    reproducing={reproducing}
                    reproductionResult={reproductionResult}
                    reproductionError={reproductionError}
                  />
                </div>
              )}
            </div>
          </>
        )}
      </div>
    </main>
  );
}
