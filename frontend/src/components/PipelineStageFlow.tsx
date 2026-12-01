import { useState } from 'react';
import { SyntaxJson } from './SyntaxJson';
import type { PipelineStageId, StageNodeModel } from '../utils/visualizerModel';

export function PipelineStageFlow({
  stages,
  selectedStageId,
  onSelectStage,
  onPrevStage,
  onNextStage,
  stepActionLabel,
  onStepAction,
  busy,
  hasStarted,
}: {
  stages: StageNodeModel[];
  selectedStageId: PipelineStageId;
  onSelectStage: (id: PipelineStageId) => void;
  onPrevStage: () => void;
  onNextStage: () => void;
  stepActionLabel: string | null;
  onStepAction?: () => void;
  busy: boolean;
  hasStarted: boolean;
}) {
  const [techExpanded, setTechExpanded] = useState(false);

  const selectedIndex = Math.max(0, stages.findIndex(s => s.id === selectedStageId));
  const activeStage = stages[selectedIndex] ?? stages[0];

  return (
    <section className="card mb-6" aria-label="Implementation execution pipeline visualizer">
      <div className="card-header">
        <div>
          <h2 style={{ marginBottom: 2 }}>8-Stage Execution Pipeline</h2>
          <p className="text-secondary text-sm">
            Click any stage node or step through the live Spring Boot &amp; C++20 execution lifecycle.
          </p>
        </div>

        <div className="flex items-center gap-2 flex-wrap">
          <button
            type="button"
            className="btn btn-secondary btn-sm"
            disabled={selectedIndex <= 0}
            onClick={onPrevStage}
            aria-label="Previous pipeline stage"
          >
            ← Prev Stage
          </button>
          <button
            type="button"
            className="btn btn-secondary btn-sm"
            disabled={selectedIndex >= stages.length - 1}
            onClick={onNextStage}
            aria-label="Next pipeline stage"
          >
            Next Stage →
          </button>
          {stepActionLabel && onStepAction && (
            <button
              type="button"
              className="btn btn-primary btn-sm"
              disabled={busy}
              onClick={onStepAction}
              data-testid="pipeline-step-execute"
            >
              {busy ? 'Executing…' : stepActionLabel}
            </button>
          )}
        </div>
      </div>

      <div className="card-body">
        {/* Visual Stage Pipeline */}
        <div className="viz-pipeline-grid" role="list" aria-label="Execution stages">
          {stages.map((stage, idx) => {
            const isSelected = stage.id === activeStage.id;
            return (
              <div key={stage.id} className="viz-pipeline-cell" role="listitem">
                <button
                  type="button"
                  onClick={() => onSelectStage(stage.id)}
                  className={`viz-stage-node status-${stage.status}${isSelected ? ' selected' : ''}`}
                  aria-current={isSelected ? 'step' : undefined}
                  data-testid={`pipeline-node-${stage.id}`}
                >
                  <div className="viz-stage-top">
                    <span className="viz-stage-code mono">{stage.code}</span>
                    <span className={`viz-stage-pill status-${stage.status}`}>
                      {stage.status === 'running' && <span className="viz-pulse-dot" aria-hidden="true" />}
                      {stage.statusLabel}
                    </span>
                  </div>
                  <div className="viz-stage-title">{stage.title}</div>
                  <div className="viz-stage-meta">
                    <span className="mono">{stage.durationText ?? (hasStarted ? '—' : 'Ready')}</span>
                  </div>
                </button>
                {idx < stages.length - 1 && (
                  <div
                    className={`viz-stage-connector status-${stage.status}`}
                    aria-hidden="true"
                  >
                    →
                  </div>
                )}
              </div>
            );
          })}
        </div>

        {/* Active Stage Detailed Inspector */}
        <div
          className={`viz-inspector status-${activeStage.status}`}
          role="region"
          aria-label={`Stage ${activeStage.code}: ${activeStage.title}`}
        >
          <div className="viz-inspector-head">
            <div>
              <div className="flex items-center gap-2 flex-wrap mb-1">
                <span className="badge badge-neutral mono">Stage {activeStage.code} / 08</span>
                <span className={`viz-stage-pill status-${activeStage.status}`}>{activeStage.statusLabel}</span>
                {activeStage.durationText && (
                  <span className="badge badge-primary mono">⏱ {activeStage.durationText}</span>
                )}
              </div>
              <h3 style={{ margin: '4px 0 2px' }}>{activeStage.title}</h3>
              <p className="text-secondary text-sm">{activeStage.summaryText}</p>
            </div>
            <button
              type="button"
              className="btn btn-secondary btn-sm"
              aria-expanded={techExpanded}
              onClick={() => setTechExpanded(e => !e)}
              data-testid="toggle-stage-tech"
            >
              {techExpanded ? 'Hide Technical Details ▲' : 'Show Technical Details ▼'}
            </button>
          </div>

          <div className="viz-explanation-box">
            <strong>How this stage works:</strong> {activeStage.explanation}
            <div className="text-xs text-tertiary mono" style={{ marginTop: 4 }}>
              Interface: {activeStage.endpointHint}
            </div>
          </div>

          <div className="viz-io-grid">
            <SyntaxJson
              label={activeStage.inputLabel}
              data={activeStage.inputData}
              maxHeight={240}
            />
            <SyntaxJson
              label={activeStage.outputLabel}
              data={activeStage.outputData}
              maxHeight={240}
            />
          </div>

          {techExpanded && (
            <div className="viz-tech-drawer" data-testid="stage-tech-drawer">
              <h4 style={{ fontSize: '13px', marginBottom: 8 }}>Implementation Notes &amp; Observable Boundaries</h4>
              <ul className="viz-notes-list">
                {activeStage.technicalNotes.map((note, idx) => (
                  <li key={idx}>{note}</li>
                ))}
              </ul>
            </div>
          )}
        </div>
      </div>
    </section>
  );
}
