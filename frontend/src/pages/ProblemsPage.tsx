import { useState, useEffect } from 'react';
import { useParams, Link } from 'react-router-dom';
import { problemsApi, getErrorMessage } from '../api';
import type { ProblemMetadata } from '../types';
import {
  Breadcrumb,
  Card,
  CardBody,
  CardFooter,
  CardHeader,
  DataTable,
  EmptyState,
  ErrorState,
  LoadingPage,
  ObjectiveBadge,
} from '../components/Shared';

export function ProblemsPage() {
  const [problems, setProblems] = useState<ProblemMetadata[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState('');
  const [objectiveFilter, setObjectiveFilter] = useState<'ALL' | 'MINIMIZE' | 'MAXIMIZE'>('ALL');

  const load = () => {
    setLoading(true);
    setError('');
    problemsApi.list()
      .then(setProblems)
      .catch(e => setError(getErrorMessage(e)))
      .finally(() => setLoading(false));
  };

  useEffect(() => {
    let active = true;
    problemsApi.list()
      .then(data => { if (active) setProblems(data); })
      .catch(e => { if (active) setError(getErrorMessage(e)); })
      .finally(() => { if (active) setLoading(false); });
    return () => { active = false; };
  }, []);

  if (loading) return <LoadingPage message="Loading problem catalogue…" />;
  if (error) {
    return (
      <main id="main-content" className="page-content">
        <div className="container">
          <ErrorState message={error} onRetry={load} />
        </div>
      </main>
    );
  }

  const filtered = objectiveFilter === 'ALL'
    ? problems
    : problems.filter(p => p.objective === objectiveFilter);

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Problems' }]} />
        <div className="flex items-start justify-between flex-wrap gap-4 mb-6">
          <div>
            <h1 style={{ marginBottom: 'var(--space-1)' }}>Problem Family Catalogue</h1>
            <p className="text-secondary text-sm">
              Supported algorithmic families paired with their greedy heuristics and independent exact oracles.
            </p>
          </div>
          <div className="flex gap-2" role="group" aria-label="Filter by objective">
            {(['ALL', 'MINIMIZE', 'MAXIMIZE'] as const).map(obj => (
              <button
                key={obj}
                type="button"
                className={`btn btn-sm ${objectiveFilter === obj ? 'btn-primary' : 'btn-secondary'}`}
                onClick={() => setObjectiveFilter(obj)}
              >
                {obj === 'ALL' ? 'All Objectives' : obj}
              </button>
            ))}
          </div>
        </div>

        {filtered.length === 0 ? (
          <EmptyState
            icon="📚"
            title="No problem families match"
            message="Reset objective filtering to view all supported problem families."
          />
        ) : (
          <div style={{ display: 'flex', flexDirection: 'column', gap: 'var(--space-4)' }}>
            {filtered.map(p => (
              <article key={p.id} className="card" aria-labelledby={`problem-${p.id}-heading`}>
                <CardHeader>
                  <div>
                    <div className="flex items-center gap-3 mb-1">
                      <ObjectiveBadge objective={p.objective} />
                      <code className="mono text-xs text-tertiary">{p.id}</code>
                    </div>
                    <h2 id={`problem-${p.id}-heading`}>{p.name}</h2>
                  </div>
                  <Link
                    to={`/problems/${p.id}`}
                    className="btn btn-secondary btn-sm"
                    aria-label={`View details for ${p.name}`}
                  >
                    Details →
                  </Link>
                </CardHeader>
                <CardBody>
                  <p className="text-secondary mb-4">{p.description}</p>
                  <div className="solution-grid">
                    <div>
                      <h3 className="mb-3">Greedy Strategies</h3>
                      <div className="flex flex-col gap-2">
                        {p.strategies.map(s => (
                          <div key={s.id} className="instance-row" style={{ alignItems: 'center', justifyContent: 'space-between' }}>
                            <span className="text-sm">{s.name}</span>
                            {s.default && <span className="badge badge-primary">Default</span>}
                          </div>
                        ))}
                      </div>
                    </div>

                    <div>
                      <h3 className="mb-3">Ground-Truth Oracles</h3>
                      <div className="flex flex-col gap-2">
                        {p.oracles.map(o => (
                          <div key={o.id} className="instance-row" style={{ alignItems: 'center', justifyContent: 'space-between' }}>
                            <span className="text-sm">{o.name}</span>
                            <div className="flex gap-2">
                              <span className="badge badge-success">{o.confidence}</span>
                              {o.default && <span className="badge badge-primary">Default</span>}
                            </div>
                          </div>
                        ))}
                      </div>
                    </div>
                  </div>
                </CardBody>
                <CardFooter>
                  <Link
                    to="/experiments/new"
                    className="btn btn-primary btn-sm"
                    aria-label={`Create experiment for ${p.name}`}
                  >
                    + Run Experiment on This Problem
                  </Link>
                </CardFooter>
              </article>
            ))}
          </div>
        )}
      </div>
    </main>
  );
}

export function ProblemDetailPage() {
  const { problemId } = useParams<{ problemId: string }>();
  const [problem, setProblem] = useState<ProblemMetadata | null>(null);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState('');

  useEffect(() => {
    if (!problemId) return;
    let active = true;
    problemsApi.get(problemId)
      .then(data => { if (active) { setProblem(data); setError(''); } })
      .catch(e => { if (active) setError(getErrorMessage(e)); })
      .finally(() => { if (active) setLoading(false); });
    return () => { active = false; };
  }, [problemId]);

  if (loading) return <LoadingPage message="Loading problem details…" />;
  if (error) {
    return (
      <main id="main-content" className="page-content">
        <div className="container">
          <ErrorState message={error} />
        </div>
      </main>
    );
  }
  if (!problem) return null;

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb
          items={[
            { label: 'Problems', to: '/problems' },
            { label: problem.name },
          ]}
        />

        <div className="flex items-center gap-3 mb-3">
          <ObjectiveBadge objective={problem.objective} />
          <code className="mono text-xs text-tertiary">{problem.id}</code>
        </div>
        <h1 style={{ marginBottom: 'var(--space-2)' }}>{problem.name}</h1>
        <p className="text-secondary mb-6">{problem.description}</p>

        <div className="solution-grid mb-6">
          <Card>
            <CardHeader><h2>Greedy Strategies</h2></CardHeader>
            <DataTable ariaLabel="Available greedy strategies">
              <thead>
                <tr>
                  <th scope="col">Strategy</th>
                  <th scope="col">ID</th>
                  <th scope="col">Default</th>
                </tr>
              </thead>
              <tbody>
                {problem.strategies.map(s => (
                  <tr key={s.id}>
                    <td>{s.name}</td>
                    <td className="mono text-sm">{s.id}</td>
                    <td>{s.default ? <span className="badge badge-primary">Default</span> : '—'}</td>
                  </tr>
                ))}
              </tbody>
            </DataTable>
          </Card>

          <Card>
            <CardHeader><h2>Ground-Truth Oracles</h2></CardHeader>
            <DataTable ariaLabel="Available oracles">
              <thead>
                <tr>
                  <th scope="col">Oracle</th>
                  <th scope="col">Confidence</th>
                  <th scope="col">Default</th>
                </tr>
              </thead>
              <tbody>
                {problem.oracles.map(o => (
                  <tr key={o.id}>
                    <td>{o.name}</td>
                    <td><span className="badge badge-success">{o.confidence}</span></td>
                    <td>{o.default ? <span className="badge badge-primary">Default</span> : '—'}</td>
                  </tr>
                ))}
              </tbody>
            </DataTable>
          </Card>
        </div>

        <Link to="/experiments/new" className="btn btn-primary">
          + Run Experiment on {problem.name}
        </Link>
      </div>
    </main>
  );
}
