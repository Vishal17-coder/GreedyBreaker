import { useState } from 'react';
import { getErrorMessage, labsApi } from '../api';
import {
  Badge,
  Breadcrumb,
  Card,
  CardBody,
  CardHeader,
  CodeBlock,
  DataTable,
  InstanceViewer,
  StatTile,
  Tabs,
} from '../components/Shared';
import type { ComplexityLabResponse, RatioHuntResponse, RatioTrajectoryPoint } from '../types';

type LabsTab = 'ratio' | 'complexity';

const RATIO_STRATEGY_OPTIONS: Record<string, { id: string; label: string }[]> = {
  knapsack_01: [
    { id: 'value_density_descending', label: 'value_density_descending (unbounded worst case)' },
    { id: 'density_or_best_item', label: 'density_or_best_item (1/2-approx)' },
    { id: 'max_value_first', label: 'max_value_first' },
    { id: 'min_weight_first', label: 'min_weight_first' },
  ],
  coin_change: [
    { id: 'largest_denomination_first', label: 'largest_denomination_first' },
  ],
  activity_selection: [
    { id: 'shortest_interval', label: 'shortest_interval' },
    { id: 'earliest_start_time', label: 'earliest_start_time' },
    { id: 'earliest_finish_time', label: 'earliest_finish_time (optimal)' },
  ],
  huffman_coding: [
    { id: 'shannon_fano', label: 'shannon_fano (breakable heuristic)' },
    { id: 'standard_huffman', label: 'standard_huffman (optimal)' },
  ],
};

function formatNs(ns: number): string {
  if (ns >= 1_000_000) return `${(ns / 1_000_000).toFixed(2)} ms`;
  if (ns >= 1_000) return `${(ns / 1_000).toFixed(2)} us`;
  return `${Math.round(ns)} ns`;
}

function TrajectorySvgChart({
  points,
  boundNumeric,
}: {
  points: RatioTrajectoryPoint[];
  boundNumeric: number | null;
}) {
  if (points.length === 0) return null;

  const width = 680;
  const height = 220;
  const padL = 52;
  const padR = 20;
  const padT = 18;
  const padB = 34;
  const plotW = width - padL - padR;
  const plotH = height - padT - padB;

  const maxEval = Math.max(1, points[points.length - 1].eval_index);
  const maxY = Math.max(
    boundNumeric ?? 1.5,
    ...points.map(p => p.best_ratio),
    1.5
  );

  const mapX = (e: number) => padL + (e / maxEval) * plotW;
  const mapY = (r: number) => padT + plotH - ((r - 1.0) / Math.max(0.2, maxY - 1.0)) * plotH;

  const pathD = points
    .map((pt, idx) => `${idx === 0 ? 'M' : 'L'} ${mapX(pt.eval_index).toFixed(1)} ${mapY(pt.best_ratio).toFixed(1)}`)
    .join(' ');

  return (
    <svg
      viewBox={`0 0 ${width} ${height}`}
      width="100%"
      role="img"
      aria-label="Best observed approximation ratio trajectory across evaluations"
    >
      <line x1={padL} y1={padT + plotH} x2={width - padR} y2={padT + plotH} stroke="var(--color-border)" />
      <line x1={padL} y1={padT} x2={padL} y2={padT + plotH} stroke="var(--color-border)" />

      {boundNumeric != null && (
        <g>
          <line
            x1={padL}
            y1={mapY(boundNumeric)}
            x2={width - padR}
            y2={mapY(boundNumeric)}
            stroke="var(--color-success)"
            strokeWidth="1.5"
            strokeDasharray="5 4"
          />
          <text
            x={width - padR - 4}
            y={mapY(boundNumeric) - 5}
            textAnchor="end"
            fontSize="11"
            fill="var(--color-success)"
            fontFamily="var(--font-mono)"
          >
            Theoretical ceiling {boundNumeric.toFixed(1)}x
          </text>
        </g>
      )}

      <path d={pathD} fill="none" stroke="var(--color-warn)" strokeWidth="2.5" />
      {points.map((pt, i) => (
        <circle
          key={i}
          cx={mapX(pt.eval_index)}
          cy={mapY(pt.best_ratio)}
          r="3.2"
          fill="var(--color-primary)"
        >
          <title>{`Eval ${pt.eval_index}: best ${pt.best_ratio.toFixed(3)}x`}</title>
        </circle>
      ))}

      <text x={padL - 8} y={padT + 10} textAnchor="end" fontSize="11" fill="currentColor" fontFamily="var(--font-mono)">
        {maxY.toFixed(1)}x
      </text>
      <text x={padL - 8} y={padT + plotH} textAnchor="end" fontSize="11" fill="currentColor" fontFamily="var(--font-mono)">
        1.0x
      </text>
      <text x={width / 2} y={height - 8} textAnchor="middle" fontSize="11" fill="currentColor" fontFamily="var(--font-mono)">
        Hill-Climbing Evaluations (0 to {maxEval})
      </text>
    </svg>
  );
}

function LogLogScalingSvgChart({ data }: { data: ComplexityLabResponse }) {
  const pts = data.points;
  if (pts.length === 0) return null;

  const width = 680;
  const height = 240;
  const padL = 62;
  const padR = 24;
  const padT = 20;
  const padB = 38;
  const plotW = width - padL - padR;
  const plotH = height - padT - padB;

  const xs = pts.map(p => Math.log2(p.n));
  const gy = pts.map(p => Math.log2(Math.max(1, p.greedy_median_ns)));
  const oy = pts.map(p => Math.log2(Math.max(1, p.oracle_median_ns)));

  const minX = Math.min(...xs);
  const maxX = Math.max(minX + 0.5, ...xs);
  const minY = Math.min(...gy, ...oy);
  const maxY = Math.max(minY + 1.0, ...gy, ...oy);

  const mapX = (lx: number) => padL + ((lx - minX) / (maxX - minX)) * plotW;
  const mapY = (ly: number) => padT + plotH - ((ly - minY) / (maxY - minY)) * plotH;

  const greedyPath = pts
    .map((_p, i) => `${i === 0 ? 'M' : 'L'} ${mapX(xs[i]).toFixed(1)} ${mapY(gy[i]).toFixed(1)}`)
    .join(' ');
  const oraclePath = pts
    .map((_p, i) => `${i === 0 ? 'M' : 'L'} ${mapX(xs[i]).toFixed(1)} ${mapY(oy[i]).toFixed(1)}`)
    .join(' ');

  return (
    <div>
      <svg
        viewBox={`0 0 ${width} ${height}`}
        width="100%"
        role="img"
        aria-label="Log-log empirical runtime scaling of greedy vs exact oracle"
      >
        <line x1={padL} y1={padT + plotH} x2={width - padR} y2={padT + plotH} stroke="var(--color-border)" />
        <line x1={padL} y1={padT} x2={padL} y2={padT + plotH} stroke="var(--color-border)" />

        <path d={greedyPath} fill="none" stroke="var(--color-primary)" strokeWidth="2.5" />
        <path d={oraclePath} fill="none" stroke="var(--color-warn)" strokeWidth="2.5" />

        {pts.map((p, i) => (
          <g key={p.n}>
            <circle cx={mapX(xs[i])} cy={mapY(gy[i])} r="4" fill="var(--color-primary)">
              <title>{`N=${p.n} Greedy median ${formatNs(p.greedy_median_ns)}`}</title>
            </circle>
            <circle cx={mapX(xs[i])} cy={mapY(oy[i])} r="4" fill="var(--color-warn)">
              <title>{`N=${p.n} Oracle median ${formatNs(p.oracle_median_ns)}`}</title>
            </circle>
            <text
              x={mapX(xs[i])}
              y={height - 14}
              textAnchor="middle"
              fontSize="10.5"
              fill="currentColor"
              fontFamily="var(--font-mono)"
            >
              N={p.n}
            </text>
          </g>
        ))}

        <text x={padL - 8} y={padT + 10} textAnchor="end" fontSize="10.5" fill="currentColor" fontFamily="var(--font-mono)">
          {`2^${maxY.toFixed(1)} ns`}
        </text>
        <text x={padL - 8} y={padT + plotH} textAnchor="end" fontSize="10.5" fill="currentColor" fontFamily="var(--font-mono)">
          {`2^${minY.toFixed(1)} ns`}
        </text>
      </svg>
      <div className="flex gap-4 text-xs mt-2">
        <span className="mono" style={{ color: 'var(--color-primary)' }}>
          ● Greedy OLS slope = {data.empirical_greedy_slope.toFixed(2)} (R²={data.greedy_r2.toFixed(3)})
        </span>
        <span className="mono" style={{ color: 'var(--color-warn)' }}>
          ● Oracle OLS slope = {data.empirical_oracle_slope.toFixed(2)} (R²={data.oracle_r2.toFixed(3)})
        </span>
      </div>
    </div>
  );
}

export function LabsPage() {
  const [tab, setTab] = useState<LabsTab>('ratio');

  // Ratio Hunter state
  const [problemType, setProblemType] = useState('knapsack_01');
  const [strategyId, setStrategyId] = useState('value_density_descending');
  const [ratioN, setRatioN] = useState(5);
  const [scaleBound, setScaleBound] = useState(100);
  const [restarts, setRestarts] = useState(8);
  const [stepsPerRestart, setStepsPerRestart] = useState(80);
  const [ratioSeed, setRatioSeed] = useState(42);
  const [ratioLoading, setRatioLoading] = useState(false);
  const [ratioError, setRatioError] = useState('');
  const [ratioResult, setRatioResult] = useState<RatioHuntResponse | null>(null);
  const [comparisonHalf, setComparisonHalf] = useState<RatioHuntResponse | null>(null);

  // Complexity Lab state
  const [compProblem, setCompProblem] = useState('knapsack_01');
  const [compRepeats, setCompRepeats] = useState(7);
  const [compSeed, setCompSeed] = useState(42);
  const [compLoading, setCompLoading] = useState(false);
  const [compError, setCompError] = useState('');
  const [compResult, setCompResult] = useState<ComplexityLabResponse | null>(null);

  const handleProblemChange = (nextProb: string) => {
    setProblemType(nextProb);
    const first = RATIO_STRATEGY_OPTIONS[nextProb]?.[0]?.id ?? 'default';
    setStrategyId(first);
    if (nextProb === 'huffman_coding' && ratioN > 10) setRatioN(6);
    if (nextProb === 'coin_change' && ratioN > 8) setRatioN(4);
  };

  const handleRunRatioHunt = async () => {
    setRatioError('');
    setComparisonHalf(null);
    setRatioLoading(true);
    try {
      const res = await labsApi.ratioHunt({
        problemType,
        strategyId,
        n: ratioN,
        scaleBound,
        restarts,
        stepsPerRestart,
        seed: ratioSeed,
      });
      setRatioResult(res);
    } catch (e) {
      setRatioError(getErrorMessage(e));
    } finally {
      setRatioLoading(false);
    }
  };

  const handleCompareHalfApprox = async () => {
    setProblemType('knapsack_01');
    setStrategyId('value_density_descending');
    setRatioError('');
    setRatioLoading(true);
    try {
      const [plain, half] = await Promise.all([
        labsApi.ratioHunt({
          problemType: 'knapsack_01',
          strategyId: 'value_density_descending',
          n: 4,
          scaleBound: 80,
          restarts: 6,
          stepsPerRestart: 60,
          seed: ratioSeed,
        }),
        labsApi.ratioHunt({
          problemType: 'knapsack_01',
          strategyId: 'density_or_best_item',
          n: 4,
          scaleBound: 80,
          restarts: 6,
          stepsPerRestart: 60,
          seed: ratioSeed,
        }),
      ]);
      setRatioResult(plain);
      setComparisonHalf(half);
    } catch (e) {
      setRatioError(getErrorMessage(e));
    } finally {
      setRatioLoading(false);
    }
  };

  const handleRunComplexity = async () => {
    setCompError('');
    setCompLoading(true);
    try {
      const res = await labsApi.complexityLab({
        problemType: compProblem,
        repeats: compRepeats,
        seed: compSeed,
      });
      setCompResult(res);
    } catch (e) {
      setCompError(getErrorMessage(e));
    } finally {
      setCompLoading(false);
    }
  };

  const strategies = RATIO_STRATEGY_OPTIONS[problemType] ?? [];

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb
          items={[
            { label: 'Overview', to: '/' },
            { label: 'Ratio Hunter & Complexity Lab' },
          ]}
        />

        <div className="page-header mb-6">
          <div>
            <span className="badge badge-primary mb-2">Empirical Algorithmics</span>
            <h1>Worst-Case Ratio Hunter &amp; Complexity Lab</h1>
            <p className="text-secondary mt-1">
              Maximize approximation ratios via seeded hill-climbing (contrasting plain Knapsack density greedy vs 1/2-approx)
              and measure median/IQR log-log runtime slopes across doubling input ladders.
            </p>
          </div>
        </div>

        <Tabs
          ariaLabel="Labs sections"
          activeTab={tab}
          onChange={setTab}
          tabs={[
            { id: 'ratio', label: 'Worst-Case Ratio Hunter' },
            { id: 'complexity', label: 'Empirical Complexity Lab' },
          ]}
        />

        {tab === 'ratio' && (
          <div className="mt-5 flex flex-col gap-5">
            <Card>
              <CardHeader>
                <h2>Hill-Climbing Ratio Hunter</h2>
                <button
                  type="button"
                  className="btn btn-secondary btn-sm"
                  onClick={() => void handleCompareHalfApprox()}
                  disabled={ratioLoading}
                >
                  Compare Density vs 1/2-Approx (Knapsack)
                </button>
              </CardHeader>
              <CardBody>
                <div className="metric-grid mb-4">
                  <div>
                    <label htmlFor="ratio-problem" className="form-label">Problem Family</label>
                    <select
                      id="ratio-problem"
                      className="form-input"
                      value={problemType}
                      onChange={e => handleProblemChange(e.target.value)}
                    >
                      <option value="knapsack_01">0/1 Knapsack</option>
                      <option value="coin_change">Coin Change</option>
                      <option value="activity_selection">Activity Selection</option>
                      <option value="huffman_coding">Huffman / Shannon-Fano</option>
                    </select>
                  </div>

                  <div>
                    <label htmlFor="ratio-strategy" className="form-label">Greedy Strategy</label>
                    <select
                      id="ratio-strategy"
                      className="form-input"
                      value={strategyId}
                      onChange={e => setStrategyId(e.target.value)}
                    >
                      {strategies.map(s => (
                        <option key={s.id} value={s.id}>
                          {s.label}
                        </option>
                      ))}
                    </select>
                  </div>

                  <div>
                    <label htmlFor="ratio-n" className="form-label">Items / Size N</label>
                    <input
                      id="ratio-n"
                      type="number"
                      min={2}
                      max={14}
                      className="form-input mono"
                      value={ratioN}
                      onChange={e => setRatioN(Number(e.target.value))}
                    />
                  </div>

                  <div>
                    <label htmlFor="ratio-seed" className="form-label">Seed / Restarts / Steps</label>
                    <div className="flex gap-2">
                      <input
                        id="ratio-seed"
                        type="number"
                        className="form-input mono"
                        value={ratioSeed}
                        onChange={e => setRatioSeed(Number(e.target.value))}
                      />
                      <input
                        aria-label="Restarts"
                        type="number"
                        min={1}
                        max={16}
                        className="form-input mono"
                        value={restarts}
                        onChange={e => setRestarts(Number(e.target.value))}
                      />
                      <input
                        aria-label="Steps per restart"
                        type="number"
                        min={5}
                        max={200}
                        className="form-input mono"
                        value={stepsPerRestart}
                        onChange={e => setStepsPerRestart(Number(e.target.value))}
                      />
                    </div>
                  </div>
                </div>

                <div className="flex items-center gap-3 flex-wrap">
                  <div style={{ width: 180 }}>
                    <label htmlFor="ratio-scale" className="form-label">Scale Bound (10-500)</label>
                    <input
                      id="ratio-scale"
                      type="number"
                      min={10}
                      max={500}
                      className="form-input mono"
                      value={scaleBound}
                      onChange={e => setScaleBound(Number(e.target.value))}
                    />
                  </div>
                  <button
                    type="button"
                    className="btn btn-primary"
                    onClick={() => void handleRunRatioHunt()}
                    disabled={ratioLoading}
                    style={{ marginTop: 22 }}
                  >
                    {ratioLoading ? 'Hunting Worst Ratio...' : 'Run Ratio Hunter'}
                  </button>
                </div>

                {ratioError && (
                  <div className="alert alert-error mt-3" role="alert">
                    {ratioError}
                  </div>
                )}
              </CardBody>
            </Card>

            {comparisonHalf && ratioResult && (
              <Card>
                <CardHeader>
                  <h2>1/2-Approximation Comparison (Empirical Check)</h2>
                  <Badge variant="success">Bounded vs Unbounded</Badge>
                </CardHeader>
                <CardBody>
                  <div className="metric-grid">
                    <StatTile
                      label="Plain Density Worst Ratio"
                      value={`${ratioResult.worst_ratio.toFixed(2)}x`}
                      tone="warn"
                      note="Greedy density fails unboundedly"
                    />
                    <StatTile
                      label="Density + Best Item (1/2-Approx)"
                      value={`${comparisonHalf.worst_ratio.toFixed(2)}x`}
                      tone="success"
                      note={`Theoretical bound: <= ${(comparisonHalf.theoretical_bound_numeric ?? 2).toFixed(1)}x`}
                    />
                  </div>
                </CardBody>
              </Card>
            )}

            {ratioResult && (
              <>
                <div className="alert alert-warn" role="note">
                  <strong>Honesty Scope:</strong> {ratioResult.disclaimer} Reference:{' '}
                  {ratioResult.known_theoretical_bound}
                </div>

                <div className="metric-grid">
                  <StatTile
                    label="Observed Worst Ratio"
                    value={
                      ratioResult.unbounded_ratio_seen
                        ? 'Unbounded (>1e6)'
                        : `${ratioResult.worst_ratio.toFixed(3)}x`
                    }
                    tone={ratioResult.worst_ratio > 1.0 + 1e-6 ? 'warn' : 'success'}
                    note={`Greedy=${ratioResult.greedy_value} vs OPT=${ratioResult.optimal_value}`}
                  />
                  <StatTile
                    label="Worst Absolute Gap"
                    value={ratioResult.worst_gap.toFixed(2)}
                    tone="primary"
                  />
                  <StatTile
                    label="Evaluations"
                    value={ratioResult.total_evaluations}
                    note={`${ratioResult.restarts} restarts × ${ratioResult.steps_per_restart} steps`}
                  />
                </div>

                <Card>
                  <CardHeader>
                    <h2>Best Ratio Progression (SVG)</h2>
                  </CardHeader>
                  <CardBody>
                    <TrajectorySvgChart
                      points={ratioResult.trajectory}
                      boundNumeric={ratioResult.theoretical_bound_numeric}
                    />
                  </CardBody>
                </Card>

                <Card>
                  <CardHeader>
                    <h2>Worst Counterexample Found (seed={ratioResult.seed})</h2>
                  </CardHeader>
                  <CardBody>
                    <InstanceViewer instance={ratioResult.best_instance} ariaLabel="Worst ratio instance" />
                  </CardBody>
                </Card>
              </>
            )}
          </div>
        )}

        {tab === 'complexity' && (
          <div className="mt-5 flex flex-col gap-5">
            <Card>
              <CardHeader>
                <h2>Doubling N Empirical Scaling Benchmark</h2>
                <Badge variant="neutral">Median + IQR</Badge>
              </CardHeader>
              <CardBody>
                <div className="metric-grid mb-4">
                  <div>
                    <label htmlFor="comp-problem" className="form-label">Problem Family</label>
                    <select
                      id="comp-problem"
                      className="form-input"
                      value={compProblem}
                      onChange={e => setCompProblem(e.target.value)}
                    >
                      <option value="knapsack_01">0/1 Knapsack (Greedy vs 2D DP)</option>
                      <option value="coin_change">Coin Change (Greedy vs DP)</option>
                      <option value="activity_selection">Activity Selection (Greedy vs Interval DP)</option>
                      <option value="fractional_knapsack">Fractional Knapsack (Sort Greedy vs O(N) LP)</option>
                      <option value="huffman_coding">Huffman Coding (Greedy vs O(3^N) Subset DP)</option>
                    </select>
                  </div>
                  <div>
                    <label htmlFor="comp-repeats" className="form-label">Timed Repeats (3-15)</label>
                    <input
                      id="comp-repeats"
                      type="number"
                      min={3}
                      max={15}
                      className="form-input mono"
                      value={compRepeats}
                      onChange={e => setCompRepeats(Number(e.target.value))}
                    />
                  </div>
                  <div>
                    <label htmlFor="comp-seed" className="form-label">Seed</label>
                    <input
                      id="comp-seed"
                      type="number"
                      className="form-input mono"
                      value={compSeed}
                      onChange={e => setCompSeed(Number(e.target.value))}
                    />
                  </div>
                </div>

                <button
                  type="button"
                  className="btn btn-primary"
                  onClick={() => void handleRunComplexity()}
                  disabled={compLoading}
                >
                  {compLoading ? 'Measuring Ladder...' : 'Run Complexity Benchmark'}
                </button>

                {compError && (
                  <div className="alert alert-error mt-3" role="alert">
                    {compError}
                  </div>
                )}
              </CardBody>
            </Card>

            {compResult && (
              <>
                <div className="alert alert-warn" role="note">
                  <strong>Measurement Caveat:</strong> {compResult.caveat}
                </div>

                <div className="metric-grid">
                  <StatTile
                    label="Empirical Greedy Slope"
                    value={compResult.empirical_greedy_slope.toFixed(2)}
                    tone="primary"
                    note={`R²=${compResult.greedy_r2.toFixed(3)} · ${compResult.theoretical_greedy}`}
                  />
                  <StatTile
                    label="Empirical Oracle Slope"
                    value={compResult.empirical_oracle_slope.toFixed(2)}
                    tone="warn"
                    note={`R²=${compResult.oracle_r2.toFixed(3)} · ${compResult.theoretical_oracle}`}
                  />
                </div>

                <Card>
                  <CardHeader>
                    <h2>Log-Log Empirical Scaling Curve (SVG)</h2>
                  </CardHeader>
                  <CardBody>
                    <LogLogScalingSvgChart data={compResult} />
                  </CardBody>
                </Card>

                <Card>
                  <CardHeader>
                    <h2>Measured Ladder Points</h2>
                  </CardHeader>
                  <CardBody>
                    <DataTable ariaLabel="Empirical runtime measurements">
                      <thead>
                        <tr>
                          <th>N</th>
                          <th>Greedy Median (IQR)</th>
                          <th>Greedy Doubling Exp</th>
                          <th>Oracle Median (IQR)</th>
                          <th>Oracle Doubling Exp</th>
                        </tr>
                      </thead>
                      <tbody>
                        {compResult.points.map(pt => (
                          <tr key={pt.n}>
                            <td className="mono">{pt.n}</td>
                            <td className="mono text-xs">
                              {formatNs(pt.greedy_median_ns)} (±{formatNs(pt.greedy_iqr_ns)})
                            </td>
                            <td className="mono text-xs">
                              {pt.greedy_doubling_exponent != null
                                ? pt.greedy_doubling_exponent.toFixed(2)
                                : '—'}
                            </td>
                            <td className="mono text-xs">
                              {formatNs(pt.oracle_median_ns)} (±{formatNs(pt.oracle_iqr_ns)})
                            </td>
                            <td className="mono text-xs">
                              {pt.oracle_doubling_exponent != null
                                ? pt.oracle_doubling_exponent.toFixed(2)
                                : '—'}
                            </td>
                          </tr>
                        ))}
                      </tbody>
                    </DataTable>
                    <div className="mt-3">
                      <CodeBlock
                        label="Theoretical Big-O Reference"
                        code={`Greedy (${compResult.strategy_id}): ${compResult.theoretical_greedy}\nOracle (${compResult.oracle_id}): ${compResult.theoretical_oracle}`}
                      />
                    </div>
                  </CardBody>
                </Card>
              </>
            )}
          </div>
        )}
      </div>
    </main>
  );
}
