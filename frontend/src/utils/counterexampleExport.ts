import type { CounterexampleDTO, ExperimentDetail } from '../types';

const LATEX_ESCAPE_MAP: Record<string, string> = {
  '\\': '\\textbackslash{}',
  _: '\\_',
  '{': '\\{',
  '}': '\\}',
  $: '\\$',
  '&': '\\&',
  '#': '\\#',
  '%': '\\%',
  '^': '\\textasciicircum{}',
  '~': '\\textasciitilde{}',
};

function escapeLatex(value: string): string {
  return value
    .replace(/[\r\n]+/g, ' ')
    .replace(/[\\_{}$&#%^~]/g, (ch) => LATEX_ESCAPE_MAP[ch] ?? ch);
}

function escapeCppStringLiteral(value: string): string {
  return value
    .replace(/\\/g, '\\\\')
    .replace(/"/g, '\\"')
    .replace(/\r/g, '\\r')
    .replace(/\n/g, '\\n');
}

export function buildCounterexampleJsonExport(
  experiment: ExperimentDetail,
  cx: CounterexampleDTO
): string {
  return JSON.stringify(
    {
      schema_version: '2.0',
      experiment_id: experiment.id,
      experiment_name: experiment.name,
      problem_type: experiment.problem_type,
      strategy_id: experiment.configuration?.strategy_id ?? 'default',
      oracle_id: experiment.configuration?.oracle_id ?? 'default',
      minimality_status: cx.minimality_status,
      minimal_instance: cx.minimal_instance,
      final_verification: cx.final_verification,
      integrity_hash: experiment.summary?.integrity_hash ?? null,
      result_digest: experiment.summary?.result_digest ?? null,
    },
    null,
    2
  );
}

export function buildCounterexampleLatexExport(
  experiment: ExperimentDetail,
  cx: CounterexampleDTO
): string {
  const v = cx.final_verification;
  const jsonStr = JSON.stringify(cx.minimal_instance);
  const safeName = escapeLatex(experiment.name);
  const safeId = escapeLatex(experiment.id);
  const safeProblem = escapeLatex(experiment.problem_type);
  const safeStrategy = escapeLatex(experiment.configuration?.strategy_id ?? 'default');
  const safeOracle = escapeLatex(experiment.configuration?.oracle_id ?? 'default');
  const safeWitness = escapeLatex(jsonStr);

  return [
    '% GreedyBreaker Counterexample Witness',
    `% Experiment: ${safeId} (${safeProblem})`,
    '\\begin{figure}[htbp]',
    '  \\centering',
    '  \\begin{tabular}{ll}',
    '    \\hline',
    `    Problem Family & \\texttt{${safeProblem}} \\\\`,
    `    Greedy Strategy & \\texttt{${safeStrategy}} \\\\`,
    `    Exact Oracle & \\texttt{${safeOracle}} \\\\`,
    `    Greedy Value & ${v ? v.greedy_value : 'N/A'} \\\\`,
    `    Optimal Value & ${v ? v.optimal_value : 'N/A'} \\\\`,
    `    Absolute Gap & ${v ? v.absolute_gap : 'N/A'} \\\\`,
    '    \\hline',
    '  \\end{tabular}',
    `  \\caption{Minimal witness for ${safeName}: \\texttt{${safeWitness}}}`,
    '\\end{figure}',
  ].join('\n');
}

export function buildCounterexampleGoogleTestExport(
  experiment: ExperimentDetail,
  cx: CounterexampleDTO
): string {
  const prob = escapeCppStringLiteral(experiment.problem_type);
  const strat = escapeCppStringLiteral(experiment.configuration?.strategy_id ?? 'default');
  const oracle = escapeCppStringLiteral(experiment.configuration?.oracle_id ?? 'default');
  const rawJson = JSON.stringify(cx.minimal_instance);
  const v = cx.final_verification;

  let delim = 'GBJSON';
  while (rawJson.includes(`)${delim}`)) {
    delim += '_X';
  }

  return [
    '#include <gtest/gtest.h>',
    '#include "greedybreaker/forensics/forensics.hpp"',
    '',
    `TEST(ExportedCounterexampleTest, Regression_${experiment.problem_type.replace(/[^a-zA-Z0-9]/g, '_')}) {`,
    `    const auto instance = nlohmann::json::parse(R"${delim}(${rawJson})${delim}");`,
    '    const auto report = greedybreaker::forensics::ForensicAnalyzer::analyze_instance(',
    `        "${prob}",`,
    '        instance,',
    `        "${strat}",`,
    `        "${oracle}",`,
    '        "Exported minimal counterexample witness"',
    '    );',
    `    ASSERT_EQ(report.problem_type, "${prob}");`,
    ...(v
      ? [
          `    EXPECT_DOUBLE_EQ(report.verification.greedy_value, ${v.greedy_value});`,
          `    EXPECT_DOUBLE_EQ(report.verification.optimal_value, ${v.optimal_value});`,
          '    EXPECT_TRUE(report.verification.is_counterexample);',
        ]
      : ['    EXPECT_GE(report.divergence_step_index, 0);']),
    '}',
  ].join('\n');
}
