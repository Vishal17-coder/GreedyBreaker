import { useState, useEffect, useCallback } from 'react';
import { Link } from 'react-router-dom';
import { experimentsApi, getErrorMessage } from '../api';
import type { ExperimentSummary, ExperimentStatus, ProblemType } from '../types';
import { PROBLEM_LABELS, STATUS_LABELS } from '../types';
import { StatusBadge } from '../components/StatusBadge';
import {
  Breadcrumb,
  Card,
  DataTable,
  ErrorState,
  EmptyState,
  SkeletonCardList,
} from '../components/Shared';
import { formatDate, formatNumber } from '../utils/format';

const ALL_STATUSES: ExperimentStatus[] = [
  'COMPLETED', 'NO_COUNTEREXAMPLE', 'SEARCH_INCOMPLETE',
  'TIMED_OUT', 'FAILED', 'CANCELLED', 'RUNNING', 'QUEUED',
  'CREATED', 'VALID', 'INVALID',
];

const PROBLEM_TYPES: ProblemType[] = [
  'coin_change', 'knapsack_01', 'activity_selection',
  'fractional_knapsack', 'huffman_coding', 'set_cover', 'bin_packing',
];

export function ExperimentsPage() {
  const [experiments, setExperiments] = useState<ExperimentSummary[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState('');
  const [filterStatus, setFilterStatus] = useState<ExperimentStatus | ''>('');
  const [filterProblem, setFilterProblem] = useState<ProblemType | ''>('');
  const [searchQuery, setSearchQuery] = useState('');
  const [page, setPage] = useState(0);
  const [totalPages, setTotalPages] = useState(0);
  const [totalElements, setTotalElements] = useState(0);

  const load = useCallback((showLoading = false) => {
    if (showLoading) setLoading(true);
    experimentsApi.list({
      status: filterStatus || undefined,
      problemType: filterProblem || undefined,
      page,
      size: 20,
      direction: 'desc',
    })
      .then(resp => {
        setExperiments(resp.content ?? []);
        setTotalPages(resp.total_pages ?? resp.totalPages ?? 0);
        setTotalElements(resp.total_elements ?? resp.totalElements ?? 0);
      })
      .catch(e => setError(getErrorMessage(e)))
      .finally(() => setLoading(false));
  }, [filterStatus, filterProblem, page]);

  useEffect(() => {
    let cancelled = false;
    experimentsApi.list({
      status: filterStatus || undefined,
      problemType: filterProblem || undefined,
      page,
      size: 20,
      direction: 'desc',
    })
      .then(resp => {
        if (!cancelled) {
          setExperiments(resp.content ?? []);
          setTotalPages(resp.total_pages ?? resp.totalPages ?? 0);
          setTotalElements(resp.total_elements ?? resp.totalElements ?? 0);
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
  }, [filterStatus, filterProblem, page]);

  if (error) {
    return (
      <main id="main-content" className="page-content">
        <div className="container">
          <ErrorState message={error} onRetry={() => { setError(''); load(true); }} />
        </div>
      </main>
    );
  }

  const normalizedQuery = searchQuery.trim().toLowerCase();
  const visible = normalizedQuery
    ? experiments.filter(e =>
        e.name.toLowerCase().includes(normalizedQuery)
        || e.id.toLowerCase().includes(normalizedQuery)
        || PROBLEM_LABELS[e.problem_type].toLowerCase().includes(normalizedQuery))
    : experiments;

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Experiments' }]} />
        <div className="flex items-center justify-between flex-wrap gap-3 mb-6">
          <div>
            <h1 style={{ marginBottom: 'var(--space-1)' }}>Experiments</h1>
            <p className="text-secondary text-sm">
              {totalElements > 0
                ? `${formatNumber(totalElements)} experiment${totalElements !== 1 ? 's' : ''} recorded`
                : 'No experiments recorded yet'}
            </p>
          </div>
          <Link to="/experiments/new" className="btn btn-primary" id="experiments-new-btn">
            + New Experiment
          </Link>
        </div>

        {/* Filters */}
        <Card className="mb-4">
          <div className="card-body">
            <div className="flex gap-4 items-end flex-wrap">
              <div className="form-group" style={{ flex: 1, minWidth: 200 }}>
                <label className="form-label" htmlFor="filter-search">Search</label>
                <input
                  id="filter-search"
                  type="search"
                  className="input"
                  placeholder="Filter by name or ID…"
                  value={searchQuery}
                  onChange={e => setSearchQuery(e.target.value)}
                />
              </div>

              <div className="form-group" style={{ minWidth: 180 }}>
                <label className="form-label" htmlFor="filter-status">Status</label>
                <select
                  id="filter-status"
                  className="select"
                  value={filterStatus}
                  onChange={e => { setFilterStatus(e.target.value as ExperimentStatus | ''); setPage(0); }}
                >
                  <option value="">All statuses</option>
                  {ALL_STATUSES.map(s => (
                    <option key={s} value={s}>{STATUS_LABELS[s]}</option>
                  ))}
                </select>
              </div>

              <div className="form-group" style={{ minWidth: 190 }}>
                <label className="form-label" htmlFor="filter-problem">Problem Family</label>
                <select
                  id="filter-problem"
                  className="select"
                  value={filterProblem}
                  onChange={e => { setFilterProblem(e.target.value as ProblemType | ''); setPage(0); }}
                >
                  <option value="">All problem families</option>
                  {PROBLEM_TYPES.map(p => (
                    <option key={p} value={p}>{PROBLEM_LABELS[p]}</option>
                  ))}
                </select>
              </div>

              {(filterStatus || filterProblem || searchQuery) && (
                <button
                  type="button"
                  className="btn btn-ghost btn-sm"
                  onClick={() => {
                    setFilterStatus('');
                    setFilterProblem('');
                    setSearchQuery('');
                    setPage(0);
                  }}
                >
                  Clear Filters
                </button>
              )}
            </div>
          </div>
        </Card>

        {loading ? (
          <SkeletonCardList count={4} />
        ) : visible.length === 0 ? (
          <EmptyState
            icon="🔬"
            title="No experiments found"
            message={filterStatus || filterProblem || searchQuery
              ? 'No experiments match the active filters.'
              : 'Launch your first discovery experiment to find or rule out counterexamples.'}
            actions={
              <Link to="/experiments/new" className="btn btn-primary">
                + Create Experiment
              </Link>
            }
          />
        ) : (
          <>
            <Card className="exp-desktop-table">
              <DataTable ariaLabel="Experiment execution history">
                <thead>
                  <tr>
                    <th scope="col">Experiment</th>
                    <th scope="col">Problem Family</th>
                    <th scope="col">Status</th>
                    <th scope="col">Candidates</th>
                    <th scope="col">Created</th>
                    <th scope="col">Actions</th>
                  </tr>
                </thead>
                <tbody>
                  {visible.map(exp => (
                    <tr key={exp.id}>
                      <td>
                        <Link
                          to={`/experiments/${exp.id}`}
                          className="font-semibold"
                          style={{ color: 'var(--color-primary)' }}
                        >
                          {exp.name}
                        </Link>
                        <div className="text-xs text-tertiary mono">{exp.id}</div>
                      </td>
                      <td>
                        <span className="badge badge-neutral">
                          {PROBLEM_LABELS[exp.problem_type] ?? exp.problem_type}
                        </span>
                      </td>
                      <td>
                        <StatusBadge status={exp.status} />
                      </td>
                      <td className="mono text-sm">
                        {formatNumber(exp.instances_evaluated ?? 0)}
                      </td>
                      <td className="text-secondary text-sm">
                        {formatDate(exp.created_at)}
                      </td>
                      <td>
                        <Link to={`/experiments/${exp.id}`} className="btn btn-secondary btn-sm">
                          Inspect →
                        </Link>
                      </td>
                    </tr>
                  ))}
                </tbody>
              </DataTable>
            </Card>

            <div className="exp-mobile-list">
              {visible.map(exp => (
                <Card key={exp.id}>
                  <div className="card-body">
                    <div className="flex items-center justify-between gap-2 mb-2">
                      <span className="badge badge-neutral">{PROBLEM_LABELS[exp.problem_type] ?? exp.problem_type}</span>
                      <StatusBadge status={exp.status} />
                    </div>
                    <Link to={`/experiments/${exp.id}`} className="font-semibold" style={{ display: 'block', marginBottom: 4 }}>
                      {exp.name}
                    </Link>
                    <div className="text-xs text-tertiary mono mb-3">{exp.id} · {formatNumber(exp.instances_evaluated ?? 0)} evals</div>
                    <Link to={`/experiments/${exp.id}`} className="btn btn-secondary btn-sm">
                      Inspect Results →
                    </Link>
                  </div>
                </Card>
              ))}
            </div>

            {totalPages > 1 && (
              <div className="flex items-center justify-between mt-4">
                <span className="text-secondary text-sm">
                  Page {page + 1} of {totalPages}
                </span>
                <div className="flex gap-2">
                  <button
                    type="button"
                    className="btn btn-secondary btn-sm"
                    disabled={page === 0}
                    onClick={() => setPage(p => Math.max(0, p - 1))}
                  >
                    ← Previous
                  </button>
                  <button
                    type="button"
                    className="btn btn-secondary btn-sm"
                    disabled={page >= totalPages - 1}
                    onClick={() => setPage(p => p + 1)}
                  >
                    Next →
                  </button>
                </div>
              </div>
            )}
          </>
        )}
      </div>
    </main>
  );
}
