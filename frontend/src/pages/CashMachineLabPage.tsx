import { useEffect, useMemo, useState } from 'react';
import { cashMachineApi, getErrorMessage } from '../api';
import { ReplayPlayer } from '../components/ReplayPlayer';
import {
  Badge,
  Breadcrumb,
  Card,
  CardBody,
  CardHeader,
  CodeBlock,
  DataTable,
  ErrorState,
  SkeletonBlock,
  StatTile,
  Tabs,
} from '../components/Shared';
import type {
  AtmAmountOutcome,
  AtmAuditResponse,
  AtmMonteCarloPoint,
  CurrencyAuditEntry,
  CurrencyAuditResponse,
  CurrencyRepairResponse,
  EngineTraceStep,
} from '../types';

type LabTab = 'currencies' | 'atm';

interface CassetteRow {
  denomination: number;
  count: number;
}

const DEFAULT_CASSETTES: CassetteRow[] = [
  { denomination: 500, count: 1 },
  { denomination: 200, count: 3 },
  { denomination: 100, count: 0 },
];

const STRESS_CASSETTES: CassetteRow[] = [
  { denomination: 500, count: 3 },
  { denomination: 200, count: 6 },
  { denomination: 100, count: 2 },
];

function formatBreakdown(denominations: number[], breakdown: number[]): string {
  const parts: string[] = [];
  for (let i = 0; i < denominations.length; i += 1) {
    const qty = breakdown[i] ?? 0;
    if (qty > 0) {
      parts.push(`${qty}×${denominations[i]}`);
    }
  }
  return parts.length > 0 ? parts.join(' + ') : '—';
}

function buildAtmReplaySteps(
  denominations: number[],
  counts: number[],
  outcome: AtmAmountOutcome
): EngineTraceStep[] {
  const steps: EngineTraceStep[] = [];
  let rem = outcome.amount;
  let notesUsed = 0;

  for (let i = 0; i < denominations.length; i += 1) {
    const denom = denominations[i];
    const take = outcome.greedy_breakdown[i] ?? 0;
    const stock = counts[i] ?? 0;
    if (take > 0) {
      const before = rem;
      rem -= take * denom;
      notesUsed += take;
      steps.push({
        step_index: steps.length,
        action_description: `Greedy dispenses ${take} × ${denom} (stock ${stock})`,
        heuristic_rule: 'Take as many largest notes as remaining stock & target allow',
        state_before: `Remaining amount: ${before}`,
        state_after: `Remaining amount: ${rem}`,
        cumulative_objective: notesUsed,
      });
    } else if (denom <= rem && stock === 0) {
      steps.push({
        step_index: steps.length,
        action_description: `Cassette ${denom} empty (0 notes left) while remaining = ${rem}`,
        heuristic_rule: 'Skip exhausted cassette; earlier large-note pick created an unpayable residue',
        state_before: `Remaining amount: ${rem}`,
        state_after: `Stuck with remaining ${rem}`,
        cumulative_objective: notesUsed,
      });
    }
  }

  if (!outcome.greedy_feasible) {
    steps.push({
      step_index: steps.length,
      action_description: `Greedy terminates INFEASIBLE (unpayable remainder ${rem})`,
      heuristic_rule: 'No smaller notes remain to settle residue',
      state_before: `Remaining: ${rem}`,
      state_after: 'Transaction declined by greedy dispenser',
      cumulative_objective: notesUsed,
    });
  } else if (outcome.outcome === 'EXTRA_NOTES') {
    steps.push({
      step_index: steps.length,
      action_description: `Greedy finishes with ${outcome.greedy_notes} notes (optimal requires ${outcome.optimal_notes})`,
      heuristic_rule: 'Greedy paid extra small notes after exhausting larger alternatives',
      state_before: `Notes used: ${outcome.greedy_notes}`,
      state_after: `Optimal: ${formatBreakdown(denominations, outcome.optimal_breakdown)}`,
      cumulative_objective: outcome.greedy_notes,
    });
  }
  return steps;
}

function MonteCarloSvgChart({
  points,
  seed,
  trials,
}: {
  points: AtmMonteCarloPoint[];
  seed: number;
  trials: number;
}) {
  if (points.length === 0) {
    return (
      <p className="text-secondary text-sm">
        Set MC Trials &gt; 0 and run an audit to plot depletion failure probability across amounts.
      </p>
    );
  }

  const width = 680;
  const height = 240;
  const padL = 52;
  const padR = 20;
  const padT = 20;
  const padB = 42;
  const plotW = width - padL - padR;
  const plotH = height - padT - padB;
  const barW = Math.max(8, Math.min(34, Math.floor((plotW / points.length) * 0.65)));

  return (
    <div>
      <svg
        viewBox={`0 0 ${width} ${height}`}
        width="100%"
        role="img"
        aria-label="Monte Carlo greedy failure rate across withdrawal amounts"
      >
        {/* Y-axis gridlines */}
        {[0, 0.25, 0.5, 0.75, 1.0].map(frac => {
          const y = padT + plotH * (1 - frac);
          return (
            <g key={frac}>
              <line
                x1={padL}
                y1={y}
                x2={width - padR}
                y2={y}
                stroke="var(--color-border)"
                strokeDasharray="3 3"
              />
              <text
                x={padL - 8}
                y={y + 4}
                textAnchor="end"
                fontSize="11"
                fill="currentColor"
                fontFamily="var(--font-mono)"
              >
                {Math.round(frac * 100)}%
              </text>
            </g>
          );
        })}

        {/* Bars */}
        {points.map((pt, idx) => {
          const xCenter = padL + ((idx + 0.5) / points.length) * plotW;
          const x = xCenter - barW / 2;
          const rate = Math.max(0, Math.min(1, pt.greedy_failure_rate));
          const barH = Math.round(rate * plotH);
          const y = padT + plotH - barH;
          const labelStep = points.length > 10 ? 2 : 1;
          return (
            <g key={pt.amount}>
              <rect
                x={x}
                y={y}
                width={barW}
                height={Math.max(2, barH)}
                rx="3"
                fill={rate > 0 ? 'var(--color-warn)' : 'var(--color-success)'}
              >
                <title>
                  {`Amount ${pt.amount}: ${pt.greedy_failures}/${pt.optimal_feasible_trials} failures (${(
                    rate * 100
                  ).toFixed(1)}%)`}
                </title>
              </rect>
              {idx % labelStep === 0 && (
                <text
                  x={xCenter}
                  y={height - 14}
                  textAnchor="middle"
                  fontSize="10.5"
                  fill="currentColor"
                  fontFamily="var(--font-mono)"
                >
                  {pt.amount}
                </text>
              )}
            </g>
          );
        })}

        <line
          x1={padL}
          y1={padT + plotH}
          x2={width - padR}
          y2={padT + plotH}
          stroke="currentColor"
          strokeOpacity="0.4"
        />
      </svg>
      <p className="text-xs text-tertiary mt-2">
        Seeded customer-depletion Monte Carlo (seed={seed}, trials={trials}): fraction of feasible post-depletion
        states where greedy dispensing fails or uses more notes than exact binary-split DP.
      </p>
    </div>
  );
}

export function CashMachineLabPage() {
  const [tab, setTab] = useState<LabTab>('currencies');

  // Currency audit state
  const [currencyData, setCurrencyData] = useState<CurrencyAuditResponse | null>(null);
  const [currencyLoading, setCurrencyLoading] = useState(true);
  const [currencyError, setCurrencyError] = useState('');

  // Repair state
  const [repairInput, setRepairInput] = useState('1, 3, 4');
  const [repairLoading, setRepairLoading] = useState(false);
  const [repairError, setRepairError] = useState('');
  const [repairResult, setRepairResult] = useState<CurrencyRepairResponse | null>(null);

  // ATM audit state
  const [cassettes, setCassettes] = useState<CassetteRow[]>(DEFAULT_CASSETTES);
  const [minAmount, setMinAmount] = useState(600);
  const [maxAmount, setMaxAmount] = useState(600);
  const [step, setStep] = useState(100);
  const [seed, setSeed] = useState(42);
  const [mcTrials, setMcTrials] = useState(30);
  const [atmLoading, setAtmLoading] = useState(false);
  const [atmError, setAtmError] = useState('');
  const [atmResult, setAtmResult] = useState<AtmAuditResponse | null>(null);

  const reloadCurrencies = () => {
    setCurrencyLoading(true);
    setCurrencyError('');
    cashMachineApi
      .auditCurrencies()
      .then(res => setCurrencyData(res))
      .catch(e => setCurrencyError(getErrorMessage(e)))
      .finally(() => setCurrencyLoading(false));
  };

  useEffect(() => {
    let cancelled = false;
    cashMachineApi
      .auditCurrencies()
      .then(res => {
        if (!cancelled) {
          setCurrencyData(res);
          setCurrencyLoading(false);
        }
      })
      .catch(e => {
        if (!cancelled) {
          setCurrencyError(getErrorMessage(e));
          setCurrencyLoading(false);
        }
      });
    return () => {
      cancelled = true;
    };
  }, []);

  const handleRepair = async (denomsToRepair?: number[]) => {
    setRepairError('');
    let parsed: number[];
    if (denomsToRepair) {
      parsed = denomsToRepair;
      setRepairInput(denomsToRepair.join(', '));
    } else {
      parsed = repairInput
        .split(/[\s,]+/)
        .map(s => s.trim())
        .filter(Boolean)
        .map(Number);
      if (parsed.length < 2 || parsed.some(n => !Number.isInteger(n) || n <= 0)) {
        setRepairError('Enter at least 2 positive integers (up to 50000).');
        return;
      }
    }

    setRepairLoading(true);
    try {
      const res = await cashMachineApi.repairCurrency(parsed);
      setRepairResult(res);
    } catch (e) {
      setRepairError(getErrorMessage(e));
    } finally {
      setRepairLoading(false);
    }
  };

  const handleRunAtm = async (overrideCassettes?: CassetteRow[], opts?: { min?: number; max?: number; step?: number }) => {
    const activeRows = overrideCassettes ?? cassettes;
    const activeMin = opts?.min ?? minAmount;
    const activeMax = opts?.max ?? maxAmount;
    const activeStep = opts?.step ?? step;

    setAtmError('');
    if (activeRows.length === 0) {
      setAtmError('Configure at least one ATM cassette.');
      return;
    }

    setAtmLoading(true);
    try {
      const res = await cashMachineApi.auditAtm({
        denominations: activeRows.map(c => c.denomination),
        counts: activeRows.map(c => c.count),
        minAmount: activeMin,
        maxAmount: activeMax,
        step: activeStep,
        seed,
        mcTrials,
      });
      setAtmResult(res);
    } catch (e) {
      setAtmError(getErrorMessage(e));
    } finally {
      setAtmLoading(false);
    }
  };

  const loadClassicFailurePreset = () => {
    setCassettes(DEFAULT_CASSETTES);
    setMinAmount(600);
    setMaxAmount(600);
    setStep(100);
    void handleRunAtm(DEFAULT_CASSETTES, { min: 600, max: 600, step: 100 });
  };

  const loadStressPreset = () => {
    setCassettes(STRESS_CASSETTES);
    setMinAmount(100);
    setMaxAmount(1500);
    setStep(100);
    void handleRunAtm(STRESS_CASSETTES, { min: 100, max: 1500, step: 100 });
  };

  const currencies: CurrencyAuditEntry[] = currencyData?.currencies ?? [];
  const canonicalCount = currencies.filter(c => c.verdict === 'CANONICAL').length;
  const nonCanonicalCount = currencies.filter(c => c.verdict === 'NON_CANONICAL').length;
  const maxExtraObserved = currencies.reduce((acc, c) => Math.max(acc, c.max_extra_coins ?? 0), 0);
  const pendingVerificationCount = currencies.filter(c => c.needs_verification).length;

  const witnessOutcome = useMemo(() => {
    if (!atmResult) return null;
    return (
      atmResult.outcomes.find(o => o.outcome === 'GREEDY_FAILS_OPTIMAL_EXISTS') ??
      atmResult.outcomes.find(o => o.outcome === 'EXTRA_NOTES') ??
      null
    );
  }, [atmResult]);

  const witnessSteps = useMemo(() => {
    if (!atmResult || !witnessOutcome) return [];
    return buildAtmReplaySteps(atmResult.denominations, atmResult.counts, witnessOutcome);
  }, [atmResult, witnessOutcome]);

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb
          items={[
            { label: 'Overview', to: '/' },
            { label: 'Cash Machine & Currency Lab' },
          ]}
        />

        <div className="page-header mb-6">
          <div>
            <span className="badge badge-warn mb-2">Real-World System Audits</span>
            <h1>Cash Machine &amp; Currency System Lab</h1>
            <p className="text-secondary mt-1">
              Certify historical and modern currency coin/note systems via Kozen-Zaks bounds, synthesize minimal
              canonical repairs, and simulate bounded ATM cassette depletion via exact binary-split DP.
            </p>
          </div>
        </div>

        <Tabs
          ariaLabel="Cash Machine Lab sections"
          activeTab={tab}
          onChange={setTab}
          tabs={[
            { id: 'currencies', label: 'World Currency Audit & Repair' },
            { id: 'atm', label: 'Bounded ATM Cassette Simulator' },
          ]}
        />

        {tab === 'currencies' && (
          <div className="mt-5 flex flex-col gap-5">
            {currencyError ? (
              <ErrorState
                title="Currency catalog audit failed"
                message={currencyError}
                onRetry={reloadCurrencies}
              />
            ) : currencyLoading ? (
              <Card>
                <CardBody>
                  <SkeletonBlock height={24} width="45%" />
                  <div style={{ height: 12 }} />
                  <SkeletonBlock height={160} />
                </CardBody>
              </Card>
            ) : (
              <>
                <div className="metric-grid">
                  <StatTile
                    label="Systems Audited"
                    value={currencies.length}
                    tone="primary"
                    note="Loaded from data/currencies.json"
                  />
                  <StatTile
                    label="Canonical Systems"
                    value={canonicalCount}
                    tone="success"
                    note="Zero extra coins proven"
                  />
                  <StatTile
                    label="Non-Canonical"
                    value={nonCanonicalCount}
                    tone={nonCanonicalCount > 0 ? 'warn' : 'success'}
                    note="Exact counterexamples found"
                  />
                  <StatTile
                    label="Max Extra Coins"
                    value={maxExtraObserved}
                    tone={maxExtraObserved > 0 ? 'warn' : 'success'}
                    note="Across audited stat windows"
                  />
                </div>

                <Card>
                  <CardHeader>
                    <h2>Currency Catalog Audit (Kozen-Zaks + Extra-Coin DP)</h2>
                    {currencies.length === 0 ? (
                      <Badge variant="neutral">Awaiting audit</Badge>
                    ) : pendingVerificationCount === 0 ? (
                      <Badge variant="success">Verified against central banks</Badge>
                    ) : (
                      <Badge variant="warn">{pendingVerificationCount} pending verification</Badge>
                    )}
                  </CardHeader>
                  <CardBody>
                    <p className="text-secondary text-sm mb-4">
                      {currencyData?.verification_notice}
                    </p>
                    <DataTable ariaLabel="Audited currency systems">
                      <thead>
                        <tr>
                          <th>Currency</th>
                          <th>Denominations</th>
                          <th>Verdict</th>
                          <th>Counterexample</th>
                          <th>Avg / Max Extra</th>
                          <th>Action</th>
                        </tr>
                      </thead>
                      <tbody>
                        {currencies.map(cur => (
                          <tr key={cur.code}>
                            <td>
                              <div className="font-semibold">
                                {cur.code} — {cur.name}
                              </div>
                              <div className="text-xs text-tertiary mt-1">
                                {cur.source}{' '}
                                <span
                                  className={`badge ${cur.needs_verification ? 'badge-neutral' : 'badge-success'}`}
                                >
                                  {cur.needs_verification
                                    ? 'needs_verification: true'
                                    : `verified (${cur.verification_date ?? 'checked'})`}
                                </span>
                                {cur.reference_url && cur.reference_url.startsWith('https://') && (
                                  <>
                                    {' '}
                                    <a
                                      href={cur.reference_url}
                                      target="_blank"
                                      rel="noreferrer"
                                      className="underline"
                                    >
                                      Source
                                    </a>
                                  </>
                                )}
                              </div>
                              {cur.exclusions && (
                                <div className="text-xs text-tertiary mt-1">{cur.exclusions}</div>
                              )}
                            </td>
                            <td className="mono text-xs">{cur.denominations.join(', ')}</td>
                            <td>
                              <Badge variant={cur.verdict === 'CANONICAL' ? 'success' : 'danger'}>
                                {cur.verdict}
                              </Badge>
                            </td>
                            <td className="mono text-xs">
                              {cur.smallest_counterexample != null ? (
                                <span>
                                  {cur.smallest_counterexample} ({cur.greedy_count} vs {cur.optimal_count})
                                </span>
                              ) : (
                                '—'
                              )}
                            </td>
                            <td className="mono text-xs">
                              {cur.average_extra_coins.toFixed(3)} / {cur.max_extra_coins}
                            </td>
                            <td>
                              <button
                                type="button"
                                className="btn btn-secondary btn-sm"
                                onClick={() => void handleRepair(cur.denominations)}
                              >
                                {cur.verdict === 'CANONICAL' ? 'Verify Repair' : 'Repair System'}
                              </button>
                            </td>
                          </tr>
                        ))}
                      </tbody>
                    </DataTable>
                  </CardBody>
                </Card>

                <Card>
                  <CardHeader>
                    <h2>Coin System Repair Engine</h2>
                    <Badge variant="primary">Single-Denomination Search</Badge>
                  </CardHeader>
                  <CardBody>
                    <div className="flex gap-3 items-end flex-wrap">
                      <div style={{ flex: '1 1 280px' }}>
                        <label htmlFor="repair-denoms-input" className="form-label">
                          Denominations (comma-separated, include 1)
                        </label>
                        <input
                          id="repair-denoms-input"
                          className="form-input mono"
                          value={repairInput}
                          onChange={e => setRepairInput(e.target.value)}
                          placeholder="1, 3, 4"
                        />
                      </div>
                      <button
                        type="button"
                        className="btn btn-primary"
                        onClick={() => void handleRepair()}
                        disabled={repairLoading}
                      >
                        {repairLoading ? 'Searching Repair...' : 'Find Canonical Repair'}
                      </button>
                    </div>

                    {repairError && (
                      <div className="alert alert-error mt-3" role="alert">
                        {repairError}
                      </div>
                    )}

                    {repairResult && (
                      <div className="mt-4">
                        <div className="metric-grid mb-3">
                          <StatTile
                            label="Repair Status"
                            value={repairResult.status}
                            tone={repairResult.status === 'NO_SINGLE_REPAIR_IN_RANGE' ? 'warn' : 'success'}
                          />
                          <StatTile
                            label="Added Denomination"
                            value={repairResult.added_denomination ?? 'None needed'}
                            tone="primary"
                          />
                          <StatTile
                            label="Candidates Tested"
                            value={repairResult.candidates_tested}
                          />
                        </div>
                        <CodeBlock
                          label="Repaired Denominations"
                          code={JSON.stringify(
                            {
                              original: repairResult.original_denominations,
                              added: repairResult.added_denomination,
                              repaired: repairResult.repaired_denominations,
                            },
                            null,
                            2
                          )}
                        />
                      </div>
                    )}
                  </CardBody>
                </Card>
              </>
            )}
          </div>
        )}

        {tab === 'atm' && (
          <div className="mt-5 flex flex-col gap-5">
            <Card>
              <CardHeader>
                <h2>ATM Cassette Stock &amp; Audit Configuration</h2>
                <div className="flex gap-2 flex-wrap">
                  <button
                    type="button"
                    className="btn btn-warn btn-sm"
                    onClick={loadClassicFailurePreset}
                  >
                    Preset: 500×1, 200×3, 100×0 @ 600
                  </button>
                  <button
                    type="button"
                    className="btn btn-secondary btn-sm"
                    onClick={loadStressPreset}
                  >
                    Preset: Depleted 500/200/100 Grid
                  </button>
                </div>
              </CardHeader>
              <CardBody>
                <div className="flex flex-col gap-3 mb-4">
                  {cassettes.map((row, idx) => (
                    <div key={idx} className="flex gap-3 items-end flex-wrap">
                      <div style={{ width: 160 }}>
                        <label htmlFor={`cassette-denom-${idx}`} className="form-label">
                          Cassette {idx + 1} Value
                        </label>
                        <input
                          id={`cassette-denom-${idx}`}
                          type="number"
                          className="form-input mono"
                          value={row.denomination}
                          onChange={e => {
                            const val = Number(e.target.value);
                            setCassettes(prev =>
                              prev.map((r, i) => (i === idx ? { ...r, denomination: val } : r))
                            );
                          }}
                        />
                      </div>
                      <div style={{ width: 140 }}>
                        <label htmlFor={`cassette-count-${idx}`} className="form-label">
                          Note Count
                        </label>
                        <input
                          id={`cassette-count-${idx}`}
                          type="number"
                          min={0}
                          max={200}
                          className="form-input mono"
                          value={row.count}
                          onChange={e => {
                            const val = Number(e.target.value);
                            setCassettes(prev =>
                              prev.map((r, i) => (i === idx ? { ...r, count: val } : r))
                            );
                          }}
                        />
                      </div>
                      {cassettes.length > 1 && (
                        <button
                          type="button"
                          className="btn btn-ghost btn-sm"
                          onClick={() => setCassettes(prev => prev.filter((_, i) => i !== idx))}
                        >
                          Remove
                        </button>
                      )}
                    </div>
                  ))}

                  {cassettes.length < 12 && (
                    <div>
                      <button
                        type="button"
                        className="btn btn-secondary btn-sm"
                        onClick={() =>
                          setCassettes(prev => [...prev, { denomination: 50, count: 5 }])
                        }
                      >
                        + Add Cassette
                      </button>
                    </div>
                  )}
                </div>

                <div className="metric-grid mb-4">
                  <div>
                    <label htmlFor="atm-min" className="form-label">Min Amount</label>
                    <input
                      id="atm-min"
                      type="number"
                      className="form-input mono"
                      value={minAmount}
                      onChange={e => setMinAmount(Number(e.target.value))}
                    />
                  </div>
                  <div>
                    <label htmlFor="atm-max" className="form-label">Max Amount</label>
                    <input
                      id="atm-max"
                      type="number"
                      className="form-input mono"
                      value={maxAmount}
                      onChange={e => setMaxAmount(Number(e.target.value))}
                    />
                  </div>
                  <div>
                    <label htmlFor="atm-step" className="form-label">Step</label>
                    <input
                      id="atm-step"
                      type="number"
                      className="form-input mono"
                      value={step}
                      onChange={e => setStep(Number(e.target.value))}
                    />
                  </div>
                  <div>
                    <label htmlFor="atm-seed" className="form-label">MC Seed / Trials</label>
                    <div className="flex gap-2">
                      <input
                        id="atm-seed"
                        type="number"
                        className="form-input mono"
                        value={seed}
                        onChange={e => setSeed(Number(e.target.value))}
                      />
                      <input
                        aria-label="Monte Carlo trials"
                        type="number"
                        min={0}
                        max={200}
                        className="form-input mono"
                        value={mcTrials}
                        onChange={e => setMcTrials(Number(e.target.value))}
                      />
                    </div>
                  </div>
                </div>

                <button
                  type="button"
                  className="btn btn-primary"
                  onClick={() => void handleRunAtm()}
                  disabled={atmLoading}
                >
                  {atmLoading ? 'Auditing ATM Stock...' : 'Run Bounded ATM Audit'}
                </button>

                {atmError && (
                  <div className="alert alert-error mt-3" role="alert">
                    {atmError}
                  </div>
                )}
              </CardBody>
            </Card>

            {atmResult && (
              <>
                <div className="metric-grid">
                  <StatTile
                    label="Greedy Fails (Optimal Exists)"
                    value={atmResult.greedy_fail_optimal_ok_count}
                    tone={atmResult.greedy_fail_optimal_ok_count > 0 ? 'warn' : 'success'}
                    note="Customer wrongly declined"
                  />
                  <StatTile
                    label="Extra-Note Suboptimalities"
                    value={atmResult.extra_note_count}
                    tone={atmResult.extra_note_count > 0 ? 'warn' : 'success'}
                    note="Greedy wastes cassette notes"
                  />
                  <StatTile
                    label="Total Extra Notes"
                    value={atmResult.total_extra_notes}
                  />
                  <StatTile
                    label="MC Seed & Trials"
                    value={`${atmResult.seed} / ${atmResult.mc_trials}`}
                    tone="primary"
                    note="Deterministic MT19937"
                  />
                </div>

                {witnessOutcome && witnessSteps.length > 0 && (
                  <Card>
                    <CardHeader>
                      <h2>Worked Cash-Machine Failure Replay (Amount {witnessOutcome.amount})</h2>
                      <Badge variant="danger">{witnessOutcome.outcome}</Badge>
                    </CardHeader>
                    <CardBody>
                      <ReplayPlayer
                        steps={witnessSteps}
                        divergenceStepIndex={0}
                        criticalGreedyAction={formatBreakdown(
                          atmResult.denominations,
                          witnessOutcome.greedy_breakdown
                        )}
                        optimalAlternativeAction={formatBreakdown(
                          atmResult.denominations,
                          witnessOutcome.optimal_breakdown
                        )}
                        causalConsequence={
                          !witnessOutcome.greedy_feasible
                            ? `Greedy failed with remaining unpayable balance whereas exact DP dispenses ${formatBreakdown(
                                atmResult.denominations,
                                witnessOutcome.optimal_breakdown
                              )}`
                            : `Greedy dispensed ${witnessOutcome.greedy_notes} notes vs exact DP ${witnessOutcome.optimal_notes} notes`
                        }
                        greedyValue={witnessOutcome.greedy_feasible ? witnessOutcome.greedy_notes : null}
                        optimalValue={witnessOutcome.optimal_notes}
                        greedyDescription={`Greedy (${formatBreakdown(
                          atmResult.denominations,
                          witnessOutcome.greedy_breakdown
                        )})`}
                        oracleDescription={`Exact Bounded DP (${formatBreakdown(
                          atmResult.denominations,
                          witnessOutcome.optimal_breakdown
                        )})`}
                      />
                    </CardBody>
                  </Card>
                )}

                <div className="solution-grid">
                  <Card>
                    <CardHeader>
                      <h2>Monte Carlo Depletion Failure Rate (SVG)</h2>
                    </CardHeader>
                    <CardBody>
                      <MonteCarloSvgChart
                        points={atmResult.monte_carlo}
                        seed={atmResult.seed}
                        trials={atmResult.mc_trials}
                      />
                    </CardBody>
                  </Card>

                  <Card>
                    <CardHeader>
                      <h2>Withdrawal Grid Outcomes</h2>
                    </CardHeader>
                    <CardBody>
                      <DataTable ariaLabel="ATM withdrawal outcomes">
                        <thead>
                          <tr>
                            <th>Amount</th>
                            <th>Outcome</th>
                            <th>Greedy</th>
                            <th>Optimal DP</th>
                          </tr>
                        </thead>
                        <tbody>
                          {atmResult.outcomes.map(o => (
                            <tr key={o.amount}>
                              <td className="mono">{o.amount}</td>
                              <td>
                                <Badge
                                  variant={
                                    o.outcome === 'OK'
                                      ? 'success'
                                      : o.outcome === 'BOTH_INFEASIBLE'
                                        ? 'neutral'
                                        : 'danger'
                                  }
                                >
                                  {o.outcome}
                                </Badge>
                              </td>
                              <td className="mono text-xs">
                                {o.greedy_feasible
                                  ? `${o.greedy_notes} (${formatBreakdown(
                                      atmResult.denominations,
                                      o.greedy_breakdown
                                    )})`
                                  : 'INFEASIBLE'}
                              </td>
                              <td className="mono text-xs">
                                {o.optimal_feasible
                                  ? `${o.optimal_notes} (${formatBreakdown(
                                      atmResult.denominations,
                                      o.optimal_breakdown
                                    )})`
                                  : 'INFEASIBLE'}
                              </td>
                            </tr>
                          ))}
                        </tbody>
                      </DataTable>
                    </CardBody>
                  </Card>
                </div>
              </>
            )}
          </div>
        )}
      </div>
    </main>
  );
}
