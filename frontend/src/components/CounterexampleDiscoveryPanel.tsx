import type {
  CounterexampleDTO,
  CreateExperimentRequest,
  ExecutionResult,
  ForensicReport,
} from '../types';
import { EmptyState, InstanceViewer, StatTile } from './Shared';
import { SyntaxJson } from './SyntaxJson';
import { formatMs, formatNumber, formatValue } from '../utils/format';

export function CounterexampleDiscoveryPanel({
  request,
  executionResult,
  counterexample,
  forensics,
}: {
  request: CreateExperimentRequest;
  executionResult: ExecutionResult | null;
  counterexample: CounterexampleDTO | null;
  forensics: ForensicReport | null;
}) {
  const sr = executionResult?.search_result ?? null;

  if (!sr) {
    return (
      <section className="card mb-6" aria-label="Counterexample discovery visualizer">
        <div className="card-header">
          <h2>Counterexample Discovery Execution Tree</h2>
        </div>
        <div className="card-body">
          <EmptyState
            icon="🔍"
            title="Awaiting Search Sweep Data"
            message="Run the experiment pipeline to observe candidate sweep volume, counterexample discovery, delta minimization, and forensic divergence."
          />
        </div>
      </section>
    );
  }

  const totalEvaluated = sr.instances_evaluated;
  const failing = sr.counterexamples_found;
  const passing = Math.max(0, totalEvaluated - failing);
  const passPct = totalEvaluated > 0 ? (passing / totalEvaluated) * 100 : 0;
  const failPct = totalEvaluated > 0 ? (failing / totalEvaluated) * 100 : 0;
  const verification = counterexample?.final_verification ?? sr.best_verification ?? null;

  return (
    <section className="card mb-6" aria-label="Counterexample discovery tree">
      <div className="card-header">
        <div>
          <h2 style={{ marginBottom: 2 }}>Counterexample Discovery Timeline &amp; Tree</h2>
          <p className="text-secondary text-sm">
            Traces candidate generation budget, sweep pass/failure outcomes, delta-reduction, and causal proof.
          </p>
        </div>
        <span className={`badge ${sr.has_counterexample ? 'badge-danger' : 'badge-success'}`}>
          {sr.has_counterexample ? 'COUNTEREXAMPLE VERIFIED' : 'NO COUNTEREXAMPLE FOUND'}
        </span>
      </div>

      <div className="card-body">
        <div className="metric-grid mb-5">
          <StatTile label="Estimated Space" value={formatNumber(sr.estimated_space_size)} />
          <StatTile label="Evaluated Cases" value={formatNumber(totalEvaluated)} tone="primary" />
          <StatTile label="Passing Cases" value={formatNumber(passing)} tone="success" note={`${passPct.toFixed(2)}%`} />
          <StatTile
            label="Failing Cases"
            value={formatNumber(failing)}
            tone={failing > 0 ? 'danger' : 'success'}
            note={`${failPct.toFixed(2)}% rate`}
          />
        </div>

        {/* Visual Pass/Fail Sweep Proportion Bar */}
        <div className="viz-sweep-bar-wrap mb-5">
          <div className="flex items-center justify-between text-xs text-secondary mb-2">
            <span>Candidate Outcome Breakdown ({sr.coverage === 'RANDOMIZED_SAMPLE' ? 'SAMPLED' : sr.coverage}, {(sr.coverage_ratio * 100).toFixed(2)}% coverage)</span>
            <span className="mono">{formatMs(sr.elapsed_time_ms)} total search</span>
          </div>
          <div className="viz-sweep-bar" role="img" aria-label={`${passing} passing candidates and ${failing} failing candidates`}>
            <div className="viz-sweep-pass" style={{ width: `${passPct}%` }} />
            <div className="viz-sweep-fail" style={{ width: `${failPct}%` }} />
          </div>
          <div className="text-xs text-tertiary" style={{ marginTop: 8 }}>
            <strong>Engine Architecture Note:</strong> C++ <code className="inline-token">SearchEngine::run</code>{' '}
            evaluates generated test cases sequentially in memory, retains only <code className="inline-token">best_instance</code>{' '}
            (per <code className="inline-token">{request.mode}</code> mode), and reports aggregate pass/fail totals rather than streaming every individual candidate JSON.
          </div>
        </div>

        {/* Visual Execution Tree */}
        <div className="viz-tree">
          {/* Tree Node 1: Generator Setup */}
          <div className="viz-tree-node node-info">
            <div className="viz-tree-badge">NODE 1 · GENERATOR</div>
            <div className="viz-tree-title">
              Bounded Space &amp; Candidate Stream ({sr.strategy} / Mode: {sr.mode})
            </div>
            <p className="text-sm text-secondary">
              Seed <code className="inline-token">{request.random_seed}</code>, ceiling{' '}
              <code className="inline-token">{formatNumber(request.max_candidates)}</code> candidates /{' '}
              <code className="inline-token">{formatNumber(request.max_time_ms)} ms</code>.
            </p>
          </div>

          <div className="viz-tree-branch">
            {/* Passing branch */}
            <div className="viz-tree-node node-success">
              <div className="viz-tree-badge">BRANCH A · OPTIMAL MATCH</div>
              <div className="viz-tree-title">{formatNumber(passing)} Passed Cases</div>
              <p className="text-sm text-secondary">
                Greedy matched the exact oracle objective ({passPct.toFixed(2)}% of evaluated instances).
              </p>
            </div>

            {/* Failing branch */}
            <div className={`viz-tree-node ${failing > 0 ? 'node-danger' : 'node-neutral'}`}>
              <div className="viz-tree-badge">BRANCH B · COUNTEREXAMPLES</div>
              <div className="viz-tree-title">{formatNumber(failing)} Failed Cases</div>
              <p className="text-sm text-secondary">
                {failing > 0
                  ? `Greedy violated optimality or feasibility (${failPct.toFixed(2)}%, worst gap ${formatValue(sr.worst_gap)}).`
                  : 'Zero failing instances observed under configured heuristic and bounds.'}
              </p>
            </div>
          </div>

          {/* Witness & Minimization Stages (only if counterexample exists) */}
          {sr.has_counterexample && (
            <>
              <div className="viz-tree-node node-danger">
                <div className="viz-tree-badge">NODE 3 · INITIAL DISCOVERED TEST CASE</div>
                <div className="viz-tree-title">Retained Witness ({sr.mode} Selection)</div>
                <div className="mt-2">
                  <InstanceViewer
                    instance={counterexample?.original_instance ?? sr.best_instance}
                    ariaLabel="Initial counterexample test case"
                  />
                </div>
              </div>

              <div className="viz-tree-node node-processing">
                <div className="viz-tree-badge">NODE 4 · DELTA-MINIMIZER</div>
                <div className="viz-tree-title">
                  {counterexample && counterexample.reduction_steps > 0
                    ? `Shrunk in ${counterexample.reduction_steps} Pass(es) (-${counterexample.reduction_percent.toFixed(1)}%)`
                    : 'Already Minimal Witness Verified'}
                </div>
                <p className="text-sm text-secondary mb-3">
                  {counterexample?.minimality_status ?? '1-minimal verified counterexample under configured deletions.'}
                </p>
                <div className="viz-io-grid">
                  <SyntaxJson
                    label="Original Witness (Before Minimization)"
                    data={counterexample?.original_instance ?? sr.best_instance}
                    maxHeight={200}
                  />
                  <SyntaxJson
                    label="Minimized Counterexample (1-Minimal)"
                    data={counterexample?.minimal_instance ?? sr.best_instance}
                    maxHeight={200}
                  />
                </div>
              </div>

              <div className="viz-tree-node node-danger">
                <div className="viz-tree-badge">NODE 5 · CAUSAL PROOF &amp; OPTIMAL ALTERNATIVE</div>
                <div className="viz-tree-title">
                  {forensics
                    ? `Why Greedy Fails — Divergence at Step ${forensics.divergence_step_index + 1}`
                    : 'Verified Suboptimality Proof'}
                </div>
                {forensics && (
                  <div className="viz-io-grid mt-3">
                    <div className="viz-proof-card danger">
                      <div className="text-xs font-semibold uppercase mb-1">Critical Greedy Choice</div>
                      <div className="mono text-sm mb-2">{forensics.critical_greedy_action}</div>
                      <div className="text-xs text-secondary">{forensics.causal_consequence}</div>
                    </div>
                    <div className="viz-proof-card success">
                      <div className="text-xs font-semibold uppercase mb-1">Optimal Oracle Alternative</div>
                      <div className="mono text-sm mb-2">{forensics.optimal_alternative_action}</div>
                      {verification && (
                        <div className="text-xs text-secondary mono">
                          Greedy: {formatValue(verification.greedy_value)} vs Optimal: {formatValue(verification.optimal_value)}{' '}
                          (Gap: {formatValue(verification.absolute_gap)})
                        </div>
                      )}
                    </div>
                  </div>
                )}
              </div>
            </>
          )}
        </div>
      </div>
    </section>
  );
}
