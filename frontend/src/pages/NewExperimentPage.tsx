import { useState, useEffect, useCallback, useMemo } from 'react';
import { useNavigate, useSearchParams } from 'react-router-dom';
import { experimentsApi, problemsApi, getErrorMessage } from '../api';
import type {
  ProblemMetadata,
  ProblemType,
  SearchMode,
  SearchStrategy,
  CreateExperimentRequest,
} from '../types';
import { SEARCH_MODE_INFO, SEARCH_STRATEGY_INFO } from '../types';
import {
  Breadcrumb,
  Card,
  CardBody,
  CardFooter,
  CardHeader,
  CodeBlock,
  DataTable,
  ErrorState,
  LoadingPage,
  StatTile,
} from '../components/Shared';
import { useToast } from '../contexts/ToastContext';
import { formatNumber } from '../utils/format';

type Step = 1 | 2 | 3 | 4;

function defaultSearchSpace(problemType: ProblemType): Record<string, { min: number; max: number }> {
  switch (problemType) {
    case 'coin_change':
      return {
        denomination_count: { min: 3, max: 3 },
        denomination_range: { min: 1, max: 10 },
        target_range: { min: 1, max: 20 },
      };
    case 'knapsack_01':
    case 'fractional_knapsack':
      return {
        item_count: { min: 2, max: 5 },
        weight_range: { min: 1, max: 20 },
        value_range: { min: 1, max: 50 },
        capacity_range: { min: 10, max: 50 },
      };
    case 'activity_selection':
      return {
        activity_count: { min: 3, max: 6 },
        time_range: { min: 0, max: 20 },
        duration_range: { min: 1, max: 10 },
      };
    case 'huffman_coding':
      return {
        symbol_count: { min: 4, max: 8 },
        frequency_range: { min: 1, max: 100 },
      };
    case 'set_cover':
      return {
        universe_size: { min: 5, max: 7 },
        subset_count: { min: 3, max: 5 },
        subset_size_range: { min: 2, max: 4 },
      };
    case 'bin_packing':
      return {
        item_count: { min: 5, max: 7 },
        size_range: { min: 2, max: 6 },
        capacity_range: { min: 9, max: 11 },
      };
    default:
      return {};
  }
}

function getSpaceFields(problemType: ProblemType): Array<{ key: string; label: string; hint: string }> {
  switch (problemType) {
    case 'coin_change':
      return [
        { key: 'denomination_count', label: 'Denomination Count (K)', hint: 'Number of coin types in each candidate' },
        { key: 'denomination_range', label: 'Denomination Value Range', hint: 'Possible coin values (base coin 1 included)' },
        { key: 'target_range', label: 'Target Value (T)', hint: 'Target amount to make change for' },
      ];
    case 'knapsack_01':
    case 'fractional_knapsack':
      return [
        { key: 'item_count', label: 'Item Count (N)', hint: 'Number of items per instance' },
        { key: 'weight_range', label: 'Item Weight Range (w)', hint: 'Weights per item' },
        { key: 'value_range', label: 'Item Value Range (v)', hint: 'Values per item' },
        { key: 'capacity_range', label: 'Knapsack Capacity (W)', hint: 'Weight limit of the knapsack' },
      ];
    case 'activity_selection':
      return [
        { key: 'activity_count', label: 'Activity Count (N)', hint: 'Activities in each candidate' },
        { key: 'time_range', label: 'Earliest Start Time Range', hint: 'Coordinate range for start times (min >= 0)' },
        { key: 'duration_range', label: 'Activity Duration Range', hint: 'Interval length bounds' },
      ];
    case 'huffman_coding':
      return [
        { key: 'symbol_count', label: 'Symbol Count', hint: 'Number of distinct symbols per candidate (exact subset DP <= 14)' },
        { key: 'frequency_range', label: 'Frequency Range', hint: 'Symbol weights/frequencies' },
      ];
    case 'set_cover':
      return [
        { key: 'universe_size', label: 'Universe Size |U|', hint: 'Elements 0..U-1 (exact bitmask BFS <= 20)' },
        { key: 'subset_count', label: 'Subset Count (M)', hint: 'Number of subsets per candidate (2..16)' },
        { key: 'subset_size_range', label: 'Subset Cardinality Range', hint: 'Elements per subset (1..U)' },
      ];
    case 'bin_packing':
      return [
        { key: 'item_count', label: 'Item Count (N)', hint: 'Number of items per instance (exact subset DP <= 16)' },
        { key: 'size_range', label: 'Item Size Range', hint: 'Item weights (<= bin capacity)' },
        { key: 'capacity_range', label: 'Bin Capacity Range (C)', hint: 'Uniform bin capacity' },
      ];
    default:
      return [];
  }
}

const VALID_PROBLEM_TYPES: ReadonlySet<string> = new Set([
  'coin_change',
  'knapsack_01',
  'activity_selection',
  'fractional_knapsack',
  'huffman_coding',
  'set_cover',
  'bin_packing',
]);

export function NewExperimentPage() {
  const navigate = useNavigate();
  const [searchParams] = useSearchParams();
  const { pushToast } = useToast();

  const urlProblem = searchParams.get('problem');
  const initialProblem: ProblemType =
    urlProblem && VALID_PROBLEM_TYPES.has(urlProblem) ? (urlProblem as ProblemType) : 'coin_change';
  const urlStrategy = searchParams.get('strategy');

  const [step, setStep] = useState<Step>(1);
  const [problems, setProblems] = useState<ProblemMetadata[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState('');

  const [problemType, setProblemType] = useState<ProblemType>(initialProblem);
  const [strategyId, setStrategyId] = useState(urlStrategy || 'largest_denomination_first');
  const [oracleId, setOracleId] = useState('dp_exact');
  const [searchSpace, setSearchSpace] = useState<Record<string, { min: number; max: number }>>(
    defaultSearchSpace(initialProblem)
  );

  const [mode, setMode] = useState<SearchMode>('ANY');
  const [strategy, setStrategy] = useState<SearchStrategy>('EXHAUSTIVE');
  const [maxCandidates, setMaxCandidates] = useState(1000);
  const [maxTimeMs, setMaxTimeMs] = useState(5000);
  const [randomSeed, setRandomSeed] = useState(42);

  const [name, setName] = useState('');
  const [description, setDescription] = useState('');
  const [isSubmitting, setIsSubmitting] = useState(false);
  const [submitError, setSubmitError] = useState('');

  const loadProblems = () => {
    setLoading(true);
    setError('');
    problemsApi.list()
      .then(setProblems)
      .catch(e => setError(getErrorMessage(e)))
      .finally(() => setLoading(false));
  };

  useEffect(() => {
    let active = true;
    const targetProblem: ProblemType =
      urlProblem && VALID_PROBLEM_TYPES.has(urlProblem) ? (urlProblem as ProblemType) : 'coin_change';
    problemsApi.list()
      .then(data => {
        if (!active) return;
        setProblems(data);
        const match = data.find(p => p.id === targetProblem);
        if (match) {
          const matchedStrat = match.strategies.find(s => s.id === urlStrategy);
          const defStrat = matchedStrat ?? match.strategies.find(s => s.default) ?? match.strategies[0];
          const defOrac = match.oracles.find(o => o.default) ?? match.oracles[0];
          if (defStrat) setStrategyId(defStrat.id);
          if (defOrac) setOracleId(defOrac.id);
        }
      })
      .catch(e => { if (active) setError(getErrorMessage(e)); })
      .finally(() => { if (active) setLoading(false); });
    return () => { active = false; };
  }, [urlProblem, urlStrategy]);

  const handleSelectProblem = useCallback((id: ProblemType, defStrategy: string, defOracle: string) => {
    setProblemType(id);
    setStrategyId(defStrategy);
    setOracleId(defOracle);
    setSearchSpace(defaultSearchSpace(id));
  }, []);

  const handleSpaceUpdate = useCallback((key: string, field: 'min' | 'max', val: number) => {
    setSearchSpace(prev => ({
      ...prev,
      [key]: { ...prev[key], [field]: val },
    }));
  }, []);

  const spaceErrors = useMemo(() => {
    const errs: Record<string, string> = {};
    for (const f of getSpaceFields(problemType)) {
      const r = searchSpace[f.key];
      const floor = f.key === 'time_range' ? 0 : 1;
      if (!r || Number.isNaN(r.min) || Number.isNaN(r.max)) {
        errs[f.key] = 'Both min and max are required.';
      } else if (r.min < floor) {
        errs[f.key] = `Minimum must be >= ${floor}.`;
      } else if (r.min > r.max) {
        errs[f.key] = `Min (${r.min}) cannot exceed Max (${r.max}).`;
      }
    }
    return errs;
  }, [problemType, searchSpace]);

  const limitErrors = useMemo(() => {
    const errs: string[] = [];
    if (Number.isNaN(maxCandidates) || maxCandidates < 1 || maxCandidates > 100000) {
      errs.push('Max Candidates must be between 1 and 100,000.');
    }
    if (Number.isNaN(maxTimeMs) || maxTimeMs < 100 || maxTimeMs > 30000) {
      errs.push('Max Time (ms) must be between 100 and 30,000.');
    }
    return errs;
  }, [maxCandidates, maxTimeMs]);

  const validationEstimate = useMemo(() => {
    let size = 1;
    for (const r of Object.values(searchSpace)) {
      size *= Math.max(1, r.max - r.min + 1);
    }
    const warnings: string[] = [];
    if (size > 10_000_000 && strategy === 'EXHAUSTIVE') {
      warnings.push('Search space exceeds 10M combinations; EXHAUSTIVE will stop cleanly when candidate cap or timeout hits.');
    }
    if (problemType === 'huffman_coding' && (searchSpace.symbol_count?.max ?? 0) > 14) {
      warnings.push('Huffman exact subset DP is bounded to N <= 14 symbols; larger counts fall back to APPROXIMATION.');
    }
    if (problemType === 'set_cover' && (searchSpace.universe_size?.max ?? 0) > 20) {
      warnings.push('Set Cover exact bitmask BFS is bounded to U <= 20 elements.');
    }
    if (problemType === 'bin_packing' && (searchSpace.item_count?.max ?? 0) > 16) {
      warnings.push('Bin Packing exact subset DP is bounded to N <= 16 items.');
    }
    return { estimated_space_size: Math.min(size, 1_000_000_000), warnings };
  }, [searchSpace, strategy, problemType]);

  const canProceedStep1 = Boolean(problemType);
  const canProceedStep2 = Object.keys(spaceErrors).length === 0;
  const canProceedStep3 = limitErrors.length === 0;

  const handleNext = () => {
    if (step === 2 && !canProceedStep2) return;
    if (step === 3 && !canProceedStep3) return;
    if (step < 4) setStep((step + 1) as Step);
  };

  const handleBack = () => {
    if (step > 1) setStep((step - 1) as Step);
  };

  const handleSubmit = async () => {
    if (!name.trim()) {
      setSubmitError('Experiment name is required.');
      return;
    }
    setIsSubmitting(true);
    setSubmitError('');
    try {
      const req: CreateExperimentRequest = {
        name: name.trim(),
        description: description.trim() || undefined,
        problem_type: problemType,
        strategy_id: strategyId,
        oracle_id: oracleId,
        mode,
        strategy,
        random_seed: randomSeed,
        max_candidates: maxCandidates,
        max_time_ms: maxTimeMs,
        search_space: searchSpace,
      };
      const created = await experimentsApi.create(req);
      await experimentsApi.validate(created.id);
      await experimentsApi.run(created.id);
      pushToast({ title: 'Experiment completed', description: created.id, tone: 'success' });
      navigate(`/experiments/${created.id}`);
    } catch (e) {
      setSubmitError(getErrorMessage(e));
      setIsSubmitting(false);
    }
  };

  if (loading) return <LoadingPage message="Loading problem catalogue…" />;
  if (error) {
    return (
      <main id="main-content" className="page-content">
        <div className="container">
          <ErrorState message={error} onRetry={loadProblems} />
        </div>
      </main>
    );
  }

  const STEP_LABELS: [string, string, string, string] = [
    'Problem & Strategy',
    'Search Space',
    'Search Mode & Limits',
    'Review & Launch',
  ];

  const selectedProblem = problems.find(p => p.id === problemType);
  const spaceFields = getSpaceFields(problemType);
  const modes: SearchMode[] = ['ANY', 'SMALLEST', 'WORST', 'PROFILE'];
  const strategies: SearchStrategy[] = ['EXHAUSTIVE', 'RANDOMIZED', 'GUIDED', 'HYBRID'];

  const requestPreview = JSON.stringify(
    {
      name: name.trim() || '(Experiment Name)',
      problem_type: problemType,
      strategy_id: strategyId,
      oracle_id: oracleId,
      mode,
      strategy,
      random_seed: randomSeed,
      max_candidates: maxCandidates,
      max_time_ms: maxTimeMs,
      search_space: searchSpace,
    },
    null,
    2
  );

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Experiments', to: '/experiments' }, { label: 'New Experiment' }]} />
        <div className="page-header">
          <h1>Create Experiment</h1>
          <p className="text-secondary text-sm">
            Configure a bounded search specification evaluated by the authoritative C++20 engine.
          </p>
        </div>

        {/* Step Bar */}
        <div className="step-bar" role="list" aria-label="Experiment creation steps">
          {STEP_LABELS.map((label, i) => {
            const idx = (i + 1) as Step;
            const active = step === idx;
            const completed = step > idx;
            return (
              <div
                key={label}
                role="listitem"
                aria-current={active ? 'step' : undefined}
                className={`step-item${active ? ' active' : ''}${completed ? ' completed' : ''}`}
              >
                <span className="step-num" aria-hidden="true">{completed ? '✓' : idx}</span>
                <span>{label}</span>
              </div>
            );
          })}
        </div>

        <Card className="mb-6">
          <CardBody>
            {step === 1 && (
              <div>
                <h2 className="mb-2">Choose Problem Family</h2>
                <p className="text-secondary mb-6">
                  Select an algorithmic problem family, then pick the greedy strategy and exact oracle.
                </p>

                <div className="problem-grid mb-6" role="radiogroup" aria-label="Problem family selection">
                  {problems.map(p => (
                    <div
                      key={p.id}
                      className={`problem-card${problemType === p.id ? ' selected' : ''}`}
                      role="radio"
                      aria-checked={problemType === p.id}
                      tabIndex={0}
                      onClick={() => {
                        const ds = p.strategies.find(s => s.default)?.id ?? p.strategies[0]?.id ?? 'default';
                        const doId = p.oracles.find(o => o.default)?.id ?? p.oracles[0]?.id ?? 'default';
                        handleSelectProblem(p.id as ProblemType, ds, doId);
                      }}
                      onKeyDown={e => {
                        if (e.key === 'Enter' || e.key === ' ') {
                          e.preventDefault();
                          const ds = p.strategies.find(s => s.default)?.id ?? p.strategies[0]?.id ?? 'default';
                          const doId = p.oracles.find(o => o.default)?.id ?? p.oracles[0]?.id ?? 'default';
                          handleSelectProblem(p.id as ProblemType, ds, doId);
                        }
                      }}
                    >
                      <div className="flex items-center justify-between mb-2">
                        <span className={`badge ${p.objective === 'MINIMIZE' ? 'badge-primary' : 'badge-success'}`}>
                          {p.objective}
                        </span>
                        {problemType === p.id && <span className="badge badge-primary">Selected ✓</span>}
                      </div>
                      <h3 className="mb-1">{p.name}</h3>
                      <p className="text-secondary text-sm">{p.description}</p>
                    </div>
                  ))}
                </div>

                {selectedProblem && (
                  <div className="solution-grid">
                    <div className="form-group">
                      <label className="form-label" htmlFor="strategy-select">Greedy Strategy</label>
                      <span className="form-hint">Heuristic under investigation</span>
                      <select
                        id="strategy-select"
                        className="select"
                        value={strategyId}
                        onChange={e => setStrategyId(e.target.value)}
                      >
                        {selectedProblem.strategies.map(s => (
                          <option key={s.id} value={s.id}>{s.name}</option>
                        ))}
                      </select>
                    </div>

                    <div className="form-group">
                      <label className="form-label" htmlFor="oracle-select">Ground-Truth Oracle</label>
                      <span className="form-hint">Independent exact verification algorithm</span>
                      <select
                        id="oracle-select"
                        className="select"
                        value={oracleId}
                        onChange={e => setOracleId(e.target.value)}
                      >
                        {selectedProblem.oracles.map(o => (
                          <option key={o.id} value={o.id}>{o.name} [{o.confidence}]</option>
                        ))}
                      </select>
                    </div>
                  </div>
                )}
              </div>
            )}

            {step === 2 && (
              <div>
                <h2 className="mb-2">Configure Search Space Bounds</h2>
                <p className="text-secondary mb-6">
                  All bounds are validated inline and enforced strictly by the Spring Boot validator and C++20 engine.
                </p>

                <div className="problem-grid">
                  {spaceFields.map(f => {
                    const fieldMin = f.key === 'time_range' ? 0 : 1;
                    const errMsg = spaceErrors[f.key];
                    return (
                      <div key={f.key} className="card">
                        <div className="card-body">
                          <label className="form-label">{f.label}</label>
                          <p className="form-hint mb-3">{f.hint}</p>
                          <div className="flex gap-3 items-center">
                            <div className="form-group" style={{ flex: 1 }}>
                              <label className="form-hint" htmlFor={`${f.key}-min`}>Min</label>
                              <input
                                id={`${f.key}-min`}
                                type="number"
                                className={`input mono${errMsg ? ' invalid' : ''}`}
                                value={searchSpace[f.key]?.min ?? fieldMin}
                                min={fieldMin}
                                onChange={e => {
                                  const parsed = parseInt(e.target.value, 10);
                                  handleSpaceUpdate(f.key, 'min', Number.isNaN(parsed) ? fieldMin : Math.max(fieldMin, parsed));
                                }}
                              />
                            </div>
                            <span className="text-tertiary" style={{ marginTop: 18 }}>–</span>
                            <div className="form-group" style={{ flex: 1 }}>
                              <label className="form-hint" htmlFor={`${f.key}-max`}>Max</label>
                              <input
                                id={`${f.key}-max`}
                                type="number"
                                className={`input mono${errMsg ? ' invalid' : ''}`}
                                value={searchSpace[f.key]?.max ?? 10}
                                min={searchSpace[f.key]?.min ?? fieldMin}
                                onChange={e => {
                                  const parsed = parseInt(e.target.value, 10);
                                  handleSpaceUpdate(f.key, 'max', Number.isNaN(parsed) ? fieldMin : Math.max(fieldMin, parsed));
                                }}
                              />
                            </div>
                          </div>
                          {errMsg && <div className="form-error mt-4" role="alert">{errMsg}</div>}
                        </div>
                      </div>
                    );
                  })}
                </div>
              </div>
            )}

            {step === 3 && (
              <div>
                <h2 className="mb-2">Search Mode, Strategy &amp; Resource Bounds</h2>
                <p className="text-secondary mb-6">
                  Select termination criteria, candidate generation strategy, and reproducibility seed.
                </p>

                <h3 className="mb-3">Search Mode</h3>
                <div className="mode-grid mb-6" role="radiogroup" aria-label="Search mode">
                  {modes.map(m => (
                    <div
                      key={m}
                      className={`mode-card${mode === m ? ' selected' : ''}`}
                      role="radio"
                      aria-checked={mode === m}
                      tabIndex={0}
                      onClick={() => setMode(m)}
                      onKeyDown={e => (e.key === 'Enter' || e.key === ' ') && (e.preventDefault(), setMode(m))}
                    >
                      <div className="flex items-center justify-between mb-1">
                        <code className="mono font-bold">{m}</code>
                        {mode === m && <span className="badge badge-primary">✓</span>}
                      </div>
                      <p className="text-secondary text-sm">{SEARCH_MODE_INFO[m].description}</p>
                    </div>
                  ))}
                </div>

                <h3 className="mb-3">Search Strategy</h3>
                <div className="mode-grid mb-6" role="radiogroup" aria-label="Search strategy">
                  {strategies.map(s => (
                    <div
                      key={s}
                      className={`mode-card${strategy === s ? ' selected' : ''}`}
                      role="radio"
                      aria-checked={strategy === s}
                      tabIndex={0}
                      onClick={() => setStrategy(s)}
                      onKeyDown={e => (e.key === 'Enter' || e.key === ' ') && (e.preventDefault(), setStrategy(s))}
                    >
                      <div className="flex items-center justify-between mb-1">
                        <code className="mono font-bold">{s}</code>
                        {strategy === s && <span className="badge badge-primary">✓</span>}
                      </div>
                      <p className="text-secondary text-sm">{SEARCH_STRATEGY_INFO[s].description}</p>
                    </div>
                  ))}
                </div>

                <h3 className="mb-3">Resource Limits &amp; Seed</h3>
                <div className="quick-grid">
                  <div className="form-group">
                    <label className="form-label" htmlFor="max-candidates">Max Candidates</label>
                    <span className="form-hint">1 to 100,000 instances</span>
                    <input
                      id="max-candidates"
                      type="number"
                      className="input mono"
                      value={maxCandidates}
                      min={1}
                      max={100000}
                      onChange={e => setMaxCandidates(parseInt(e.target.value, 10) || 1000)}
                    />
                  </div>
                  <div className="form-group">
                    <label className="form-label" htmlFor="max-time">Max Time (ms)</label>
                    <span className="form-hint">100 to 30,000 ms</span>
                    <input
                      id="max-time"
                      type="number"
                      className="input mono"
                      value={maxTimeMs}
                      min={100}
                      max={30000}
                      onChange={e => setMaxTimeMs(parseInt(e.target.value, 10) || 5000)}
                    />
                  </div>
                  <div className="form-group">
                    <label className="form-label" htmlFor="random-seed">Random Seed</label>
                    <span className="form-hint">Fixed seed = deterministic digests</span>
                    <input
                      id="random-seed"
                      type="number"
                      className="input mono"
                      value={randomSeed}
                      onChange={e => setRandomSeed(parseInt(e.target.value, 10) || 42)}
                    />
                  </div>
                </div>

                {limitErrors.length > 0 && (
                  <div className="alert alert-danger mt-4" role="alert">
                    <span className="alert-icon" aria-hidden="true">⛔</span>
                    <div className="alert-content text-sm">
                      {limitErrors.map((e, idx) => <div key={idx}>{e}</div>)}
                    </div>
                  </div>
                )}
              </div>
            )}

            {step === 4 && (
              <div>
                <h2 className="mb-2">Review &amp; Launch Experiment</h2>
                <p className="text-secondary mb-6">
                  Name this experiment, inspect the parameter matrix and API payload, and run it through the backend supervisor.
                </p>

                <div className="solution-grid mb-6">
                  <div className="form-group">
                    <label className="form-label" htmlFor="exp-name">
                      Experiment Name <span style={{ color: 'var(--color-danger)' }}>*</span>
                    </label>
                    <input
                      id="exp-name"
                      type="text"
                      className={`input${!name.trim() && submitError ? ' invalid' : ''}`}
                      value={name}
                      onChange={e => setName(e.target.value)}
                      placeholder="e.g. Coin Change Break on 3-Coin System"
                      required
                    />
                  </div>
                  <div className="form-group">
                    <label className="form-label" htmlFor="exp-desc">Description (optional)</label>
                    <input
                      id="exp-desc"
                      type="text"
                      className="input"
                      value={description}
                      onChange={e => setDescription(e.target.value)}
                      placeholder="Brief notes about this experiment"
                    />
                  </div>
                </div>

                <div className="metric-grid mb-6">
                  <StatTile
                    label="Estimated Cardinality"
                    value={formatNumber(validationEstimate.estimated_space_size)}
                    note="Analytic range product"
                  />
                  <StatTile
                    label="Evaluation Budget"
                    value={formatNumber(maxCandidates)}
                    note={`Timeout ceiling ${(maxTimeMs / 1000).toFixed(1)}s`}
                  />
                  <StatTile
                    label="Seed"
                    value={randomSeed}
                    tone="primary"
                    note="SHA-256 integrity tracked"
                  />
                </div>

                <Card className="mb-4">
                  <CardHeader><h3>Configuration Matrix</h3></CardHeader>
                  <DataTable ariaLabel="Experiment configuration summary">
                    <tbody>
                      <tr>
                        <td className="text-secondary text-sm">Problem Family</td>
                        <td className="font-semibold">{selectedProblem?.name ?? problemType}</td>
                      </tr>
                      <tr>
                        <td className="text-secondary text-sm">Strategy / Oracle</td>
                        <td className="mono text-sm">{strategyId} vs {oracleId}</td>
                      </tr>
                      <tr>
                        <td className="text-secondary text-sm">Search Mode / Strategy</td>
                        <td className="mono text-sm">{mode} / {strategy}</td>
                      </tr>
                    </tbody>
                  </DataTable>
                </Card>

                <CodeBlock label="POST /api/v1/experiments JSON Payload" code={requestPreview} />

                {validationEstimate.warnings.length > 0 && (
                  <div className="alert alert-counterexample mt-4" role="alert">
                    <span className="alert-icon" aria-hidden="true">⚠</span>
                    <div className="alert-content text-sm">
                      {validationEstimate.warnings.map((w, i) => <div key={i}>{w}</div>)}
                    </div>
                  </div>
                )}

                {submitError && (
                  <div className="alert alert-danger mt-4" role="alert">
                    <span className="alert-icon" aria-hidden="true">⛔</span>
                    <div className="alert-content text-sm">{submitError}</div>
                  </div>
                )}
              </div>
            )}
          </CardBody>

          <CardFooter>
            <div className="flex justify-between items-center">
              <div>
                {step > 1 && (
                  <button type="button" className="btn btn-secondary" onClick={handleBack} disabled={isSubmitting}>
                    ← Back
                  </button>
                )}
              </div>
              <div className="flex gap-3">
                {step < 4 ? (
                  <button
                    type="button"
                    className="btn btn-primary"
                    onClick={handleNext}
                    disabled={
                      (step === 1 && !canProceedStep1) ||
                      (step === 2 && !canProceedStep2) ||
                      (step === 3 && !canProceedStep3)
                    }
                  >
                    Next →
                  </button>
                ) : (
                  <button
                    type="button"
                    id="submit-experiment"
                    className="btn btn-primary"
                    onClick={handleSubmit}
                    disabled={isSubmitting || !name.trim()}
                  >
                    {isSubmitting ? 'Launching…' : '▶ Run Experiment'}
                  </button>
                )}
              </div>
            </div>
          </CardFooter>
        </Card>
      </div>
    </main>
  );
}
