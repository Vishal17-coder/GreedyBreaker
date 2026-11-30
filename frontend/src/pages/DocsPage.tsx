import { Breadcrumb, Card, CardBody, CardHeader, CodeBlock } from '../components/Shared';

const DEMO_DOCKER_CMD = `docker compose up --build\n# Open http://localhost:8080`;

const SAMPLE_EXPERIMENT_REQ = `{
  "name": "Coin Change Break {1,3,4}",
  "problem_type": "coin_change",
  "strategy_id": "largest_denomination_first",
  "oracle_id": "dp_exact",
  "mode": "ANY",
  "strategy": "EXHAUSTIVE",
  "random_seed": 42,
  "max_candidates": 200,
  "max_time_ms": 5000,
  "search_space": {
    "denomination_count": { "min": 3, "max": 3 },
    "denomination_range": { "min": 1, "max": 4 },
    "target_range": { "min": 6, "max": 6 }
  }
}`;

export function DocsPage() {
  return (
    <main id="main-content" className="page-content">
      <div className="container">
        <Breadcrumb items={[{ label: 'Documentation' }]} />
        <div className="page-header">
          <h1>Documentation &amp; Scientific Methodology</h1>
          <p className="text-secondary">
            Technical reference for Greedy Breaker: independent exact oracles, honest coverage semantics, replay forensics, and Docker execution.
          </p>
        </div>

        <div className="flex flex-col gap-6">
          <Card>
            <CardHeader><h2>1. Core Discovery Pipeline</h2></CardHeader>
            <CardBody>
              <ol style={{ paddingLeft: '20px', lineHeight: '24px' }} className="text-secondary">
                <li><strong>Bounded Generation:</strong> Streaming exhaustive enumeration or seeded randomized/guided sampling over explicit bounds.</li>
                <li><strong>Independent Exact Oracle:</strong> Computes exact optima without sharing or delegating to the heuristic under test.</li>
                <li><strong>Delta-Debugging Minimization:</strong> Iteratively removes elements to isolate a 1-minimal failing witness.</li>
                <li><strong>Forensic Replay Trace:</strong> Captures every greedy choice step and pinpoints the exact divergence index.</li>
                <li><strong>SHA-256 Integrity &amp; Digest Audit:</strong> Verifies deterministic config + witness digests in both C++ and Java.</li>
              </ol>
            </CardBody>
          </Card>

          <Card>
            <CardHeader><h2>2. One-Command Demo Quick Start</h2></CardHeader>
            <CardBody>
              <CodeBlock label="Docker Compose Launch" code={DEMO_DOCKER_CMD} />
            </CardBody>
          </Card>

          <Card>
            <CardHeader><h2>3. Example API Experiment Request</h2></CardHeader>
            <CardBody>
              <CodeBlock label="POST /api/v1/experiments" code={SAMPLE_EXPERIMENT_REQ} />
            </CardBody>
          </Card>
        </div>
      </div>
    </main>
  );
}
