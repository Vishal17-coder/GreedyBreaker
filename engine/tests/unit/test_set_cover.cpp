#include <gtest/gtest.h>

#include "greedybreaker/core/verification_result.hpp"
#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/minimization/minimizer.hpp"
#include "greedybreaker/problems/set_cover.hpp"
#include "greedybreaker/search/search_engine.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

using namespace greedybreaker;

TEST(SetCoverTest, ChvatalThreeSubsetTrapBreaksMaxNewlyCoveredGreedy) {
    // U = {0,1,2,3,4,5}; S1={0,2,4}, S2={1,3,5}, S3={0,1,2,3}
    problems::SetCoverInstance inst{
        6,
        {
            {1, {0, 2, 4}},
            {2, {1, 3, 5}},
            {3, {0, 1, 2, 3}}
        }
    };

    auto g = problems::SetCoverProblem::solve_greedy(inst, "max_newly_covered");
    auto o = problems::SetCoverProblem::solve_exact_dp(inst);
    auto ex = problems::SetCoverProblem::solve_exact_exhaustive(inst);
    auto ver = core::verify(problems::SetCoverProblem::objective(), g, o);

    ASSERT_TRUE(g.feasible);
    EXPECT_DOUBLE_EQ(g.objective_value, 3.0);
    EXPECT_DOUBLE_EQ(o.optimal_value, 2.0);
    EXPECT_DOUBLE_EQ(ex.optimal_value, 2.0);
    EXPECT_EQ(o.confidence, core::OracleConfidence::EXACT);
    EXPECT_TRUE(ver.is_counterexample);
}

TEST(SetCoverTest, OptimalCoverMatchesWhenSubsetPartitionClean) {
    problems::SetCoverInstance inst{
        4,
        {
            {1, {0, 1}},
            {2, {2, 3}},
            {3, {1}}
        }
    };

    auto g = problems::SetCoverProblem::solve_greedy(inst);
    auto o = problems::SetCoverProblem::solve_exact_dp(inst);
    auto ver = core::verify(problems::SetCoverProblem::objective(), g, o);

    ASSERT_TRUE(g.feasible);
    EXPECT_DOUBLE_EQ(g.objective_value, 2.0);
    EXPECT_DOUBLE_EQ(o.optimal_value, 2.0);
    EXPECT_FALSE(ver.is_counterexample);
}

TEST(SetCoverTest, InfeasibleUniverseHandledCleanlyWithoutFalseCounterexample) {
    problems::SetCoverInstance inst{
        5,
        {
            {1, {0, 1}},
            {2, {2, 3}} // element 4 missing everywhere
        }
    };

    auto g = problems::SetCoverProblem::solve_greedy(inst);
    auto o = problems::SetCoverProblem::solve_exact_dp(inst);
    auto ver = core::verify(problems::SetCoverProblem::objective(), g, o);

    EXPECT_FALSE(g.feasible);
    EXPECT_TRUE(std::isinf(o.optimal_value));
    EXPECT_FALSE(ver.is_counterexample);
}

TEST(SetCoverTest, CrossChecks3500RandomInstancesAgainstExhaustiveSubsetOracle) {
    std::mt19937_64 rng(60012026ULL);
    for (int iter = 0; iter < 3500; ++iter) {
        int64_t u = 3 + static_cast<int64_t>(rng() % 5ULL); // U in [3, 7]
        int64_t m = 3 + static_cast<int64_t>(rng() % 6ULL); // M in [3, 8]
        problems::SetCoverInstance inst;
        inst.universe_size = u;

        for (int64_t s = 1; s <= m; ++s) {
            std::vector<int64_t> pool(static_cast<size_t>(u));
            std::iota(pool.begin(), pool.end(), 0);
            std::shuffle(pool.begin(), pool.end(), rng);
            int sz = 1 + static_cast<int>(rng() % static_cast<uint64_t>(u));
            pool.resize(static_cast<size_t>(sz));
            inst.subsets.push_back({s, pool});
        }

        auto dp_res = problems::SetCoverProblem::solve_exact_dp(inst);
        auto ex_res = problems::SetCoverProblem::solve_exact_exhaustive(inst);
        if (std::isinf(dp_res.optimal_value) || std::isinf(ex_res.optimal_value)) {
            EXPECT_TRUE(std::isinf(dp_res.optimal_value) && std::isinf(ex_res.optimal_value));
        } else {
            EXPECT_DOUBLE_EQ(dp_res.optimal_value, ex_res.optimal_value);
        }
    }
}

TEST(SetCoverTest, SearchMinimizerAndForensicsWorkEndToEnd) {
    search::SearchConfig cfg;
    cfg.problem_type = "set_cover";
    cfg.strategy_id = "max_newly_covered";
    cfg.oracle_id = "subset_dp_exact";
    cfg.strategy = search::SearchStrategy::GUIDED;
    cfg.max_candidates = 100;
    cfg.search_space = {
        {"universe_size", {{"min", 5}, {"max", 7}}},
        {"subset_count", {{"min", 3}, {"max", 5}}},
        {"subset_size_range", {{"min", 2}, {"max", 4}}}
    };

    auto res = search::SearchEngine::run(cfg);
    ASSERT_TRUE(res.has_counterexample);

    // Add an extra redundant subset, minimize, and run forensics
    auto padded = res.best_instance.get<problems::SetCoverInstance>();
    padded.subsets.push_back({99, {0}});
    auto min_res = minimization::CounterexampleMinimizer::minimize("set_cover", padded, "max_newly_covered");
    EXPECT_TRUE(min_res.final_verification.is_counterexample);
    EXPECT_LE(min_res.minimal_instance["subsets"].size(), padded.subsets.size() - 1);

    auto f = forensics::ForensicAnalyzer::analyze_instance("set_cover", min_res.minimal_instance, "max_newly_covered", "subset_dp_exact", min_res.minimality_status);
    EXPECT_GE(f.divergence_step_index, 0);
    EXPECT_EQ(f.evidence_confidence, "HIGH_CONFIDENCE_EVIDENCE");
}

TEST(SetCoverTest, UniverseAbove20HonestyMarksApproximation) {
    problems::SetCoverInstance big;
    big.universe_size = 22;
    big.subsets = {{1, {0, 1}}, {2, {2, 3}}};
    auto o = problems::SetCoverProblem::solve_exact_dp(big);
    EXPECT_EQ(o.confidence, core::OracleConfidence::APPROXIMATION);
}
