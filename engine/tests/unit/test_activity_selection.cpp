#include <gtest/gtest.h>
#include "greedybreaker/problems/activity_selection.hpp"
#include "greedybreaker/core/verification_result.hpp"
#include <random>

using namespace greedybreaker::problems;
using namespace greedybreaker::core;

TEST(ActivitySelectionTest, EarliestFinishTimeIsProvablyOptimal) {
    // Canonical instance where Earliest Finish Time must match DP
    ActivitySelectionInstance inst;
    inst.activities = {
        {1, 1, 4},
        {2, 3, 5},
        {3, 0, 6},
        {4, 5, 7},
        {5, 3, 9},
        {6, 5, 9},
        {7, 6, 10},
        {8, 8, 11},
        {9, 8, 12},
        {10, 2, 14},
        {11, 12, 16}
    };

    ASSERT_TRUE(ActivitySelectionProblem::is_valid_instance(inst));

    auto greedy = ActivitySelectionProblem::solve_greedy(inst, "earliest_finish_time");
    auto oracle = ActivitySelectionProblem::solve_exact_dp(inst);

    auto ver = verify(ActivitySelectionProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMAL);
    EXPECT_FALSE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 4.0);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 4.0);
}

TEST(ActivitySelectionTest, ShortestIntervalFailsAndIsDiscovered) {
    // Textbook failure instance for Shortest Interval First:
    // Act 1: [1, 5] (duration 4)
    // Act 2: [4, 7] (duration 3 - shortest!)
    // Act 3: [6, 10] (duration 4)
    ActivitySelectionInstance inst;
    inst.activities = {
        {1, 1, 5},
        {2, 4, 7},
        {3, 6, 10}
    };

    auto greedy = ActivitySelectionProblem::solve_greedy(inst, "shortest_interval");
    EXPECT_TRUE(greedy.feasible);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 1.0); // Only Act 2 scheduled
    ASSERT_FALSE(greedy.trace.empty());
    EXPECT_FALSE(greedy.trace.step_at(0).candidates_considered[0].notes.empty());

    auto oracle = ActivitySelectionProblem::solve_exact_dp(inst);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 2.0); // Act 1 + Act 3 scheduled

    auto ver = verify(ActivitySelectionProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMALITY_FAILURE);
    EXPECT_TRUE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(ver.absolute_gap, 1.0);
    EXPECT_DOUBLE_EQ(ver.failure_percent, 50.0);
}

TEST(ActivitySelectionTest, CrossValidationDPvsExhaustive) {
    ActivitySelectionInstance inst;
    inst.activities = {
        {1, 1, 3},
        {2, 2, 5},
        {3, 4, 7},
        {4, 1, 8},
        {5, 6, 9},
        {6, 8, 10}
    };

    auto dp_res = ActivitySelectionProblem::solve_exact_dp(inst);
    auto exh_res = ActivitySelectionProblem::solve_exact_exhaustive(inst);

    EXPECT_DOUBLE_EQ(dp_res.optimal_value, exh_res.optimal_value);
    EXPECT_EQ(dp_res.items_selected, exh_res.items_selected);
}

TEST(ActivitySelectionTest, EarliestStartTimeFailsAndDpMatchesBruteForceOver5000Instances) {
    ActivitySelectionInstance start_trap;
    start_trap.activities = {
        {1, 0, 10},
        {2, 1, 3},
        {3, 4, 6}
    };
    auto g_start = ActivitySelectionProblem::solve_greedy(start_trap, "earliest_start_time");
    auto o_start = ActivitySelectionProblem::solve_exact_dp(start_trap);
    EXPECT_TRUE(verify(ActivitySelectionProblem::objective(), g_start, o_start).is_counterexample);
    EXPECT_DOUBLE_EQ(g_start.objective_value, 1.0);
    EXPECT_DOUBLE_EQ(o_start.optimal_value, 2.0);

    std::mt19937_64 rng(20260105ULL);
    std::uniform_int_distribution<int64_t> dist_n(1, 10);
    std::uniform_int_distribution<int64_t> dist_s(0, 20);
    std::uniform_int_distribution<int64_t> dist_d(1, 10);

    for (int iter = 0; iter < 5000; ++iter) {
        int64_t n = dist_n(rng);
        ActivitySelectionInstance inst;
        for (int64_t i = 1; i <= n; ++i) {
            int64_t s = dist_s(rng);
            inst.activities.push_back({i, s, s + dist_d(rng)});
        }
        auto dp = ActivitySelectionProblem::solve_exact_dp(inst);
        auto bf = ActivitySelectionProblem::solve_exact_exhaustive(inst);
        ASSERT_DOUBLE_EQ(dp.optimal_value, bf.optimal_value) << "Mismatch at iter " << iter;
    }
}
