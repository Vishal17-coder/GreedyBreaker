#include <gtest/gtest.h>
#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/minimization/minimizer.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"

using namespace greedybreaker::forensics;
using namespace greedybreaker::minimization;
using namespace greedybreaker::problems;
using namespace greedybreaker::core;

TEST(ForensicsTest, CoinChangeDivergenceIdentified) {
    CoinChangeInstance inst;
    inst.denominations = {1, 3, 4};
    inst.target = 6;

    auto greedy = CoinChangeProblem::solve_greedy(inst);
    auto oracle = CoinChangeProblem::solve_exact_dp(inst);
    auto ver = verify(CoinChangeProblem::objective(), greedy, oracle);

    nlohmann::json inst_json = inst;
    auto report = ForensicAnalyzer::analyze("coin_change", inst_json, greedy, oracle, ver, "Minimal");

    EXPECT_EQ(report.divergence_step_index, 0); // First step selected coin 4!
    EXPECT_NE(report.critical_greedy_action.find("4"), std::string::npos);
    EXPECT_NE(report.optimal_alternative_action.find("3"), std::string::npos);
    EXPECT_EQ(report.evidence_confidence, "HIGH_CONFIDENCE_EVIDENCE");
    EXPECT_FALSE(report.causal_consequence.empty());
}

TEST(ForensicsTest, Knapsack01DivergenceIdentified) {
    Knapsack01Instance inst;
    inst.capacity = 50;
    inst.items = {
        {1, 60.0, 10.0},
        {2, 100.0, 20.0},
        {3, 120.0, 30.0}
    };

    auto greedy = Knapsack01Problem::solve_greedy(inst);
    auto oracle = Knapsack01Problem::solve_exact_dp(inst);
    auto ver = verify(Knapsack01Problem::objective(), greedy, oracle);

    nlohmann::json inst_json = inst;
    auto report = ForensicAnalyzer::analyze("knapsack_01", inst_json, greedy, oracle, ver, "Minimal");

    EXPECT_GE(report.divergence_step_index, 0);
    EXPECT_NE(report.critical_greedy_action.find("1"), std::string::npos);
    EXPECT_EQ(report.evidence_confidence, "HIGH_CONFIDENCE_EVIDENCE");
}

TEST(ForensicsTest, ForensicReportMatchesMinimizedInstanceNotUnminimizedCandidate) {
    // Un-minimized 4-item knapsack where item 4 (v=100, w=5) is packed by both greedy and optimal,
    // inflating objective values by +100 before minimization removes it!
    Knapsack01Instance oversized;
    oversized.capacity = 55;
    oversized.items = {
        {1, 60.0, 10.0},
        {2, 100.0, 20.0},
        {3, 120.0, 30.0},
        {4, 100.0, 5.0} // highest density AND in optimal -> boosts both greedy (260) and optimal (320)
    };

    auto min_res = CounterexampleMinimizer::minimize(
        "knapsack_01", nlohmann::json(oversized), "value_density_descending");
    ASSERT_GT(min_res.reduction_steps, 0);
    auto min_inst = min_res.minimal_instance.get<Knapsack01Instance>();
    ASSERT_LT(min_inst.items.size(), oversized.items.size());

    auto report = ForensicAnalyzer::analyze_instance(
        "knapsack_01", min_res.minimal_instance, "value_density_descending", "dp_exact", min_res.minimality_status);

    EXPECT_EQ(report.greedy_strategy, "value_density_descending");
    EXPECT_EQ(report.instance_data, min_res.minimal_instance);
    EXPECT_EQ(report.greedy_trace.size(), min_inst.items.size());
    EXPECT_DOUBLE_EQ(report.greedy_objective, min_res.final_verification.greedy_value);
    EXPECT_DOUBLE_EQ(report.optimal_objective, min_res.final_verification.optimal_value);
}
