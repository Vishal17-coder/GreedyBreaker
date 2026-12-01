#include <algorithm>
#include <gtest/gtest.h>
#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/minimization/minimizer.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"
#include "greedybreaker/problems/huffman_coding.hpp"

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
    EXPECT_TRUE(report.greedy_feasible);
    EXPECT_EQ(report.oracle_confidence, "EXACT");
    EXPECT_EQ(report.verification_status, "OPTIMALITY_FAILURE");
    EXPECT_EQ(report.instance_data, min_res.minimal_instance);
    EXPECT_EQ(report.greedy_trace.size(), min_inst.items.size());
    EXPECT_DOUBLE_EQ(report.greedy_objective, min_res.final_verification.greedy_value);
    EXPECT_DOUBLE_EQ(report.optimal_objective, min_res.final_verification.optimal_value);
    // Item 4 (v=100, w=5) was pruned during minimization and must not appear in either selection list or trace
    EXPECT_EQ(std::find(report.greedy_items_selected.begin(), report.greedy_items_selected.end(), 4), report.greedy_items_selected.end());
    EXPECT_EQ(std::find(report.oracle_items_selected.begin(), report.oracle_items_selected.end(), 4), report.oracle_items_selected.end());
    EXPECT_FALSE(report.greedy_solution.empty());
    EXPECT_FALSE(report.optimal_solution.empty());

    nlohmann::json rep_json = report;
    ForensicReport roundtrip = rep_json.get<ForensicReport>();
    EXPECT_EQ(roundtrip.greedy_feasible, report.greedy_feasible);
    EXPECT_EQ(roundtrip.greedy_items_selected, report.greedy_items_selected);
    EXPECT_EQ(roundtrip.oracle_items_selected, report.oracle_items_selected);
    EXPECT_EQ(roundtrip.oracle_confidence, "EXACT");
    EXPECT_EQ(roundtrip.verification_status, "OPTIMALITY_FAILURE");
}

TEST(ForensicsTest, CoinChangeInfeasibleMinimizedWitnessDivergence) {
    CoinChangeInstance oversized;
    oversized.denominations = {2, 7, 8};
    oversized.target = 17;

    auto min_res = CounterexampleMinimizer::minimize(
        "coin_change", nlohmann::json(oversized), "largest_denomination_first");
    ASSERT_GT(min_res.reduction_steps, 0);
    auto min_inst = min_res.minimal_instance.get<CoinChangeInstance>();
    ASSERT_EQ(min_inst.denominations, (std::vector<int64_t>{2, 7}));
    ASSERT_EQ(min_inst.target, 8);

    auto report = ForensicAnalyzer::analyze_instance(
        "coin_change", min_res.minimal_instance, "largest_denomination_first", "dp_exact", min_res.minimality_status);

    EXPECT_FALSE(report.greedy_feasible);
    EXPECT_EQ(report.verification_status, "FEASIBILITY_FAILURE");
    EXPECT_EQ(report.oracle_confidence, "EXACT");
    EXPECT_DOUBLE_EQ(report.optimal_objective, 4.0);
    EXPECT_TRUE(report.greedy_items_selected.empty());
    EXPECT_EQ(report.oracle_items_selected, (std::vector<int64_t>{2, 2, 2, 2}));
    EXPECT_EQ(report.divergence_step_index, 0);
    EXPECT_EQ(report.critical_greedy_action, "Selected coin 7");
    EXPECT_EQ(report.optimal_alternative_action, "Optimal selection uses coin 2");
    EXPECT_NE(report.causal_consequence.find("dead-end"), std::string::npos);
    ASSERT_GE(report.greedy_trace.size(), 2u);
    EXPECT_NE(report.greedy_trace.step_at(0).action_description.find("7"), std::string::npos);
    EXPECT_EQ(report.greedy_trace.step_at(0).action_description.find("8"), std::string::npos);
}

TEST(ForensicsTest, HuffmanCodingDivergenceUsesDomainSpecificBranch) {
    HuffmanCodingInstance inst;
    inst.symbols = {
        {0, "A", 15},
        {1, "B", 7},
        {2, "C", 6},
        {3, "D", 6},
        {4, "E", 5}
    };

    auto greedy = HuffmanCodingProblem::solve_greedy(inst, "shannon_fano");
    auto oracle = HuffmanCodingProblem::solve_exact(inst);
    auto ver = verify(HuffmanCodingProblem::objective(), greedy, oracle);
    ASSERT_TRUE(ver.is_counterexample);
    auto report = ForensicAnalyzer::analyze(
        "huffman_coding", nlohmann::json(inst), greedy, oracle, ver, "Minimal", "shannon_fano");
    EXPECT_EQ(report.divergence_step_index, 0);
    EXPECT_NE(report.optimal_alternative_action.find("Huffman"), std::string::npos);
    EXPECT_NE(report.causal_consequence.find("Shannon-Fano"), std::string::npos);
}
