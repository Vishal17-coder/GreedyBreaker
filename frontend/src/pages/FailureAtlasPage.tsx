import { useEffect, useState } from 'react';
import { Link, useSearchParams } from 'react-router-dom';
import { experimentsApi } from '../api';
import { Badge, Breadcrumb, Card, CardBody, CardHeader, CodeBlock, StatTile } from '../components/Shared';
import { PROBLEM_LABELS } from '../types';
import type { ExperimentSummary, ProblemType } from '../types';

type AtlasCategory = 'ALL' | 'FAILURE' | 'OPTIMAL' | 'APPROX';

interface AtlasEntry {
  id: string;
  title: string;
  problemType: ProblemType;
  strategyId: string;
  category: 'FAILURE' | 'OPTIMAL' | 'APPROX';
  greedySummary: string;
  optimalSummary: string;
  reason: string;
  witnessExample: unknown;
}

const ATLAS_ENTRIES: AtlasEntry[] = [
  {
    id: 'coin-134',
    title: 'Synthetic Non-Canonical Coin Trap {1, 3, 4}',
    problemType: 'coin_change',
    strategyId: 'largest_denomination_first',
    category: 'FAILURE',
    greedySummary: '3 coins (4 + 1 + 1)',
    optimalSummary: '2 coins (3 + 3)',
    reason: 'Violates Kozen-Zaks canonicality below c_{n-1}+c_n = 7; greedy overcommits to 4 leaving 2.',
    witnessExample: { denominations: [1, 3, 4], target: 6 },
  },
  {
    id: 'coin-gbp-pre1971',
    title: 'Pre-Decimal UK Shilling/Crown System (48d)',
    problemType: 'coin_change',
    strategyId: 'largest_denomination_first',
    category: 'FAILURE',
    greedySummary: '3 coins (30 + 12 + 6)',
    optimalSummary: '2 coins (24 + 24)',
    reason: 'Historical UK coinage {1,3,6,12,24,30,60} lacked submodular divisibility across 24d florin and 30d half-crown.',
    witnessExample: { denominations: [1, 3, 6, 12, 24, 30, 60], target: 48 },
  },
  {
    id: 'knapsack-density-trap',
    title: '0/1 Knapsack Density-Ratio Trap',
    problemType: 'knapsack_01',
    strategyId: 'value_density_descending',
    category: 'FAILURE',
    greedySummary: 'Value 2 (Item 1: w=1, v=2)',
    optimalSummary: 'Value 100 (Item 2: w=100, v=100)',
    reason: 'Taking tiny high-density item (density 2.0) consumes capacity 1/100, stranding capacity 99 and blocking weight-100 item.',
    witnessExample: { capacity: 100, items: [{ id: 1, value: 2, weight: 1 }, { id: 2, value: 100, weight: 100 }] },
  },
  {
    id: 'knapsack-half-approx',
    title: '0/1 Knapsack 1/2-Approximation Guarantee Rescue',
    problemType: 'knapsack_01',
    strategyId: 'density_or_best_item',
    category: 'APPROX',
    greedySummary: 'Value 100 (>= 0.5 * OPT)',
    optimalSummary: 'Value 100',
    reason: 'Taking max(density pass, best single feasible item) provably bounds OPT / Greedy <= 2.0 across all capacities.',
    witnessExample: { capacity: 100, items: [{ id: 1, value: 2, weight: 1 }, { id: 2, value: 100, weight: 100 }] },
  },
  {
    id: 'activity-shortest-bridge',
    title: 'Activity Selection Shortest-Interval Bridge Trap',
    problemType: 'activity_selection',
    strategyId: 'shortest_interval',
    category: 'FAILURE',
    greedySummary: '1 activity [3, 5]',
    optimalSummary: '2 activities ([0, 4], [4, 8])',
    reason: 'A short middle interval crossing two contiguous compatible intervals blocks both halves simultaneously.',
    witnessExample: { activities: [{ id: 1, start: 0, finish: 4 }, { id: 2, start: 3, finish: 5 }, { id: 3, start: 4, finish: 8 }] },
  },
  {
    id: 'activity-eft-matroid',
    title: 'Earliest-Finish-Time Matroid Exchange Property',
    problemType: 'activity_selection',
    strategyId: 'earliest_finish_time',
    category: 'OPTIMAL',
    greedySummary: 'Matches Exact Interval DP',
    optimalSummary: 'Always Optimal',
    reason: 'Exchange argument shows the earliest-finishing compatible interval leaves maximal remaining timeline.',
    witnessExample: { strategy: 'earliest_finish_time', oracle: 'dp_exact' },
  },
  {
    id: 'huffman-shannon-fano',
    title: 'Shannon-Fano Top-Down Split Failure vs Huffman',
    problemType: 'huffman_coding',
    strategyId: 'shannon_fano',
    category: 'FAILURE',
    greedySummary: 'Expected length 226',
    optimalSummary: 'Expected length 225',
    reason: 'Top-down greedy frequency bisection assigns unequal code depths on {36, 18, 16, 15, 15}; bottom-up Huffman matches Subset DP.',
    witnessExample: { symbols: [36, 18, 16, 15, 15] },
  },
  {
    id: 'set-cover-chvatal',
    title: 'Set Cover Chvatal Overlap Trap',
    problemType: 'set_cover',
    strategyId: 'max_newly_covered',
    category: 'FAILURE',
    greedySummary: '3 subsets ({S3, S1, S2})',
    optimalSummary: '2 subsets ({S1, S2})',
    reason: 'Picking largest subset S3={0,1,2,3} covers 4 elements greedily, leaving {4,5} split across both optimal halves.',
    witnessExample: { universe_size: 6, subsets: [{ id: 1, els: [0, 2, 4] }, { id: 2, els: [1, 3, 5] }, { id: 3, els: [0, 1, 2, 3] }] },
  },
  {
    id: 'bin-packing-ffd-6',
    title: 'Bin Packing Universal Decreasing Trap (6 Items)',
    problemType: 'bin_packing',
    strategyId: 'first_fit_decreasing',
    category: 'FAILURE',
    greedySummary: '3 bins (Next/First/FFD/BFD all 3)',
    optimalSummary: '2 bins ({5,3,2} and {4,4,2})',
    reason: 'FFD/BFD pair 5+4=9 leaving slack 1, breaking the exact two-bin partition [5,3,2] and [4,4,2] at capacity 10.',
    witnessExample: { bin_capacity: 10, items: [5, 4, 4, 3, 2, 2] },
  },
];

export function FailureAtlasPage() {
  const [searchParams, setSearchParams] = useSearchParams();
  const initialFamily = (searchParams.get('family') as ProblemType | 'ALL') || 'ALL';
  const initialCat = (searchParams.get('category') as AtlasCategory) || 'ALL';

  const [familyFilter, setFamilyFilter] = useState<string>(initialFamily);
  const [categoryFilter, setCategoryFilter] = useState<AtlasCategory>(initialCat);
  const [query, setQuery] = useState('');
  const [liveRuns, setLiveRuns] = useState<ExperimentSummary[]>([]);

  useEffect(() => {
    let active = true;
    experimentsApi
      .list({ size: 20, direction: 'desc' })
      .then(page => {
        if (active) {
          setLiveRuns((page.content ?? []).filter(e => e.has_counterexample));
        }
      })
      .catch(() => {
        // Optional live overlay; Atlas entries always remain available offline
      });
    return () => {
      active = false;
    };
  }, []);

  const updateFilters = (nextFamily: string, nextCat: AtlasCategory) => {
    setFamilyFilter(nextFamily);
    setCategoryFilter(nextCat);
    const params = new URLSearchParams();
    if (nextFamily !== 'ALL') params.set('family', nextFamily);
    if (nextCat !== 'ALL') params.set('category', nextCat);
    setSearchParams(params, { replace: true });
  };

  const filtered = ATLAS_ENTRIES.filter(entry => {
    if (familyFilter !== 'ALL' && entry.problemType !== familyFilter) return false;
    if (categoryFilter !== 'ALL' && entry.category !== categoryFilter) return false;
    if (query.trim()) {
      const q = query.trim().toLowerCase();
      return (
        entry.title.toLowerCase().includes(q) ||
        entry.reason.toLowerCase().includes(q) ||
        entry.strategyId.toLowerCase().includes(q)
      );
    }
    return true;
  });

  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Overview', to: '/' }, { label: 'Failure Atlas' }]} />

        <div className="page-header mb-6">
          <div>
            <span className="badge badge-primary mb-2">Canonical Witness Compendium</span>
            <h1>Greedy Failure &amp; Optimality Atlas</h1>
            <p className="text-secondary mt-1">
              Browse minimal counterexamples and optimal matroid structures across all 7 problem families, with direct permalinks and 1-click guided reproduction.
            </p>
          </div>
        </div>

        <div className="metric-grid mb-6">
          <StatTile label="Catalogued Archetypes" value={ATLAS_ENTRIES.length} tone="primary" />
          <StatTile label="Failure Witnesses" value={ATLAS_ENTRIES.filter(e => e.category === 'FAILURE').length} tone="warn" />
          <StatTile label="Live Discovered Runs" value={liveRuns.length} tone="success" note="From connected backend DB" />
        </div>

        <Card className="mb-6">
          <CardBody>
            <div className="metric-grid">
              <div>
                <label htmlFor="atlas-family" className="form-label">Filter Problem Family</label>
                <select
                  id="atlas-family"
                  className="form-input"
                  value={familyFilter}
                  onChange={e => updateFilters(e.target.value, categoryFilter)}
                >
                  <option value="ALL">All 7 Problem Families</option>
                  {Object.entries(PROBLEM_LABELS).map(([k, lbl]) => (
                    <option key={k} value={k}>{lbl}</option>
                  ))}
                </select>
              </div>
              <div>
                <label htmlFor="atlas-category" className="form-label">Behavior Classification</label>
                <select
                  id="atlas-category"
                  className="form-input"
                  value={categoryFilter}
                  onChange={e => updateFilters(familyFilter, e.target.value as AtlasCategory)}
                >
                  <option value="ALL">All Classifications</option>
                  <option value="FAILURE">Breaks Greedy</option>
                  <option value="APPROX">Bounded Approx Guarantee</option>
                  <option value="OPTIMAL">Optimal / Matroid Structure</option>
                </select>
              </div>
              <div>
                <label htmlFor="atlas-search" className="form-label">Search Title / Strategy</label>
                <input
                  id="atlas-search"
                  className="form-input"
                  value={query}
                  onChange={e => setQuery(e.target.value)}
                  placeholder="e.g. Chvatal, FFD, 1/2-approx..."
                />
              </div>
            </div>
          </CardBody>
        </Card>

        <div className="quick-grid mb-6">
          {filtered.map(entry => (
            <Card key={entry.id}>
              <CardHeader>
                <div>
                  <Badge
                    variant={
                      entry.category === 'FAILURE'
                        ? 'counterexample'
                        : entry.category === 'OPTIMAL'
                          ? 'success'
                          : 'primary'
                    }
                  >
                    {entry.category}
                  </Badge>
                  <h2 className="mt-2" style={{ fontSize: 16 }}>{entry.title}</h2>
                </div>
              </CardHeader>
              <CardBody>
                <div className="text-xs text-tertiary mono mb-2">
                  {PROBLEM_LABELS[entry.problemType]} · strategy={entry.strategyId}
                </div>
                <p className="text-sm text-secondary mb-3">{entry.reason}</p>
                <div className="flex flex-col gap-1 text-xs mb-3">
                  <div><strong>Greedy:</strong> <span className="mono">{entry.greedySummary}</span></div>
                  <div><strong>Optimal:</strong> <span className="mono">{entry.optimalSummary}</span></div>
                </div>
                <CodeBlock label="Minimal Witness Data" code={JSON.stringify(entry.witnessExample, null, 2)} />
                <div className="flex gap-2 mt-3 flex-wrap">
                  <Link
                    to={`/experiments/new?problem=${entry.problemType}&strategy=${entry.strategyId}`}
                    className="btn btn-primary btn-sm"
                  >
                    Launch Guided Search →
                  </Link>
                  <Link
                    to={`/atlas?family=${entry.problemType}`}
                    className="btn btn-ghost btn-sm"
                  >
                    Permalink
                  </Link>
                </div>
              </CardBody>
            </Card>
          ))}
        </div>

        {liveRuns.length > 0 && (
          <Card>
            <CardHeader><h2>Live Counterexamples in Database</h2></CardHeader>
            <CardBody>
              <div className="flex flex-col gap-2">
                {liveRuns.map(run => (
                  <Link
                    key={run.id}
                    to={`/experiments/${run.id}?tab=counterexample`}
                    className="instance-row"
                    style={{ justifyContent: 'space-between', alignItems: 'center' }}
                  >
                    <div>
                      <div className="font-semibold">{run.name}</div>
                      <div className="text-xs text-tertiary mono">
                        {PROBLEM_LABELS[run.problem_type]} · {run.id}
                      </div>
                    </div>
                    <Badge variant="counterexample">Inspect Witness →</Badge>
                  </Link>
                ))}
              </div>
            </CardBody>
          </Card>
        )}
      </div>
    </main>
  );
}
