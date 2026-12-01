import { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { experimentsApi, problemsApi, getErrorMessage } from '../api';
import type { ExperimentSummary, ProblemMetadata } from '../types';
import { PROBLEM_LABELS } from '../types';
import { StatusBadge } from '../components/StatusBadge';
import { Card, CardBody, CardHeader, EmptyState, ErrorState, SkeletonBlock, StatTile } from '../components/Shared';
import { formatNumber } from '../utils/format';

export function HomePage() {
  const [problems, setProblems] = useState<ProblemMetadata[]>([]);
  const [experiments, setExperiments] = useState<ExperimentSummary[]>([]);
  const [totalExperiments, setTotalExperiments] = useState(0);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState('');

  const loadStats = () => {
    setLoading(true);
    setError('');
    Promise.all([
      problemsApi.list(),
      experimentsApi.list({ size: 50, direction: 'desc' }),
    ])
      .then(([probs, page]) => {
        setProblems(probs);
        setExperiments(page.content ?? []);
        setTotalExperiments(page.total_elements ?? page.totalElements ?? (page.content?.length ?? 0));
      })
      .catch(e => setError(getErrorMessage(e)))
      .finally(() => setLoading(false));
  };

  useEffect(() => {
    let cancelled = false;
    Promise.all([
      problemsApi.list(),
      experimentsApi.list({ size: 50, direction: 'desc' }),
    ])
      .then(([probs, page]) => {
        if (!cancelled) {
          setProblems(probs);
          setExperiments(page.content ?? []);
          setTotalExperiments(page.total_elements ?? page.totalElements ?? (page.content?.length ?? 0));
          setLoading(false);
        }
      })
      .catch(e => {
        if (!cancelled) {
          setError(getErrorMessage(e));
          setLoading(false);
        }
      });
    return () => { cancelled = true; };
  }, []);

  const cxRuns = experiments.filter(e => e.has_counterexample).length;
  const totalEvaluated = experiments.reduce((acc, e) => acc + (e.instances_evaluated ?? 0), 0);

  const familyBreakdown = problems.map(p => {
    const famRuns = experiments.filter(e => e.problem_type === p.id);
    const broken = famRuns.filter(e => e.has_counterexample).length;
    return { id: p.id, name: p.name, total: famRuns.length, broken };
  });

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        {/* Hero */}
        <section className="hero-workbench" aria-labelledby="hero-heading">
          <div style={{ maxWidth: '760px' }}>
            <span className="badge badge-primary mb-3">
              Algorithmic Verification &amp; Forensic Workbench
            </span>
            <h1 id="hero-heading" className="text-display mb-3">
              Discover, Minimize &amp; Replay Where Greedy Algorithms Fail
            </h1>
            <p className="text-secondary" style={{ fontSize: '15.5px', lineHeight: '24px', marginBottom: 'var(--space-6)' }}>
              Configure bounded parameter spaces, cross-check greedy heuristics against independent exact oracles
              (DP, BFS, Subset DP, LP duality), shrink counterexamples via delta-reduction, and replay divergence steps deterministically.
            </p>
            <div className="flex gap-3 flex-wrap">
              <Link to="/experiments/new" className="btn btn-primary btn-lg" id="home-create-experiment">
                + Launch Counterexample Search
              </Link>
              <Link to="/visualizer" className="btn btn-secondary btn-lg" id="home-open-visualizer">
                Inspect Execution Pipeline
              </Link>
              <Link to="/experiments" className="btn btn-secondary btn-lg">
                Browse Experiments
              </Link>
              <Link to="/problems" className="btn btn-ghost btn-lg">
                Problem Catalogue
              </Link>
            </div>
          </div>
        </section>

        {/* Live Telemetry Stats */}
        <section aria-labelledby="live-stats-heading" className="mb-6">
          <div className="flex items-center justify-between mb-3">
            <h2 id="live-stats-heading">Live Workbench Telemetry</h2>
            <span className="text-xs text-tertiary">Backed by Spring Boot + C++20 Engine</span>
          </div>

          {error ? (
            <ErrorState title="Could not reach backend telemetry" message={error} onRetry={loadStats} />
          ) : loading ? (
            <div className="metric-grid" role="status" aria-label="Loading live statistics">
              {Array.from({ length: 4 }).map((_, i) => (
                <div key={i} className="metric-card">
                  <SkeletonBlock height={12} width="55%" />
                  <div style={{ height: 10 }} />
                  <SkeletonBlock height={28} width="45%" />
                </div>
              ))}
            </div>
          ) : (
            <div className="metric-grid">
              <StatTile
                label="Problem Families"
                value={problems.length}
                tone="primary"
                note="Exact independent oracles"
              />
              <StatTile
                label="Recorded Experiments"
                value={formatNumber(totalExperiments)}
                note="Reproducible SHA-256 runs"
              />
              <StatTile
                label="Counterexamples Found"
                value={formatNumber(cxRuns)}
                tone={cxRuns > 0 ? 'warn' : 'success'}
                note="Recent 50 runs inspected"
              />
              <StatTile
                label="Candidates Verified"
                value={formatNumber(totalEvaluated)}
                tone="success"
                note="Dual greedy vs oracle evaluations"
              />
            </div>
          )}
        </section>

        {/* Quick-Start Cards */}
        <section aria-labelledby="quickstart-heading" className="mb-6">
          <h2 id="quickstart-heading" className="mb-3">Quick-Start Workflows</h2>
          <div className="quick-grid">
            <Card>
              <CardHeader>
                <h3>1. Break a Heuristic</h3>
                <span className="badge badge-warn">Discovery</span>
              </CardHeader>
              <CardBody>
                <p className="text-secondary text-sm mb-4">
                  Pick Coin Change, 0/1 Knapsack, Activity Selection, Fractional Knapsack, or Huffman Coding and search for optimality failures.
                </p>
                <Link to="/experiments/new" className="btn btn-primary btn-sm">
                  Start Discovery →
                </Link>
              </CardBody>
            </Card>

            <Card>
              <CardHeader>
                <h3>2. Replay &amp; Forensics</h3>
                <span className="badge badge-primary">Trace</span>
              </CardHeader>
              <CardBody>
                <p className="text-secondary text-sm mb-4">
                  Scrub step-by-step through any discovered counterexample to inspect the critical greedy vs oracle divergence step.
                </p>
                <Link to="/experiments" className="btn btn-secondary btn-sm">
                  Inspect Runs →
                </Link>
              </CardBody>
            </Card>

            <Card>
              <CardHeader>
                <h3>3. Explore Oracles</h3>
                <span className="badge badge-success">Catalogue</span>
              </CardHeader>
              <CardBody>
                <p className="text-secondary text-sm mb-4">
                  Compare exact verification algorithms (Unbounded DP, Scaled DP, Weighted-Median LP, Subset DP) and optimality bounds.
                </p>
                <Link to="/problems" className="btn btn-secondary btn-sm">
                  View Families →
                </Link>
              </CardBody>
            </Card>

            <Card>
              <CardHeader>
                <h3>4. Theory Certifier</h3>
                <span className="badge badge-primary">Proof / Witness</span>
              </CardHeader>
              <CardBody>
                <p className="text-secondary text-sm mb-4">
                  Verify Coin Systems via the Kozen-Zaks bound or test Independence Systems for Matroid axioms and constructive failures.
                </p>
                <Link to="/certifier" className="btn btn-secondary btn-sm">
                  Open Certifier →
                </Link>
              </CardBody>
            </Card>

            <Card>
              <CardHeader>
                <h3>5. Cash Machine &amp; Currency Lab</h3>
                <span className="badge badge-warn">Real-World Audit</span>
              </CardHeader>
              <CardBody>
                <p className="text-secondary text-sm mb-4">
                  Audit world currencies (USD, EUR, INR, GBP, JPY, pre-1971 GBP), repair non-canonical coin sets, and simulate depleted ATM cassettes.
                </p>
                <Link to="/cash-machine" className="btn btn-secondary btn-sm">
                  Open ATM Lab →
                </Link>
              </CardBody>
            </Card>

            <Card>
              <CardHeader>
                <h3>6. Ratio &amp; Complexity Lab</h3>
                <span className="badge badge-primary">Empirical Bounds</span>
              </CardHeader>
              <CardBody>
                <p className="text-secondary text-sm mb-4">
                  Hunt worst-case greedy approximation ratios via hill-climbing (vs 1/2-approx knapsack) and fit log-log runtime scaling slopes.
                </p>
                <Link to="/labs" className="btn btn-secondary btn-sm">
                  Open Labs →
                </Link>
              </CardBody>
            </Card>

            <Card>
              <CardHeader>
                <h3>7. Failure Atlas &amp; Witness Exports</h3>
                <span className="badge badge-neutral">JSON / LaTeX / C++</span>
              </CardHeader>
              <CardBody>
                <p className="text-secondary text-sm mb-4">
                  Explore canonical failure traps across all 7 families with permalinks and export minimal witnesses to LaTeX or GoogleTest.
                </p>
                <Link to="/atlas" className="btn btn-secondary btn-sm">
                  Browse Atlas →
                </Link>
              </CardBody>
            </Card>
          </div>
        </section>

        {/* Recent Activity & SVG Family Activity Chart */}
        {!loading && !error && (
          <section aria-labelledby="activity-heading" className="mb-6">
            <div className="solution-grid">
              <Card>
                <CardHeader>
                  <h2 id="activity-heading">Recent Counterexample Runs</h2>
                  <Link to="/experiments" className="btn btn-ghost btn-sm">View all →</Link>
                </CardHeader>
                <CardBody>
                  {experiments.length === 0 ? (
                    <EmptyState
                      icon="⚗"
                      title="No experiments recorded yet"
                      message="Launch your first Coin Change or Knapsack experiment to populate live telemetry."
                      actions={<Link to="/experiments/new" className="btn btn-primary btn-sm">+ Create First Run</Link>}
                    />
                  ) : (
                    <div className="flex flex-col gap-2">
                      {experiments.slice(0, 5).map(exp => (
                        <Link
                          key={exp.id}
                          to={`/experiments/${exp.id}`}
                          className="instance-row"
                          style={{ alignItems: 'center', justifyContent: 'space-between' }}
                        >
                          <div>
                            <div className="font-semibold">{exp.name}</div>
                            <div className="text-xs text-tertiary mono">
                              {PROBLEM_LABELS[exp.problem_type]} · {formatNumber(exp.instances_evaluated)} evals
                            </div>
                          </div>
                          <StatusBadge status={exp.status} />
                        </Link>
                      ))}
                    </div>
                  )}
                </CardBody>
              </Card>

              <Card>
                <CardHeader>
                  <h2>Runs by Problem Family (SVG Summary)</h2>
                </CardHeader>
                <CardBody>
                  {familyBreakdown.length === 0 ? (
                    <p className="text-secondary text-sm">No problem families loaded.</p>
                  ) : (
                    <svg
                      viewBox={`0 0 360 ${Math.max(120, familyBreakdown.length * 36)}`}
                      width="100%"
                      role="img"
                      aria-label="Chart of recent experiment counts by problem family"
                    >
                      {familyBreakdown.map((item, idx) => {
                        const y = 12 + idx * 34;
                        const maxTotal = Math.max(1, ...familyBreakdown.map(f => f.total));
                        const totalW = Math.round((item.total / maxTotal) * 140);
                        const brokenW = item.total > 0 ? Math.round((item.broken / item.total) * totalW) : 0;
                        return (
                          <g key={item.id} transform={`translate(0, ${y})`}>
                            <text x="0" y="15" fontSize="11.5" fill="currentColor" fontFamily="var(--font-mono)">
                              {item.id}
                            </text>
                            <rect x="148" y="4" width="140" height="14" rx="4" fill="var(--color-surface-subtle)" />
                            <rect x="148" y="4" width={totalW} height="14" rx="4" fill="var(--color-primary)" opacity="0.7" />
                            <rect x="148" y="4" width={brokenW} height="14" rx="4" fill="var(--color-warn)" />
                            <text x="296" y="15" fontSize="11" fill="currentColor" fontFamily="var(--font-mono)">
                              {item.broken}/{item.total} cx
                            </text>
                          </g>
                        );
                      })}
                    </svg>
                  )}
                  <p className="text-xs text-tertiary" style={{ marginTop: 8 }}>
                    Amber indicates runs with verified counterexamples; primary bar shows total runs in family.
                  </p>
                </CardBody>
              </Card>
            </div>
          </section>
        )}

        {/* Pipeline Overview */}
        <section aria-labelledby="pipeline-heading">
          <h2 id="pipeline-heading" className="text-xs text-tertiary uppercase tracking-wider mb-3">
            Automated Verification Pipeline
          </h2>
          <div className="pipeline" role="list" aria-label="Counterexample discovery pipeline stages">
            {[
              { label: 'Problem & Bounds', desc: 'Validated search config' },
              { label: 'Candidate Search', desc: 'Exhaustive / Guided / Random' },
              { label: 'Exact Oracle', desc: 'Independent optimal solver' },
              { label: 'Delta Minimization', desc: '1-minimal witness reduction' },
              { label: 'Replay Forensics', desc: 'Divergence step localization' },
              { label: 'SHA-256 Audit', desc: 'Deterministic replay proof' },
            ].map((step, i, arr) => (
              <span key={step.label} className="flex items-center gap-2" role="listitem">
                <span className="pipeline-step">
                  <strong style={{ display: 'block', fontSize: '13px' }}>{step.label}</strong>
                  <span className="text-xs text-tertiary">{step.desc}</span>
                </span>
                {i < arr.length - 1 && <span className="pipeline-arrow" aria-hidden="true">→</span>}
              </span>
            ))}
          </div>
        </section>
      </div>
    </main>
  );
}
