#include <gtest/gtest.h>
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/core/verification_result.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <random>

using namespace greedybreaker::problems;
using namespace greedybreaker::core;

namespace {

int64_t brute_force_coin_change(const std::vector<int64_t>& coins, size_t idx, int64_t rem, int64_t limit) {
    if (rem == 0) return 0;
    if (idx == coins.size() || limit <= 0) return std::numeric_limits<int64_t>::max() / 4;
    int64_t best = brute_force_coin_change(coins, idx + 1, rem, limit);
    int64_t c = coins[idx];
    for (int64_t count = 1; count * c <= rem && count < limit; ++count) {
        int64_t sub = brute_force_coin_change(coins, idx + 1, rem - count * c, limit - count);
        if (sub < std::numeric_limits<int64_t>::max() / 4) {
            best = std::min(best, count + sub);
        }
    }
    return best;
}

} // namespace

TEST(CoinChangeTest, CanonicalFailureDiscovered) {
    // Canonical textbook counterexample: {1, 3, 4}, Target = 6
    CoinChangeInstance inst;
    inst.denominations = {1, 3, 4};
    inst.target = 6;

    ASSERT_TRUE(CoinChangeProblem::is_valid_instance(inst));

    auto greedy = CoinChangeProblem::solve_greedy(inst);
    EXPECT_TRUE(greedy.feasible);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 3.0); // 4 + 1 + 1

    auto oracle = CoinChangeProblem::solve_exact_dp(inst);
    EXPECT_TRUE(oracle.is_exact());
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 2.0); // 3 + 3

    auto ver = verify(CoinChangeProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMALITY_FAILURE);
    EXPECT_TRUE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(ver.absolute_gap, 1.0);
    EXPECT_DOUBLE_EQ(ver.relative_gap, 1.5);
    EXPECT_DOUBLE_EQ(ver.failure_percent, 50.0);
}

TEST(CoinChangeTest, CanonicalOptimalInstance) {
    // US currency is canonical: greedy is optimal
    CoinChangeInstance inst;
    inst.denominations = {1, 5, 10, 25};
    inst.target = 30;

    auto greedy = CoinChangeProblem::solve_greedy(inst);
    auto oracle = CoinChangeProblem::solve_exact_dp(inst);

    auto ver = verify(CoinChangeProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMAL);
    EXPECT_FALSE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 2.0);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 2.0);
}

TEST(CoinChangeTest, DecisionTraceValidation) {
    CoinChangeInstance inst;
    inst.denominations = {1, 3, 4};
    inst.target = 6;

    auto greedy = CoinChangeProblem::solve_greedy(inst);
    const auto& trace = greedy.trace;

    ASSERT_EQ(trace.size(), 3);
    EXPECT_EQ(trace.step_at(0).action_description, "Selected coin 4");
    EXPECT_EQ(trace.step_at(0).state_before, "Remaining target: 6");
    EXPECT_EQ(trace.step_at(0).state_after, "Remaining target: 2");

    EXPECT_EQ(trace.step_at(1).action_description, "Selected coin 1");
    EXPECT_EQ(trace.step_at(2).action_description, "Selected coin 1");
}

TEST(CoinChangeTest, OracleCrossValidationDPvsBFS) {
    std::vector<CoinChangeInstance> test_instances = {
        {{1, 3, 4}, 6},
        {{1, 3, 4}, 11},
        {{1, 4, 5, 10}, 12},
        {{1, 7, 10}, 14},
        {{1, 2, 5, 10, 20}, 43}
    };

    for (const auto& inst : test_instances) {
        auto dp_res = CoinChangeProblem::solve_exact_dp(inst);
        auto bfs_res = CoinChangeProblem::solve_exact_bfs(inst);

        EXPECT_DOUBLE_EQ(dp_res.optimal_value, bfs_res.optimal_value)
            << "Cross-validation mismatch for target " << inst.target;
    }
}

TEST(CoinChangeTest, InfeasibleForBothGreedyAndOracleIsNotCounterexample) {
    CoinChangeInstance inst{{2, 4}, 5};
    auto greedy = CoinChangeProblem::solve_greedy(inst);
    auto oracle = CoinChangeProblem::solve_exact_dp(inst);
    EXPECT_FALSE(greedy.feasible);
    EXPECT_FALSE(std::isfinite(oracle.optimal_value));
    auto ver = verify(CoinChangeProblem::objective(), greedy, oracle);
    EXPECT_FALSE(ver.is_counterexample);
}

TEST(CoinChangeTest, DpAndBfsMatchBruteForceOver5000RandomInstances) {
    std::mt19937_64 rng(20260104ULL);
    std::uniform_int_distribution<int64_t> dist_k(2, 4);
    std::uniform_int_distribution<int64_t> dist_c(1, 12);
    std::uniform_int_distribution<int64_t> dist_t(1, 20);

    for (int iter = 0; iter < 5000; ++iter) {
        int64_t k = dist_k(rng);
        std::vector<int64_t> coins;
        while (static_cast<int64_t>(coins.size()) < k) {
            int64_t c = dist_c(rng);
            if (std::find(coins.begin(), coins.end(), c) == coins.end()) {
                coins.push_back(c);
            }
        }
        std::sort(coins.begin(), coins.end());
        CoinChangeInstance inst{coins, dist_t(rng)};

        auto dp_res = CoinChangeProblem::solve_exact_dp(inst);
        auto bfs_res = CoinChangeProblem::solve_exact_bfs(inst);
        int64_t bf = brute_force_coin_change(coins, 0, inst.target, inst.target + 1);

        if (bf >= std::numeric_limits<int64_t>::max() / 4) {
            ASSERT_FALSE(std::isfinite(dp_res.optimal_value));
            ASSERT_FALSE(std::isfinite(bfs_res.optimal_value));
        } else {
            ASSERT_DOUBLE_EQ(dp_res.optimal_value, static_cast<double>(bf)) << "DP mismatch at iter " << iter;
            ASSERT_DOUBLE_EQ(bfs_res.optimal_value, static_cast<double>(bf)) << "BFS mismatch at iter " << iter;
        }
    }
}
