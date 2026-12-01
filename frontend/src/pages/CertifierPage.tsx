import { useMemo, useState } from 'react';
import { certifierApi, getErrorMessage } from '../api';
import type { CoinCertifyResponse, EngineTraceStep, MatroidCertifyResponse } from '../types';
import { ReplayPlayer } from '../components/ReplayPlayer';
import {
  Badge,
  Breadcrumb,
  Card,
  CardBody,
  CardHeader,
  CodeBlock,
  DataTable,
  InstanceViewer,
  Spinner,
  StatTile,
  Tabs,
} from '../components/Shared';

type CertifierTab = 'coin' | 'matroid';

const COIN_PRESETS: { label: string; value: string }[] = [
  { label: '{1, 3, 4} Non-Canonical', value: '1, 3, 4' },
  { label: '{1, 5, 10, 25} US Canonical', value: '1, 5, 10, 25' },
  { label: '{1, 6, 10} Non-Canonical', value: '1, 6, 10' },
  { label: '{1, 7} Binary Canonical', value: '1, 7' },
];

const MATROID_PRESETS: { id: string; label: string; desc: string }[] = [
  { id: 'path3_matchings', label: '3-Edge Path Matchings', desc: 'NOT a matroid (A={e2}, B={e1,e3})' },
  { id: 'graphic_k4', label: 'Graphic Matroid K4', desc: 'Acyclic forest subgraphs of K4 (MATROID)' },
  { id: 'uniform', label: 'Uniform U(2,4)', desc: 'All subsets of size <= 2 (MATROID)' },
  { id: 'partition', label: 'Partition Matroid', desc: 'At most 1 from {A1,A2} and {B1,B2} (MATROID)' },
];

function buildCoinReplaySteps(res: CoinCertifyResponse): EngineTraceStep[] {
  if (res.smallest_counterexample == null || !res.greedy_coins.length) return [];
  let rem = res.smallest_counterexample;
  return res.greedy_coins.map((coin, idx) => {
    const before = rem;
    rem = before - coin;
    return {
      step_index: idx,
      action_description: `Selected coin ${coin}`,
      heuristic_rule: 'Pick largest denomination <= remaining target',
      state_before: `Remaining: ${before}`,
      state_after: `Remaining: ${rem}`,
      cumulative_objective: idx + 1,
    };
  });
}

function buildMatroidReplaySteps(res: MatroidCertifyResponse): EngineTraceStep[] {
  if (res.verdict !== 'NOT_MATROID' || !res.greedy_result?.selected?.length) return [];
  let cum = 0;
  return res.greedy_result.selected.map((elIdx, stepIdx) => {
    const label = res.labels?.[elIdx] ?? `e${elIdx}`;
    const w = res.witness_weights?.[elIdx] ?? 0;
    const prev = cum;
    cum += w;
    return {
      step_index: stepIdx,
      action_description: `Picked element ${label} (weight ${w})`,
      heuristic_rule: 'Pick highest-weight element keeping independence',
      state_before: `Weight sum: ${prev}`,
      state_after: `Weight sum: ${cum}`,
      cumulative_objective: cum,
    };
  });
}

export function CertifierPage() {
  const [tab, setTab] = useState<CertifierTab>('coin');

  // Coin-system state
  const [coinInput, setCoinInput] = useState('1, 3, 4');
  const [coinLoading, setCoinLoading] = useState(false);
  const [coinError, setCoinError] = useState('');
  const [coinResult, setCoinResult] = useState<CoinCertifyResponse | null>(null);

  // Matroid state
  const [matroidMode, setMatroidMode] = useState<'preset' | 'custom'>('preset');
  const [preset, setPreset] = useState('path3_matchings');
  const [groundN, setGroundN] = useState(4);
  const [customSetsJson, setCustomSetsJson] = useState('[[], [0], [1], [2], [3], [0,1], [2,3]]');
  const [matroidSeed, setMatroidSeed] = useState(42);
  const [matroidLoading, setMatroidLoading] = useState(false);
  const [matroidError, setMatroidError] = useState('');
  const [matroidResult, setMatroidResult] = useState<MatroidCertifyResponse | null>(null);

  const runCoinCertify = async (rawStr?: string) => {
    const src = rawStr ?? coinInput;
    const nums = src
      .split(/[\s,;]+/)
      .map(s => s.trim())
      .filter(Boolean)
      .map(s => Number(s));

    if (nums.length === 0 || nums.some(n => !Number.isInteger(n) || n <= 0)) {
      setCoinError('Enter positive integer denominations separated by commas (must include 1).');
      return;
    }

    setCoinLoading(true);
    setCoinError('');
    try {
      const res = await certifierApi.certifyCoinSystem(nums);
      setCoinResult(res);
    } catch (e) {
      setCoinError(getErrorMessage(e));
    } finally {
      setCoinLoading(false);
    }
  };

  const runMatroidCertify = async (overridePreset?: string) => {
    setMatroidLoading(true);
    setMatroidError('');
    try {
      if (overridePreset || matroidMode === 'preset') {
        const res = await certifierApi.certifyMatroid({
          preset: overridePreset ?? preset,
          seed: matroidSeed,
          weight_trials: 25,
        });
        setMatroidResult(res);
      } else {
        let parsed: number[][];
        try {
          parsed = JSON.parse(customSetsJson) as number[][];
        } catch {
          setMatroidError('Invalid JSON format for independent sets. Example: [[], [0], [1]]');
          setMatroidLoading(false);
          return;
        }
        const res = await certifierApi.certifyMatroid({
          ground_set_size: groundN,
          independent_sets: parsed,
          seed: matroidSeed,
          weight_trials: 25,
        });
        setMatroidResult(res);
      }
    } catch (e) {
      setMatroidError(getErrorMessage(e));
    } finally {
      setMatroidLoading(false);
    }
  };

  const coinSteps = useMemo(() => (coinResult ? buildCoinReplaySteps(coinResult) : []), [coinResult]);
  const matroidSteps = useMemo(() => (matroidResult ? buildMatroidReplaySteps(matroidResult) : []), [matroidResult]);

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Theory Certifier' }]} />
        <div className="page-header">
          <h1>Algorithmic Theory Certifier</h1>
          <p className="text-secondary text-sm">
            Formally certify when greedy is provably optimal across unbounded targets (Kozen-Zaks) or all positive weight functions (Edmonds-Rado), or construct minimal witnesses when axioms fail.
          </p>
        </div>

        <Tabs
          tabs={[
            { id: 'coin', label: 'Coin-System Certifier (Kozen-Zaks)' },
            { id: 'matroid', label: 'Matroid Independence Certifier (Edmonds-Rado)' },
          ]}
          activeTab={tab}
          onChange={setTab}
          ariaLabel="Theory certifier suites"
        />

        <div style={{ marginTop: 'var(--space-6)' }}>
          {tab === 'coin' && (
            <div id="tabpanel-coin" role="tabpanel" aria-labelledby="tab-coin">
              <Card className="mb-6">
                <CardHeader>
                  <h2>Certify Coin Denominations</h2>
                  <Badge variant="primary">Kozen-Zaks Bound &lt; c_(n-1) + c_n</Badge>
                </CardHeader>
                <CardBody>
                  <div className="flex gap-2 flex-wrap mb-4">
                    {COIN_PRESETS.map(p => (
                      <button
                        key={p.value}
                        type="button"
                        className="btn btn-secondary btn-sm"
                        onClick={() => {
                          setCoinInput(p.value);
                          void runCoinCertify(p.value);
                        }}
                      >
                        {p.label}
                      </button>
                    ))}
                  </div>

                  <div className="flex gap-3 items-end flex-wrap">
                    <div className="form-group" style={{ flex: 1, minWidth: 240 }}>
                      <label className="form-label" htmlFor="coin-denom-input">Denominations (include 1)</label>
                      <input
                        id="coin-denom-input"
                        type="text"
                        className="input mono"
                        value={coinInput}
                        onChange={e => setCoinInput(e.target.value)}
                        placeholder="e.g. 1, 3, 4"
                      />
                    </div>
                    <button
                      type="button"
                      className="btn btn-primary"
                      onClick={() => void runCoinCertify()}
                      disabled={coinLoading}
                    >
                      {coinLoading ? <><Spinner /> Certifying…</> : 'Certify Coin System'}
                    </button>
                  </div>

                  {coinError && (
                    <div className="alert alert-danger mt-4" role="alert">
                      <span className="alert-icon" aria-hidden="true">⛔</span>
                      <div className="alert-content text-sm">{coinError}</div>
                    </div>
                  )}
                </CardBody>
              </Card>

              {coinResult && (
                <div>
                  <div
                    className={`alert ${coinResult.verdict === 'CANONICAL' ? 'alert-success' : 'alert-counterexample'} mb-6`}
                    role="status"
                  >
                    <span className="alert-icon" aria-hidden="true">
                      {coinResult.verdict === 'CANONICAL' ? '✓' : '⚠'}
                    </span>
                    <div className="alert-content">
                      <div className="flex items-center gap-2 flex-wrap">
                        <Badge variant={coinResult.verdict === 'CANONICAL' ? 'success' : 'warn'}>
                          {coinResult.verdict}
                        </Badge>
                        <strong>
                          {coinResult.verdict === 'CANONICAL'
                            ? `System {${coinResult.denominations.join(', ')}} is certified canonical for all amounts >= 1`
                            : `Non-canonical! Smallest counterexample found at target ${coinResult.smallest_counterexample}`}
                        </strong>
                      </div>
                      <p className="text-sm text-secondary mt-4">{coinResult.theorem}</p>
                    </div>
                  </div>

                  <div className="metric-grid mb-6">
                    <StatTile
                      label="Verdict"
                      value={coinResult.verdict}
                      tone={coinResult.verdict === 'CANONICAL' ? 'success' : 'warn'}
                    />
                    <StatTile
                      label="Kozen-Zaks Exclusive Bound"
                      value={coinResult.kozen_zaks_bound}
                      note={`Checked targets 1 .. ${coinResult.max_amount_checked}`}
                    />
                    <StatTile
                      label="Amounts Checked"
                      value={coinResult.amounts_checked}
                      tone="primary"
                    />
                    <StatTile
                      label="Complexity"
                      value={coinResult.complexity}
                      valueStyle={{ fontSize: '18px' }}
                    />
                  </div>

                  {coinResult.verdict === 'NON_CANONICAL' && coinResult.smallest_counterexample != null && (
                    <>
                      <Card className="mb-6">
                        <CardHeader><h3>Minimal Coin-System Certificate Witness</h3></CardHeader>
                        <CardBody>
                          <InstanceViewer
                            instance={{
                              denominations: coinResult.denominations,
                              smallest_counterexample: coinResult.smallest_counterexample,
                              greedy_coins: coinResult.greedy_coins,
                              optimal_coins: coinResult.optimal_coins,
                            }}
                          />
                        </CardBody>
                      </Card>

                      <ReplayPlayer
                        steps={coinSteps}
                        divergenceStepIndex={0}
                        criticalGreedyAction={`Greedy selected coin ${coinResult.greedy_coins[0]} first`}
                        optimalAlternativeAction={`Exact DP starts with coin ${coinResult.optimal_coins[0]}`}
                        causalConsequence={`Picking ${coinResult.greedy_coins[0]} needed ${coinResult.greedy_count} coins (${coinResult.greedy_coins.join(' + ')}) instead of optimal ${coinResult.optimal_count} (${coinResult.optimal_coins.join(' + ')}).`}
                        greedyValue={coinResult.greedy_count}
                        optimalValue={coinResult.optimal_count}
                        absoluteGap={coinResult.gap}
                        failurePercent={(coinResult.gap / Math.max(1, coinResult.optimal_count)) * 100}
                        greedyItemsSelected={coinResult.greedy_coins}
                        oracleItemsSelected={coinResult.optimal_coins}
                      />
                    </>
                  )}
                </div>
              )}
            </div>
          )}

          {tab === 'matroid' && (
            <div id="tabpanel-matroid" role="tabpanel" aria-labelledby="tab-matroid">
              <Card className="mb-6">
                <CardHeader>
                  <h2>Matroid Independence System Verifier</h2>
                  <Badge variant="primary">Bitmask Axioms (n &lt;= 12)</Badge>
                </CardHeader>
                <CardBody>
                  <div className="flex gap-2 mb-4">
                    <button
                      type="button"
                      className={`btn btn-sm ${matroidMode === 'preset' ? 'btn-primary' : 'btn-secondary'}`}
                      onClick={() => setMatroidMode('preset')}
                    >
                      Built-In Presets
                    </button>
                    <button
                      type="button"
                      className={`btn btn-sm ${matroidMode === 'custom' ? 'btn-primary' : 'btn-secondary'}`}
                      onClick={() => setMatroidMode('custom')}
                    >
                      Custom Subset Family
                    </button>
                  </div>

                  {matroidMode === 'preset' ? (
                    <div className="quick-grid mb-4">
                      {MATROID_PRESETS.map(p => (
                        <button
                          key={p.id}
                          type="button"
                          className={`mode-card${preset === p.id ? ' selected' : ''}`}
                          style={{ textAlign: 'left' }}
                          onClick={() => {
                            setPreset(p.id);
                            void runMatroidCertify(p.id);
                          }}
                        >
                          <div className="font-semibold mb-1">{p.label}</div>
                          <div className="text-xs text-secondary">{p.desc}</div>
                        </button>
                      ))}
                    </div>
                  ) : (
                    <div className="flex flex-col gap-3 mb-4">
                      <div className="flex gap-4 flex-wrap">
                        <div className="form-group" style={{ width: 160 }}>
                          <label className="form-label" htmlFor="matroid-n">Ground Set Size (n &lt;= 12)</label>
                          <input
                            id="matroid-n"
                            type="number"
                            min={1}
                            max={12}
                            className="input mono"
                            value={groundN}
                            onChange={e => setGroundN(parseInt(e.target.value, 10) || 4)}
                          />
                        </div>
                        <div className="form-group" style={{ width: 160 }}>
                          <label className="form-label" htmlFor="matroid-seed">Validation Seed</label>
                          <input
                            id="matroid-seed"
                            type="number"
                            className="input mono"
                            value={matroidSeed}
                            onChange={e => setMatroidSeed(parseInt(e.target.value, 10) || 42)}
                          />
                        </div>
                      </div>
                      <div className="form-group">
                        <label className="form-label" htmlFor="matroid-sets">Independent Sets JSON</label>
                        <input
                          id="matroid-sets"
                          type="text"
                          className="input mono"
                          value={customSetsJson}
                          onChange={e => setCustomSetsJson(e.target.value)}
                        />
                      </div>
                    </div>
                  )}

                  <button
                    type="button"
                    className="btn btn-primary"
                    onClick={() => void runMatroidCertify()}
                    disabled={matroidLoading}
                  >
                    {matroidLoading ? <><Spinner /> Checking Axioms…</> : 'Verify Matroid Axioms'}
                  </button>

                  {matroidError && (
                    <div className="alert alert-danger mt-4" role="alert">
                      <span className="alert-icon" aria-hidden="true">⛔</span>
                      <div className="alert-content text-sm">{matroidError}</div>
                    </div>
                  )}
                </CardBody>
              </Card>

              {matroidResult && (
                <div>
                  <div
                    className={`alert ${matroidResult.verdict === 'MATROID' ? 'alert-success' : 'alert-counterexample'} mb-6`}
                    role="status"
                  >
                    <span className="alert-icon" aria-hidden="true">
                      {matroidResult.verdict === 'MATROID' ? '✓' : '⚠'}
                    </span>
                    <div className="alert-content">
                      <div className="flex items-center gap-2 flex-wrap">
                        <Badge variant={matroidResult.verdict === 'MATROID' ? 'success' : 'warn'}>
                          {matroidResult.verdict}
                        </Badge>
                        <strong>
                          {matroidResult.verdict === 'MATROID'
                            ? `Matroid verified across n=${matroidResult.ground_set_size} (${matroidResult.independent_set_count} independent sets); ${matroidResult.random_weight_trials_count}/${matroidResult.random_weight_trials_count} seeded greedy trials optimal`
                            : `Violated ${matroidResult.axiom_violated} axiom — Constructive Greedy Failure Witness Generated`}
                        </strong>
                      </div>
                      <p className="text-sm text-secondary mt-4">{matroidResult.theorem}</p>
                    </div>
                  </div>

                  <div className="metric-grid mb-6">
                    <StatTile
                      label="Non-Empty (∅ ∈ I)"
                      value={matroidResult.axiom_non_empty ? 'PASS' : 'FAIL'}
                      tone={matroidResult.axiom_non_empty ? 'success' : 'danger'}
                    />
                    <StatTile
                      label="Hereditary"
                      value={matroidResult.axiom_hereditary ? 'PASS' : 'FAIL'}
                      tone={matroidResult.axiom_hereditary ? 'success' : 'danger'}
                    />
                    <StatTile
                      label="Exchange Axiom"
                      value={matroidResult.axiom_exchange ? 'PASS' : 'FAIL'}
                      tone={matroidResult.axiom_exchange ? 'success' : 'danger'}
                    />
                    <StatTile
                      label="Independent Sets"
                      value={matroidResult.independent_set_count}
                      tone="primary"
                    />
                  </div>

                  {matroidResult.verdict === 'NOT_MATROID' && (
                    <>
                      <Card className="mb-6">
                        <CardHeader><h3>Constructive Witness Weighting (k+2 on A, k+1 on B \ A)</h3></CardHeader>
                        <DataTable ariaLabel="Constructive witness weighting">
                          <thead>
                            <tr>
                              <th>Element</th>
                              <th>Membership</th>
                              <th>Constructed Weight</th>
                              <th>Greedy Picked</th>
                              <th>Brute-Force Picked</th>
                            </tr>
                          </thead>
                          <tbody>
                            {matroidResult.labels.map((lbl, idx) => {
                              const inA = matroidResult.violating_pair.a.includes(idx);
                              const inB = matroidResult.violating_pair.b.includes(idx);
                              return (
                                <tr key={idx}>
                                  <td className="mono font-semibold">{lbl}</td>
                                  <td>
                                    {inA && <Badge variant="warn">A</Badge>}{' '}
                                    {inB && <Badge variant="success">B</Badge>}
                                    {!inA && !inB && <span className="text-tertiary">—</span>}
                                  </td>
                                  <td className="mono font-bold">{matroidResult.witness_weights[idx]}</td>
                                  <td>{matroidResult.greedy_result.selected.includes(idx) ? '✓' : '—'}</td>
                                  <td>{matroidResult.optimal_result.selected.includes(idx) ? '✓' : '—'}</td>
                                </tr>
                              );
                            })}
                          </tbody>
                        </DataTable>
                      </Card>

                      <ReplayPlayer
                        steps={matroidSteps}
                        divergenceStepIndex={0}
                        criticalGreedyAction={`Greedy locks in A={${matroidResult.violating_pair.a.map(i => matroidResult.labels[i]).join(', ')}} (weight k+2)`}
                        optimalAlternativeAction={`Brute force selects B={${matroidResult.violating_pair.b.map(i => matroidResult.labels[i]).join(', ')}}`}
                        causalConsequence={`No element in B \\ A can augment A, stranding greedy at ${matroidResult.greedy_result.value} < ${matroidResult.optimal_result.value}.`}
                        greedyValue={matroidResult.greedy_result.value}
                        optimalValue={matroidResult.optimal_result.value}
                        absoluteGap={matroidResult.optimal_result.value - matroidResult.greedy_result.value}
                        greedyItemsSelected={matroidResult.greedy_result.selected.map(i => matroidResult.labels[i])}
                        oracleItemsSelected={matroidResult.optimal_result.selected.map(i => matroidResult.labels[i])}
                      />
                    </>
                  )}

                  {matroidResult.verdict === 'MATROID' && matroidResult.random_weight_trials.length > 0 && (
                    <Card>
                      <CardHeader><h3>Seeded Random-Weight Cross-Check Sample</h3></CardHeader>
                      <DataTable ariaLabel="Matroid weight trials">
                        <thead>
                          <tr>
                            <th>Trial</th>
                            <th>Random Weights</th>
                            <th>Greedy Value</th>
                            <th>Brute Force Value</th>
                            <th>Match</th>
                          </tr>
                        </thead>
                        <tbody>
                          {matroidResult.random_weight_trials.slice(0, 8).map(t => (
                            <tr key={t.trial_index}>
                              <td className="mono">#{t.trial_index + 1}</td>
                              <td className="mono text-xs">[{t.weights.join(', ')}]</td>
                              <td className="mono">{t.greedy_value}</td>
                              <td className="mono">{t.optimal_value}</td>
                              <td><Badge variant="success">{t.matched ? 'EXACT' : 'DIFF'}</Badge></td>
                            </tr>
                          ))}
                        </tbody>
                      </DataTable>
                    </Card>
                  )}

                  <div className="mt-4">
                    <CodeBlock label="Matroid Certificate JSON" code={JSON.stringify(matroidResult, null, 2)} />
                  </div>
                </div>
              )}
            </div>
          )}
        </div>
      </div>
    </main>
  );
}
