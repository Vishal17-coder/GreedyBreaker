#include <gtest/gtest.h>

#include "greedybreaker/core/verification_result.hpp"
#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/minimization/minimizer.hpp"
#include "greedybreaker/problems/bin_packing.hpp"
#include "greedybreaker/search/search_engine.hpp"

#include <random>

using namespace greedybreaker;

TEST(BinPackingTest, SixItemCap10BreaksNextFirstFfdAndBfdSimultaneously) {
    // Optimal 2 bins: {5,3,2}=10 and {4,4,2}=10.
    // Sorted FFD/BFD puts 5+4=9, 4+3+2=9, 2 -> 3 bins.
    problems::BinPackingInstance inst{
        10,
        {{1, 5}, {2, 4}, {3, 4}, {4, 3}, {5, 2}, {6, 2}}
    };

    auto o = problems::BinPackingProblem::solve_exact_dp(inst);
    auto ex = problems::BinPackingProblem::solve_exact_exhaustive(inst);
    ASSERT_DOUBLE_EQ(o.optimal_value, 2.0);
    ASSERT_DOUBLE_EQ(ex.optimal_value, 2.0);
    EXPECT_EQ(o.confidence, core::OracleConfidence::EXACT);

    for (const char* strat : {"next_fit", "first_fit", "first_fit_decreasing", "best_fit_decreasing"}) {
        auto g = problems::BinPackingProblem::solve_greedy(inst, strat);
        auto ver = core::verify(problems::BinPackingProblem::objective(), g, o);
        EXPECT_TRUE(ver.is_counterexample) << "Expected strategy " << strat << " to fail on classic witness";
        EXPECT_DOUBLE_EQ(g.objective_value, 3.0);
    }
}

TEST(BinPackingTest, OptimalMatchesCleanlyWhenItemsPairExactlyToCapacity) {
    problems::BinPackingInstance inst{
        10,
        {{1, 7}, {2, 3}, {3, 6}, {4, 4}}
    };
    auto g = problems::BinPackingProblem::solve_greedy(inst, "first_fit_decreasing");
    auto o = problems::BinPackingProblem::solve_exact_dp(inst);
    auto ver = core::verify(problems::BinPackingProblem::objective(), g, o);
    EXPECT_DOUBLE_EQ(g.objective_value, 2.0);
    EXPECT_DOUBLE_EQ(o.optimal_value, 2.0);
    EXPECT_FALSE(ver.is_counterexample);
}

TEST(BinPackingTest, RejectsInvalidOversizedItems) {
    problems::BinPackingInstance bad{10, {{1, 11}}};
    EXPECT_FALSE(problems::BinPackingProblem::is_valid_instance(bad));
    auto g = problems::BinPackingProblem::solve_greedy(bad, "first_fit_decreasing");
    EXPECT_FALSE(g.feasible);
}

TEST(BinPackingTest, CrossChecks3500RandomInstancesAgainstExhaustivePartitionOracle) {
    std::mt19937_64 rng(70022026ULL);
    for (int iter = 0; iter < 3500; ++iter) {
        int64_t cap = 6 + static_cast<int64_t>(rng() % 10ULL); // C in [6, 15]
        int n = 3 + static_cast<int>(rng() % 6ULL);            // N in [3, 8]
        problems::BinPackingInstance inst;
        inst.bin_capacity = cap;
        for (int i = 1; i <= n; ++i) {
            int64_t sz = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(cap));
            inst.items.push_back({i, sz});
        }

        auto dp_res = problems::BinPackingProblem::solve_exact_dp(inst);
        auto ex_res = problems::BinPackingProblem::solve_exact_exhaustive(inst);
        EXPECT_DOUBLE_EQ(dp_res.optimal_value, ex_res.optimal_value);
        EXPECT_EQ(dp_res.confidence, core::OracleConfidence::EXACT);
    }
}

TEST(BinPackingTest, SearchMinimizerAndForensicsWorkEndToEnd) {
    search::SearchConfig cfg;
    cfg.problem_type = "bin_packing";
    cfg.strategy_id = "first_fit_decreasing";
    cfg.oracle_id = "held_karp_exact";
    cfg.strategy = search::SearchStrategy::GUIDED;
    cfg.max_candidates = 100;
    cfg.search_space = {
        {"item_count", {{"min", 5}, {"max", 7}}},
        {"size_range", {{"min", 2}, {"max", 6}}},
        {"capacity_range", {{"min", 9}, {"max", 11}}}
    };

    auto res = search::SearchEngine::run(cfg);
    ASSERT_TRUE(res.has_counterexample);

    // Padded redundant zero-effect item? Item of size 10 opens full bin (+1 greedy, +1 opt)
    auto padded = res.best_instance.get<problems::BinPackingInstance>();
    padded.items.push_back({99, padded.bin_capacity});
    auto min_res = minimization::CounterexampleMinimizer::minimize("bin_packing", padded, "first_fit_decreasing");
    EXPECT_TRUE(min_res.final_verification.is_counterexample);
    EXPECT_LE(min_res.minimal_instance["items"].size(), padded.items.size() - 1);

    auto f = forensics::ForensicAnalyzer::analyze_instance("bin_packing", min_res.minimal_instance, "first_fit_decreasing", "held_karp_exact", min_res.minimality_status);
    EXPECT_GE(f.divergence_step_index, 0);
    EXPECT_EQ(f.evidence_confidence, "HIGH_CONFIDENCE_EVIDENCE");
}

TEST(BinPackingTest, Above16ItemsHonestyMarksApproximation) {
    problems::BinPackingInstance big;
    big.bin_capacity = 10;
    for (int i = 1; i <= 17; ++i) big.items.push_back({i, 3});
    auto o = problems::BinPackingProblem::solve_exact_dp(big);
    EXPECT_EQ(o.confidence, core::OracleConfidence::APPROXIMATION);
}
