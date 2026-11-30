import type { CounterexampleDTO, ExperimentDetail } from '../types';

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
  const safeName = experiment.name.replace(/[_{}$&#%]/g, '\\$&');
  return [
    '% GreedyBreaker Counterexample Witness',
    `% Experiment: ${experiment.id} (${experiment.problem_type})`,
    '\\begin{figure}[htbp]',
    '  \\centering',
    '  \\begin{tabular}{ll}',
    '    \\hline',
    `    Problem Family & \\texttt{${experiment.problem_type.replace(/_/g, '\\_')}} \\\\`,
    `    Greedy Strategy & \\texttt{${(experiment.configuration?.strategy_id ?? 'default').replace(/_/g, '\\_')}} \\\\`,
    `    Exact Oracle & \\texttt{${(experiment.configuration?.oracle_id ?? 'default').replace(/_/g, '\\_')}} \\\\`,
    `    Greedy Value & ${v ? v.greedy_value : 'N/A'} \\\\`,
    `    Optimal Value & ${v ? v.optimal_value : 'N/A'} \\\\`,
    `    Absolute Gap & ${v ? v.absolute_gap : 'N/A'} \\\\`,
    '    \\hline',
    '  \\end{tabular}',
    `  \\caption{Minimal witness for ${safeName}: \\texttt{${jsonStr.replace(/[_{}$&#%]/g, '\\$&')}}}`,
    '\\end{figure}',
  ].join('\n');
}

export function buildCounterexampleGoogleTestExport(
  experiment: ExperimentDetail,
  cx: CounterexampleDTO
): string {
  const prob = experiment.problem_type;
  const strat = experiment.configuration?.strategy_id ?? 'default';
  const oracle = experiment.configuration?.oracle_id ?? 'default';
  const rawJson = JSON.stringify(cx.minimal_instance);
  const v = cx.final_verification;

  return [
    '#include <gtest/gtest.h>',
    '#include "greedybreaker/forensics/forensics.hpp"',
    '',
    `TEST(ExportedCounterexampleTest, Regression_${prob.replace(/[^a-zA-Z0-9]/g, '_')}) {`,
    `    const auto instance = nlohmann::json::parse(R"GBJSON(${rawJson})GBJSON");`,
    '    const auto report = greedybreaker::forensics::ForensicAnalyzer::analyze_instance(',
    `        "${prob}",`,
    '        instance,',
    `        "${strat}",`,
    `        "${oracle}",`,
    '        "Exported minimal counterexample witness"',
    '    );',
    '    ASSERT_EQ(report.problem_type, "' + prob + '");',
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
