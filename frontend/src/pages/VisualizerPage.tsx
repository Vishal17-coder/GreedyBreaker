import { useCallback, useEffect, useMemo, useState } from 'react';
import { Link, useSearchParams } from 'react-router-dom';
import { experimentsApi, getErrorMessage, problemsApi } from '../api';
import type {
  ApiError,
  CounterexampleDTO,
  CreateExperimentRequest,
  ExecutionResult,
  ExperimentDetail,
  ExperimentSummary,
  ExplanationResponse,
  ForensicReport,
  ProblemMetadata,
  ProblemType,
  SearchMode,
  SearchStrategy,
  ValidationResult,
} from '../types';
import { PROBLEM_LABELS, SEARCH_MODE_INFO, SEARCH_STRATEGY_INFO } from '../types';
import { AlgorithmExecutionPanel } from '../components/AlgorithmExecutionPanel';
import { CounterexampleDiscoveryPanel } from '../components/CounterexampleDiscoveryPanel';
import { PipelineStageFlow } from '../components/PipelineStageFlow';
import { SyntaxJson } from '../components/SyntaxJson';
import {
  Breadcrumb,
  Card,
  CardBody,
  CardHeader,
  ErrorState,
  LoadingPage,
  StatTile,
  Tabs,
} from '../components/Shared';
import { useToast } from '../contexts/ToastContext';
import { formatMs, formatNumber, formatValue } from '../utils/format';
import {
  buildPipelineModel,
  defaultSearchSpaceForProblem,
  getSpaceFieldDefs,
  type ApiLogEntry,
  type PipelineInputSnapshot,
  type PipelineStageId,
} from '../utils/visualizerModel';

type ViewSection = 'all' | 'pipeline' | 'execution' | 'discovery' | 'logs';

function isValidationResultPayload(err: unknown): err is ValidationResult {
  return (
    typeof err === 'object' &&
    err !== null &&
    'is_valid' in err &&
    'validation_errors' in err &&
    Array.isArray((err as ValidationResult).validation_errors)
  );
}

const VALID_PROBLEM_IDS: ReadonlySet<string> = new Set([
  'coin_change',
  'knapsack_01',
  'activity_selection',
  'fractional_knapsack',
  'huffman_coding',
  'set_cover',
  'bin_packing',
]);

export function VisualizerPage() {
  const [searchParams] = useSearchParams();
  const { pushToast } = useToast();

  const [problems, setProblems] = useState<ProblemMetadata[]>([]);
  const [recentExperiments, setRecentExperiments] = useState<ExperimentSummary[]>([]);
  const [loadingInit, setLoadingInit] = useState(true);
  const [initError, setInitError] = useState('');

  // Config inputs
  const [problemType, setProblemType] = useState<ProblemType>('coin_change');
  const [strategyId, setStrategyId] = useState('largest_denomination_first');
  const [oracleId, setOracleId] = useState('dp_exact');
  const [mode, setMode] = useState<SearchMode>('ANY');
  const [strategy, setStrategy] = useState<SearchStrategy>('EXHAUSTIVE');
  const [randomSeed, setRandomSeed] = useState(42);
  const [maxCandidates, setMaxCandidates] = useState(1000);
  const [maxTimeMs, setMaxTimeMs] = useState(5000);
  const [expName, setExpName] = useState('Pipeline Visualizer — Coin Change');
  const [searchSpace, setSearchSpace] = useState<Record<string, { min: number; max: number }>>(
    defaultSearchSpaceForProblem('coin_change')
  );
  const [rawJsonMode, setRawJsonMode] = useState(false);
  const [rawJsonText, setRawJsonText] = useState(() =>
    JSON.stringify(defaultSearchSpaceForProblem('coin_change'), null, 2)
  );
  const [rawJsonError, setRawJsonError] = useState('');

  // Execution state
  const [sourceMode, setSourceMode] = useState<'live' | 'loaded'>('live');
  const [selectedExpToLoad, setSelectedExpToLoad] = useState('');
  const [createdSummary, setCreatedSummary] = useState<ExperimentSummary | null>(null);
  const [validationResult, setValidationResult] = useState<ValidationResult | null>(null);
  const [validationErrorPayload, setValidationErrorPayload] = useState<ApiError | null>(null);
  const [createRttMs, setCreateRttMs] = useState<number | null>(null);
  const [validateRttMs, setValidateRttMs] = useState<number | null>(null);
  const [runRttMs, setRunRttMs] = useState<number | null>(null);
  const [executionResult, setExecutionResult] = useState<ExecutionResult | null>(null);
  const [counterexample, setCounterexample] = useState<CounterexampleDTO | null>(null);
  const [forensics, setForensics] = useState<ForensicReport | null>(null);
  const [explanation, setExplanation] = useState<ExplanationResponse | null>(null);
  const [loadedDetail, setLoadedDetail] = useState<ExperimentDetail | null>(null);

  const [selectedStageId, setSelectedStageId] = useState<PipelineStageId>('input');
  const [activeHttpStage, setActiveHttpStage] = useState<PipelineStageId | null>(null);
  const [errorStage, setErrorStage] = useState<PipelineStageId | null>(null);
  const [errorMessage, setErrorMessage] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);

  const [apiLogs, setApiLogs] = useState<ApiLogEntry[]>([]);
  const [expandedLogIds, setExpandedLogIds] = useState<Record<string, boolean>>({});
  const [viewSection, setViewSection] = useState<ViewSection>('all');

  const appendLog = useCallback(
    (entry: Omit<ApiLogEntry, 'id' | 'timestamp'>) => {
      const id = `log-${Date.now()}-${Math.random().toString(36).slice(2, 7)}`;
      setApiLogs(prev => [
        ...prev,
        {
          ...entry,
          id,
          timestamp: new Date().toLocaleTimeString(),
        },
      ]);
    },
    []
  );

  const currentProblemMeta = useMemo(
    () => problems.find(p => p.id === problemType) ?? null,
    [problems, problemType]
  );

  const refreshRecentExperiments = useCallback(async () => {
    try {
      const page = await experimentsApi.list({ size: 25, direction: 'desc' });
      setRecentExperiments(page.content ?? []);
    } catch {
      // Non-critical list refresh failure handled gracefully
    }
  }, []);

  const resetExecutionState = useCallback(() => {
    setSourceMode('live');
    setCreatedSummary(null);
    setValidationResult(null);
    setValidationErrorPayload(null);
    setCreateRttMs(null);
    setValidateRttMs(null);
    setRunRttMs(null);
    setExecutionResult(null);
    setCounterexample(null);
    setForensics(null);
    setExplanation(null);
    setLoadedDetail(null);
    setSelectedStageId('input');
    setActiveHttpStage(null);
    setErrorStage(null);
    setErrorMessage(null);
    setApiLogs([]);
    setExpandedLogIds({});
  }, []);

  const applyProblemSelection = useCallback(
    (nextProblem: ProblemType, probList: ProblemMetadata[]) => {
      setProblemType(nextProblem);
      const meta = probList.find(p => p.id === nextProblem);
      const defStrat = meta?.strategies.find(s => s.default)?.id ?? meta?.strategies[0]?.id ?? 'default';
      const defOracle = meta?.oracles.find(o => o.default)?.id ?? meta?.oracles[0]?.id ?? 'default';
      setStrategyId(defStrat);
      setOracleId(defOracle);
      const defSpace = defaultSearchSpaceForProblem(nextProblem);
      setSearchSpace(defSpace);
      setRawJsonText(JSON.stringify(defSpace, null, 2));
      setRawJsonError('');
      setExpName(`Pipeline Visualizer — ${PROBLEM_LABELS[nextProblem] ?? nextProblem}`);
      resetExecutionState();
    },
    [resetExecutionState]
  );

  const buildRequestPayload = useCallback((): CreateExperimentRequest | null => {
    let parsedSpace: Record<string, unknown> = searchSpace;
    if (rawJsonMode) {
      try {
        const raw = JSON.parse(rawJsonText);
        if (!raw || typeof raw !== 'object' || Array.isArray(raw)) {
          setRawJsonError('search_space must be a JSON object.');
          return null;
        }
        parsedSpace = raw as Record<string, unknown>;
        setRawJsonError('');
      } catch (e) {
        setRawJsonError(e instanceof Error ? e.message : 'Invalid JSON syntax');
        return null;
      }
    }

    return {
      name: expName.trim() || `Pipeline Visualizer (${problemType})`,
      description: 'Executed via GreedyBreaker DOM Implementation Pipeline Visualizer',
      problem_type: problemType,
      strategy_id: strategyId,
      oracle_id: oracleId,
      mode,
      strategy,
      random_seed: Number.isFinite(randomSeed) ? randomSeed : 42,
      max_candidates: Number.isFinite(maxCandidates) ? maxCandidates : 1000,
      max_time_ms: Number.isFinite(maxTimeMs) ? maxTimeMs : 5000,
      search_space: parsedSpace,
    };
  }, [
    expName,
    maxCandidates,
    maxTimeMs,
    mode,
    oracleId,
    problemType,
    randomSeed,
    rawJsonMode,
    rawJsonText,
    searchSpace,
    strategy,
    strategyId,
  ]);

  const loadExistingExperiment = useCallback(
    async (expId: string, probList: ProblemMetadata[]) => {
      if (!expId) return;
      setBusy(true);
      resetExecutionState();
      setSourceMode('loaded');
      setSelectedExpToLoad(expId);
      setActiveHttpStage('summary');
      try {
        const t0 = performance.now();
        const detail = await experimentsApi.get(expId);
        appendLog({
          method: 'GET',
          endpoint: `/api/v1/experiments/${expId}`,
          stage: 'input',
          status: 200,
          ok: true,
          durationMs: performance.now() - t0,
          responsePayload: detail,
        });

        setLoadedDetail(detail);
        if (VALID_PROBLEM_IDS.has(detail.problem_type)) {
          setProblemType(detail.problem_type);
        }
        if (detail.configuration) {
          setStrategyId(detail.configuration.strategy_id);
          setOracleId(detail.configuration.oracle_id);
          setMode(detail.configuration.mode);
          setStrategy(detail.configuration.strategy);
          setRandomSeed(detail.configuration.random_seed);
          setMaxCandidates(detail.configuration.max_candidates);
          setMaxTimeMs(detail.configuration.max_time_ms);
          setExpName(detail.name);
          const sp = (detail.configuration.search_space ?? {}) as Record<string, { min: number; max: number }>;
          setSearchSpace(sp);
          setRawJsonText(JSON.stringify(sp, null, 2));
        }

        const t1 = performance.now();
        const res = await experimentsApi.getResult(expId).catch(() => null);
        if (res) {
          appendLog({
            method: 'GET',
            endpoint: `/api/v1/experiments/${expId}/result`,
            stage: 'greedy',
            status: 200,
            ok: true,
            durationMs: performance.now() - t1,
            responsePayload: res,
          });
          setExecutionResult(res);
        }

        if (detail.summary?.has_counterexample || res?.search_result?.has_counterexample) {
          const [cx, fr] = await Promise.all([
            experimentsApi.getCounterexample(expId).catch(() => null),
            experimentsApi.getForensics(expId).catch(() => null),
          ]);
          if (cx) {
            setCounterexample(cx);
            appendLog({
              method: 'GET',
              endpoint: `/api/v1/experiments/${expId}/counterexamples`,
              stage: 'counterexample',
              status: 200,
              ok: true,
              durationMs: 0,
              responsePayload: cx,
            });
          }
          if (fr) {
            setForensics(fr);
            appendLog({
              method: 'GET',
              endpoint: `/api/v1/experiments/${expId}/forensics`,
              stage: 'counterexample',
              status: 200,
              ok: true,
              durationMs: 0,
              responsePayload: fr,
            });
          }
        }

        const expl = await experimentsApi.getExplanation(expId).catch(() => null);
        if (expl) {
          setExplanation(expl);
          appendLog({
            method: 'GET',
            endpoint: `/api/v1/experiments/${expId}/explanation`,
            stage: 'summary',
            status: 200,
            ok: true,
            durationMs: 0,
            responsePayload: expl,
          });
        }

        if (detail.status === 'INVALID') {
          setErrorStage('validation');
          setSelectedStageId('validation');
        } else if (detail.summary?.has_counterexample) {
          setSelectedStageId('counterexample');
        } else {
          setSelectedStageId('summary');
        }
        // Keep probList referenced cleanly if needed
        if (probList.length === 0) {
          await refreshRecentExperiments();
        }
      } catch (e) {
        const msg = getErrorMessage(e);
        setErrorStage('input');
        setErrorMessage(msg);
        pushToast({ title: 'Could not load experiment', description: msg, tone: 'danger' });
      } finally {
        setActiveHttpStage(null);
        setBusy(false);
      }
    },
    [appendLog, pushToast, refreshRecentExperiments, resetExecutionState]
  );

  useEffect(() => {
    let active = true;
    const urlExpId = searchParams.get('experimentId');
    Promise.all([
      problemsApi.list(),
      experimentsApi.list({ size: 25, direction: 'desc' }).catch(() => ({ content: [] as ExperimentSummary[] })),
    ])
      .then(([probs, page]) => {
        if (!active) return;
        setProblems(probs);
        setRecentExperiments(page.content ?? []);
        setLoadingInit(false);
        if (urlExpId) {
          void loadExistingExperiment(urlExpId, probs);
        }
      })
      .catch(e => {
        if (!active) return;
        setInitError(getErrorMessage(e));
        setLoadingInit(false);
      });
    return () => {
      active = false;
    };
  }, [loadExistingExperiment, searchParams]);

  // Helper phases backed by real REST APIs
  const executeCreatePhase = async (req: CreateExperimentRequest): Promise<ExperimentSummary | null> => {
    setActiveHttpStage('input');
    setSelectedStageId('input');
    const t0 = performance.now();
    try {
      const created = await experimentsApi.create(req);
      const rtt = performance.now() - t0;
      setCreateRttMs(rtt);
      setCreatedSummary(created);
      appendLog({
        method: 'POST',
        endpoint: '/api/v1/experiments',
        stage: 'input',
        status: 201,
        ok: true,
        durationMs: rtt,
        requestPayload: req,
        responsePayload: created,
      });
      return created;
    } catch (e) {
      const rtt = performance.now() - t0;
      const err = e as ApiError;
      appendLog({
        method: 'POST',
        endpoint: '/api/v1/experiments',
        stage: 'input',
        status: err.status ?? 400,
        ok: false,
        durationMs: rtt,
        requestPayload: req,
        responsePayload: err,
      });
      setErrorStage('input');
      setErrorMessage(getErrorMessage(e));
      return null;
    } finally {
      setActiveHttpStage(null);
    }
  };

  const executeValidatePhase = async (expId: string): Promise<boolean> => {
    setActiveHttpStage('validation');
    setSelectedStageId('validation');
    const t0 = performance.now();
    try {
      const val = await experimentsApi.validate(expId);
      const rtt = performance.now() - t0;
      setValidateRttMs(rtt);
      setValidationResult(val);
      appendLog({
        method: 'POST',
        endpoint: `/api/v1/experiments/${expId}/validate`,
        stage: 'validation',
        status: 200,
        ok: val.is_valid,
        durationMs: rtt,
        responsePayload: val,
      });
      return val.is_valid;
    } catch (e) {
      const rtt = performance.now() - t0;
      setValidateRttMs(rtt);
      if (isValidationResultPayload(e)) {
        setValidationResult(e);
        appendLog({
          method: 'POST',
          endpoint: `/api/v1/experiments/${expId}/validate`,
          stage: 'validation',
          status: 422,
          ok: false,
          durationMs: rtt,
          responsePayload: e,
        });
      } else {
        const err = e as ApiError;
        setValidationErrorPayload(err);
        appendLog({
          method: 'POST',
          endpoint: `/api/v1/experiments/${expId}/validate`,
          stage: 'validation',
          status: err.status ?? 422,
          ok: false,
          durationMs: rtt,
          responsePayload: err,
        });
      }
      setErrorStage('validation');
      setErrorMessage(
        isValidationResultPayload(e)
          ? e.validation_errors.map(v => `${v.field}: ${v.message}`).join(' | ')
          : getErrorMessage(e)
      );
      return false;
    } finally {
      setActiveHttpStage(null);
    }
  };

  const executeEngineAndFetchArtifacts = async (
    expId: string,
    targetCursorAfterRun: PipelineStageId
  ) => {
    setActiveHttpStage('greedy');
    setSelectedStageId('greedy');
    const t0 = performance.now();
    try {
      const exec = await experimentsApi.run(expId);
      const rtt = performance.now() - t0;
      setRunRttMs(rtt);
      setExecutionResult(exec);
      appendLog({
        method: 'POST',
        endpoint: `/api/v1/experiments/${expId}/run`,
        stage: 'greedy',
        status: 200,
        ok: true,
        durationMs: rtt,
        responsePayload: exec,
      });

      if (exec.search_result?.has_counterexample) {
        const [cx, fr] = await Promise.all([
          experimentsApi.getCounterexample(expId).catch(() => null),
          experimentsApi.getForensics(expId).catch(() => null),
        ]);
        if (cx) {
          setCounterexample(cx);
          appendLog({
            method: 'GET',
            endpoint: `/api/v1/experiments/${expId}/counterexamples`,
            stage: 'counterexample',
            status: 200,
            ok: true,
            durationMs: 0,
            responsePayload: cx,
          });
        }
        if (fr) {
          setForensics(fr);
          appendLog({
            method: 'GET',
            endpoint: `/api/v1/experiments/${expId}/forensics`,
            stage: 'counterexample',
            status: 200,
            ok: true,
            durationMs: 0,
            responsePayload: fr,
          });
        }
      }

      const expl = await experimentsApi.getExplanation(expId).catch(() => null);
      if (expl) {
        setExplanation(expl);
        appendLog({
          method: 'GET',
          endpoint: `/api/v1/experiments/${expId}/explanation`,
          stage: 'summary',
          status: 200,
          ok: true,
          durationMs: 0,
          responsePayload: expl,
        });
      }

      setSelectedStageId(targetCursorAfterRun);
      void refreshRecentExperiments();
    } catch (e) {
      const rtt = performance.now() - t0;
      setRunRttMs(rtt);
      const err = e as ApiError;
      appendLog({
        method: 'POST',
        endpoint: `/api/v1/experiments/${expId}/run`,
        stage: 'greedy',
        status: err.status ?? 500,
        ok: false,
        durationMs: rtt,
        responsePayload: err,
      });
      setErrorStage('greedy');
      setErrorMessage(getErrorMessage(e));
    } finally {
      setActiveHttpStage(null);
    }
  };

  const handleRunFullPipeline = async () => {
    const req = buildRequestPayload();
    if (!req) return;
    resetExecutionState();
    setBusy(true);
    try {
      const created = await executeCreatePhase(req);
      if (!created) return;
      const valid = await executeValidatePhase(created.id);
      if (!valid) return;
      setSelectedStageId('selection');
      await executeEngineAndFetchArtifacts(created.id, 'summary');
    } finally {
      setBusy(false);
    }
  };

  const handleStepExecute = async () => {
    if (busy) return;

    // If loaded or already completed run, advance visual stage cursor cleanly
    if (sourceMode === 'loaded' || executionResult !== null) {
      const order: PipelineStageId[] = [
        'input',
        'validation',
        'selection',
        'greedy',
        'oracle',
        'comparison',
        'counterexample',
        'summary',
      ];
      const curIdx = order.indexOf(selectedStageId);
      if (curIdx >= 0 && curIdx < order.length - 1) {
        setSelectedStageId(order[curIdx + 1]);
      }
      return;
    }

    const req = buildRequestPayload();
    if (!req) return;
    setBusy(true);
    try {
      if (!createdSummary) {
        await executeCreatePhase(req);
      } else if (!validationResult) {
        await executeValidatePhase(createdSummary.id);
      } else if (validationResult.is_valid && selectedStageId === 'validation') {
        setSelectedStageId('selection');
      } else if (validationResult.is_valid && !executionResult) {
        await executeEngineAndFetchArtifacts(createdSummary.id, 'greedy');
      }
    } finally {
      setBusy(false);
    }
  };

  const snap: PipelineInputSnapshot = useMemo(
    () => ({
      experimentId: createdSummary?.id ?? loadedDetail?.id,
      sourceMode,
      request: buildRequestPayload() ?? {
        name: expName,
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
      createdSummary,
      validationResult,
      validationErrorPayload,
      validateRttMs,
      createRttMs,
      runRttMs,
      problemMetadata: currentProblemMeta,
      executionResult,
      counterexample,
      forensics,
      explanation,
      loadedDetail,
      activeHttpStage,
      errorStage,
      errorMessage,
    }),
    [
      activeHttpStage,
      buildRequestPayload,
      counterexample,
      createRttMs,
      createdSummary,
      currentProblemMeta,
      errorMessage,
      errorStage,
      executionResult,
      expName,
      explanation,
      forensics,
      loadedDetail,
      maxCandidates,
      maxTimeMs,
      mode,
      oracleId,
      problemType,
      randomSeed,
      runRttMs,
      searchSpace,
      sourceMode,
      strategy,
      strategyId,
      validateRttMs,
      validationErrorPayload,
      validationResult,
    ]
  );

  const stages = useMemo(() => buildPipelineModel(snap), [snap]);
  const selectedIdx = Math.max(0, stages.findIndex(s => s.id === selectedStageId));

  const stepActionLabel = useMemo(() => {
    if (sourceMode === 'loaded') return null;
    if (errorStage === 'validation' || (validationResult && !validationResult.is_valid)) return null;
    if (!createdSummary) return 'Step 1: POST /experiments →';
    if (!validationResult) return 'Step 2: POST /validate →';
    if (selectedStageId === 'validation') return 'Step 3: Inspect Selection →';
    if (!executionResult) return 'Step 4–8: Execute C++ Engine →';
    if (selectedIdx < stages.length - 1) return `Advance to Stage ${stages[selectedIdx + 1].code} →`;
    return null;
  }, [createdSummary, errorStage, executionResult, selectedIdx, selectedStageId, sourceMode, stages, validationResult]);

  if (loadingInit) return <LoadingPage message="Loading problem registry and visualizer…" />;
  if (initError) {
    return (
      <main id="main-content" className="page-content">
        <div className="container">
          <ErrorState
            title="Could not load GreedyBreaker backend"
            message={initError}
            onRetry={() => window.location.reload()}
          />
        </div>
      </main>
    );
  }

  const spaceFieldDefs = getSpaceFieldDefs(problemType);
  const sr = executionResult?.search_result ?? null;
  const activeExpId = createdSummary?.id ?? loadedDetail?.id ?? null;

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Overview', to: '/' }, { label: 'Implementation Visualizer' }]} />

        {/* Header */}
        <section className="viz-hero mb-6" aria-labelledby="viz-heading">
          <div className="flex items-start justify-between gap-4 flex-wrap">
            <div>
              <div className="flex items-center gap-2 flex-wrap mb-2">
                <span className="badge badge-primary">Live C++20 → Spring Boot → React DOM</span>
                <span className="badge badge-neutral">Real Backend Execution Only</span>
              </div>
              <h1 id="viz-heading" className="text-display" style={{ fontSize: '26px' }}>
                Interactive Implementation &amp; Counterexample Visualizer
              </h1>
              <p className="text-secondary" style={{ marginTop: 6, maxWidth: '780px' }}>
                Configure a real search space or load a stored experiment to trace every observable stage of
                GreedyBreaker — from Bean/Search-Space validation through C++ heuristic &amp; oracle evaluation,
                delta-reduction minimization, and SHA-256 verification.
              </p>
            </div>
            {activeExpId && (
              <Link to={`/experiments/${activeExpId}`} className="btn btn-secondary btn-sm">
                Open Full Workbench View ({activeExpId}) →
              </Link>
            )}
          </div>
        </section>

        {/* Controls & Custom Input Card */}
        <Card className="mb-6">
          <CardHeader>
            <div>
              <h2 style={{ marginBottom: 2 }}>Experiment Controller &amp; Custom Input</h2>
              <p className="text-secondary text-sm">
                Configure inputs below or load any historical run from Spring Boot.
              </p>
            </div>
            <div className="flex items-center gap-2 flex-wrap">
              <label htmlFor="viz-load-select" className="sr-only">
                Load persisted experiment
              </label>
              <select
                id="viz-load-select"
                className="form-select"
                style={{ width: 'auto', minWidth: '220px' }}
                value={selectedExpToLoad}
                disabled={busy}
                onChange={e => {
                  const id = e.target.value;
                  setSelectedExpToLoad(id);
                  if (id) void loadExistingExperiment(id, problems);
                }}
              >
                <option value="">Load persisted experiment…</option>
                {recentExperiments.map(exp => (
                  <option key={exp.id} value={exp.id}>
                    {exp.name} ({exp.problem_type} · {exp.status})
                  </option>
                ))}
              </select>
            </div>
          </CardHeader>

          <CardBody>
            <div className="viz-config-grid mb-4">
              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-problem" className="form-label">Problem Family</label>
                <select
                  id="viz-problem"
                  className="form-select"
                  value={problemType}
                  disabled={busy}
                  onChange={e => applyProblemSelection(e.target.value as ProblemType, problems)}
                >
                  {problems.map(p => (
                    <option key={p.id} value={p.id}>
                      {p.name} ({p.objective})
                    </option>
                  ))}
                </select>
              </div>

              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-strategy" className="form-label">Greedy Strategy</label>
                <select
                  id="viz-strategy"
                  className="form-select"
                  value={strategyId}
                  disabled={busy}
                  onChange={e => setStrategyId(e.target.value)}
                >
                  {(currentProblemMeta?.strategies ?? []).map(s => (
                    <option key={s.id} value={s.id}>
                      {s.name}
                    </option>
                  ))}
                </select>
              </div>

              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-oracle" className="form-label">Exact Oracle</label>
                <select
                  id="viz-oracle"
                  className="form-select"
                  value={oracleId}
                  disabled={busy}
                  onChange={e => setOracleId(e.target.value)}
                >
                  {(currentProblemMeta?.oracles ?? []).map(o => (
                    <option key={o.id} value={o.id}>
                      {o.name} ({o.confidence})
                    </option>
                  ))}
                </select>
              </div>

              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-search-strategy" className="form-label">Search Strategy</label>
                <select
                  id="viz-search-strategy"
                  className="form-select"
                  value={strategy}
                  disabled={busy}
                  onChange={e => setStrategy(e.target.value as SearchStrategy)}
                >
                  {(Object.keys(SEARCH_STRATEGY_INFO) as SearchStrategy[]).map(st => (
                    <option key={st} value={st}>
                      {SEARCH_STRATEGY_INFO[st].label}
                    </option>
                  ))}
                </select>
              </div>

              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-mode" className="form-label">Search Mode</label>
                <select
                  id="viz-mode"
                  className="form-select"
                  value={mode}
                  disabled={busy}
                  onChange={e => setMode(e.target.value as SearchMode)}
                >
                  {(Object.keys(SEARCH_MODE_INFO) as SearchMode[]).map(m => (
                    <option key={m} value={m}>
                      {SEARCH_MODE_INFO[m].label}
                    </option>
                  ))}
                </select>
              </div>

              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-name" className="form-label">Experiment Name</label>
                <input
                  id="viz-name"
                  className="form-input"
                  value={expName}
                  disabled={busy}
                  onChange={e => setExpName(e.target.value)}
                />
              </div>
            </div>

            {/* Budgets */}
            <div className="viz-budget-row mb-4">
              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-seed" className="form-label">Random Seed</label>
                <input
                  id="viz-seed"
                  type="number"
                  min={0}
                  className="form-input mono"
                  value={randomSeed}
                  disabled={busy}
                  onChange={e => setRandomSeed(Number(e.target.value))}
                />
              </div>
              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-candidates" className="form-label">Max Candidates</label>
                <input
                  id="viz-candidates"
                  type="number"
                  min={1}
                  className="form-input mono"
                  value={maxCandidates}
                  disabled={busy}
                  onChange={e => setMaxCandidates(Number(e.target.value))}
                />
              </div>
              <div className="form-group" style={{ marginBottom: 0 }}>
                <label htmlFor="viz-time" className="form-label">Timeout (ms)</label>
                <input
                  id="viz-time"
                  type="number"
                  min={50}
                  className="form-input mono"
                  value={maxTimeMs}
                  disabled={busy}
                  onChange={e => setMaxTimeMs(Number(e.target.value))}
                />
              </div>
            </div>

            {/* Custom Search Space Inputs */}
            <div className="viz-space-panel mb-4">
              <div className="flex items-center justify-between gap-2 flex-wrap mb-3">
                <div>
                  <strong style={{ fontSize: '13.5px' }}>Custom Search Space Parameters</strong>
                  <span className="text-xs text-tertiary" style={{ marginLeft: 8 }}>
                    Tip: set min = max on bounds to test a targeted sub-range
                  </span>
                </div>
                <button
                  type="button"
                  className="btn btn-ghost btn-sm"
                  onClick={() => {
                    if (!rawJsonMode) {
                      setRawJsonText(JSON.stringify(searchSpace, null, 2));
                      setRawJsonError('');
                    } else {
                      try {
                        const parsed = JSON.parse(rawJsonText);
                        if (parsed && typeof parsed === 'object' && !Array.isArray(parsed)) {
                          setSearchSpace(parsed as Record<string, { min: number; max: number }>);
                          setRawJsonError('');
                        }
                      } catch {
                        // Allow switch back gracefully
                      }
                    }
                    setRawJsonMode(r => !r);
                  }}
                >
                  {rawJsonMode ? 'Use Numeric Form Inputs' : 'Edit Raw JSON'}
                </button>
              </div>

              {rawJsonMode ? (
                <div>
                  <label htmlFor="viz-raw-space" className="sr-only">
                    Raw JSON search_space
                  </label>
                  <textarea
                    id="viz-raw-space"
                    className="form-textarea mono"
                    rows={6}
                    value={rawJsonText}
                    disabled={busy}
                    onChange={e => {
                      setRawJsonText(e.target.value);
                      setRawJsonError('');
                    }}
                  />
                  {rawJsonError && (
                    <div className="form-error mt-1" role="alert">
                      Invalid JSON: {rawJsonError}
                    </div>
                  )}
                </div>
              ) : (
                <div className="viz-ranges-grid">
                  {spaceFieldDefs.map(def => {
                    const cur = searchSpace[def.key] ?? { min: def.minBound, max: def.minBound };
                    return (
                      <div key={def.key} className="viz-range-box">
                        <div className="text-sm font-semibold">{def.label}</div>
                        <div className="text-xs text-tertiary mb-2">{def.hint}</div>
                        <div className="flex gap-2 items-center">
                          <label className="text-xs text-secondary" style={{ flex: 1 }}>
                            Min
                            <input
                              type="number"
                              aria-label={`${def.label} min`}
                              className="form-input mono"
                              value={cur.min}
                              disabled={busy}
                              onChange={e =>
                                setSearchSpace(prev => ({
                                  ...prev,
                                  [def.key]: { ...cur, min: Number(e.target.value) },
                                }))
                              }
                            />
                          </label>
                          <label className="text-xs text-secondary" style={{ flex: 1 }}>
                            Max
                            <input
                              type="number"
                              aria-label={`${def.label} max`}
                              className="form-input mono"
                              value={cur.max}
                              disabled={busy}
                              onChange={e =>
                                setSearchSpace(prev => ({
                                  ...prev,
                                  [def.key]: { ...cur, max: Number(e.target.value) },
                                }))
                              }
                            />
                          </label>
                        </div>
                      </div>
                    );
                  })}
                </div>
              )}
            </div>

            {/* Action Bar */}
            <div className="flex items-center justify-between gap-3 flex-wrap">
              <div className="flex gap-2 flex-wrap">
                <button
                  type="button"
                  className="btn btn-primary"
                  disabled={busy}
                  onClick={handleRunFullPipeline}
                  data-testid="viz-run-full"
                >
                  {busy && activeHttpStage ? `Running (${activeHttpStage})…` : '▶ Run Experiment Pipeline'}
                </button>
                <button
                  type="button"
                  className="btn btn-secondary"
                  disabled={busy}
                  onClick={handleStepExecute}
                  data-testid="viz-step-execute"
                >
                  {stepActionLabel ?? '⏭ Step Forward'}
                </button>
                <button
                  type="button"
                  className="btn btn-ghost"
                  disabled={busy}
                  onClick={() => {
                    const def = defaultSearchSpaceForProblem(problemType);
                    setSearchSpace(def);
                    setRawJsonText(JSON.stringify(def, null, 2));
                    setRawJsonError('');
                    resetExecutionState();
                  }}
                  data-testid="viz-reset"
                >
                  ↺ Reset
                </button>
              </div>

              {(errorMessage || (validationResult && !validationResult.is_valid)) && (
                <div className="badge badge-danger" role="alert">
                  {validationResult && !validationResult.is_valid
                    ? `Validation Failed (${validationResult.validation_errors.length} error(s))`
                    : errorMessage}
                </div>
              )}
            </div>

            {/* Structured Validation Error Banner (HTTP 422 / INVALID) */}
            {validationResult && !validationResult.is_valid && (
              <div className="alert alert-danger mt-4" role="alert">
                <span className="alert-icon" aria-hidden="true">⛔</span>
                <div className="alert-content">
                  <h3 style={{ margin: 0, fontSize: '15px' }}>
                    Stage 2 Validation Failed (HTTP 422 — Real Backend Response)
                  </h3>
                  <ul style={{ marginTop: 6, paddingLeft: 18 }}>
                    {validationResult.validation_errors.map((ve, idx) => (
                      <li key={idx} className="text-sm">
                        <code className="inline-token">{ve.field}</code> (rejected:{' '}
                        <code className="mono">{ve.rejected_value}</code>): {ve.message}
                      </li>
                    ))}
                  </ul>
                </div>
              </div>
            )}

            {/* Quick Telemetry Strip after Execution */}
            {sr && (
              <div className="metric-grid mt-4">
                <StatTile
                  label="Experiment Status"
                  value={executionResult?.status ?? '—'}
                  tone={sr.has_counterexample ? 'danger' : 'success'}
                />
                <StatTile label="Evaluated" value={formatNumber(sr.instances_evaluated)} tone="primary" />
                <StatTile
                  label="Counterexamples"
                  value={formatNumber(sr.counterexamples_found)}
                  tone={sr.has_counterexample ? 'danger' : 'success'}
                />
                <StatTile
                  label="Engine Time"
                  value={formatMs(sr.elapsed_time_ms)}
                  note={sr.integrity_hash ? `SHA-256: ${sr.integrity_hash.slice(0, 12)}…` : undefined}
                />
              </div>
            )}
          </CardBody>
        </Card>

        {/* View Section Filter Tabs */}
        <div className="mb-4">
          <Tabs
            ariaLabel="Visualizer focus sections"
            activeTab={viewSection}
            onChange={setViewSection}
            tabs={[
              { id: 'all', label: 'All Dashboard Panels' },
              { id: 'pipeline', label: '8-Stage Pipeline' },
              { id: 'execution', label: 'Algorithm Trace & Optimal Diff' },
              { id: 'discovery', label: 'Counterexample Discovery Tree' },
              { id: 'logs', label: `Execution Logs (${apiLogs.length})` },
            ]}
          />
        </div>

        {(viewSection === 'all' || viewSection === 'pipeline') && (
          <PipelineStageFlow
            stages={stages}
            selectedStageId={selectedStageId}
            onSelectStage={setSelectedStageId}
            onPrevStage={() => {
              if (selectedIdx > 0) setSelectedStageId(stages[selectedIdx - 1].id);
            }}
            onNextStage={() => {
              if (selectedIdx < stages.length - 1) setSelectedStageId(stages[selectedIdx + 1].id);
            }}
            stepActionLabel={stepActionLabel}
            onStepAction={handleStepExecute}
            busy={busy}
            hasStarted={Boolean(createdSummary || loadedDetail || validationResult || errorStage)}
          />
        )}

        {(viewSection === 'all' || viewSection === 'execution') && (
          <AlgorithmExecutionPanel
            problemType={problemType}
            problemMetadata={currentProblemMeta}
            executionResult={executionResult}
            counterexample={counterexample}
            forensics={forensics}
          />
        )}

        {(viewSection === 'all' || viewSection === 'discovery') && (
          <CounterexampleDiscoveryPanel
            request={snap.request}
            executionResult={executionResult}
            counterexample={counterexample}
            forensics={forensics}
          />
        )}

        {(viewSection === 'all' || viewSection === 'logs') && (
          <Card className="mb-6">
            <CardHeader>
              <div>
                <h2 style={{ marginBottom: 2 }}>Expandable HTTP &amp; Pipeline Execution Logs</h2>
                <p className="text-secondary text-sm">
                  Real request/response payloads recorded between React DOM and Spring Boot <code className="inline-token">/api/v1</code>.
                </p>
              </div>
              {explanation && (
                <span className="badge badge-neutral mono">Explanation: {explanation.source}</span>
              )}
            </CardHeader>
            <CardBody>
              {explanation && (
                <div className="viz-explanation-box mb-4">
                  <strong>Backend Deterministic Summary:</strong> {explanation.explanation}
                </div>
              )}

              {apiLogs.length === 0 ? (
                <div className="text-sm text-secondary">
                  No API calls recorded yet. Click <strong>▶ Run Experiment Pipeline</strong> or{' '}
                  <strong>Step 1</strong> to inspect real REST calls.
                </div>
              ) : (
                <div className="viz-logs-list" role="list" aria-label="Execution API call logs">
                  {apiLogs.map(log => {
                    const isOpen = Boolean(expandedLogIds[log.id]);
                    return (
                      <div key={log.id} className={`viz-log-item${log.ok ? ' ok' : ' err'}`} role="listitem">
                        <div className="viz-log-row">
                          <div className="flex items-center gap-2 flex-wrap">
                            <span className={`badge ${log.ok ? 'badge-success' : 'badge-danger'} mono`}>
                              {log.method} {log.status}
                            </span>
                            <code className="mono text-sm">{log.endpoint}</code>
                            <span className="text-xs text-tertiary mono">{formatMs(log.durationMs)}</span>
                            <span className="text-xs text-tertiary">{log.timestamp}</span>
                          </div>
                          <button
                            type="button"
                            className="btn btn-ghost btn-sm"
                            aria-expanded={isOpen}
                            onClick={() =>
                              setExpandedLogIds(prev => ({ ...prev, [log.id]: !prev[log.id] }))
                            }
                          >
                            {isOpen ? 'Hide Payload ▲' : 'Inspect Payload ▼'}
                          </button>
                        </div>
                        {isOpen && (
                          <div className="viz-io-grid mt-3">
                            {log.requestPayload !== undefined && (
                              <SyntaxJson label="Request Payload" data={log.requestPayload} maxHeight={200} />
                            )}
                            <SyntaxJson label="Response Payload" data={log.responsePayload} maxHeight={220} />
                          </div>
                        )}
                      </div>
                    );
                  })}
                </div>
              )}

              {sr && (
                <div className="text-xs text-tertiary mt-4">
                  Experiment integrity hash: <code className="mono">{sr.integrity_hash ?? '—'}</code> · Result digest:{' '}
                  <code className="mono">{sr.result_digest ?? '—'}</code> · Latest gap summary:{' '}
                  <code className="mono">{formatValue(sr.worst_gap)}</code>
                </div>
              )}
            </CardBody>
          </Card>
        )}
      </div>
    </main>
  );
}
