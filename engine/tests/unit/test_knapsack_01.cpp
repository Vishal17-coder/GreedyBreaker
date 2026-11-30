#include <gtest/gtest.h>
#include "greedybreaker/problems/knapsack_01.hpp"
#include "greedybreaker/core/verification_result.hpp"
#include <random>

using namespace greedybreaker::problems;
using namespace greedybreaker::core;

TEST(Knapsack01Test, CanonicalRatioFailureDiscovered) {
    // Canonical 0/1 Knapsack counterexample:
    // Item 1: v=60,  w=10 -> density 6.0
    // Item 2: v=100, w=20 -> density 5.0
    // Item 3: v=120, w=30 -> density 4.0
    // Capacity = 50
    Knapsack01Instance inst;
    inst.capacity = 50;
    inst.items = {
        {1, 60.0, 10.0},
        {2, 100.0, 20.0},
        {3, 120.0, 30.0}
    };

    ASSERT_TRUE(Knapsack01Problem::is_valid_instance(inst));

    auto greedy = Knapsack01Problem::solve_greedy(inst, "value_density_descending");
    EXPECT_TRUE(greedy.feasible);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 160.0); // Item 1 (60) + Item 2 (100) = 160

    auto oracle = Knapsack01Problem::solve_exact_dp(inst);
    EXPECT_TRUE(oracle.is_exact());
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 220.0); // Item 2 (100) + Item 3 (120) = 220

    auto ver = verify(Knapsack01Problem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMALITY_FAILURE);
    EXPECT_TRUE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(ver.absolute_gap, 60.0);
    EXPECT_DOUBLE_EQ(ver.relative_gap, 220.0 / 160.0);
    EXPECT_NEAR(ver.failure_percent, (60.0 / 220.0) * 100.0, 1e-4);
}

TEST(Knapsack01Test, OptimalInstanceMatches) {
    Knapsack01Instance inst;
    inst.capacity = 30;
    inst.items = {
        {1, 100.0, 10.0},
        {2, 50.0, 10.0},
        {3, 20.0, 10.0}
    };

    auto greedy = Knapsack01Problem::solve_greedy(inst);
    auto oracle = Knapsack01Problem::solve_exact_dp(inst);

    auto ver = verify(Knapsack01Problem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMAL);
    EXPECT_FALSE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 170.0);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 170.0);
}

TEST(Knapsack01Test, CrossValidationDPvsExhaustive) {
    Knapsack01Instance inst;
    inst.capacity = 16;
    inst.items = {
        {1, 10.0, 5.0},
        {2, 40.0, 4.0},
        {3, 30.0, 6.0},
        {4, 50.0, 3.0},
        {5, 35.0, 5.0},
        {6, 40.0, 7.0}
    };

    auto dp_res = Knapsack01Problem::solve_exact_dp(inst);
    auto exh_res = Knapsack01Problem::solve_exact_exhaustive(inst);

    EXPECT_DOUBLE_EQ(dp_res.optimal_value, exh_res.optimal_value);
    EXPECT_EQ(dp_res.items_selected, exh_res.items_selected);
}

TEST(Knapsack01Test, MutationSanityStrategiesAndFractionalWeightExactness) {
    // Min weight first fails on small item vs high-value item
    Knapsack01Instance min_w_trap;
    min_w_trap.capacity = 10;
    min_w_trap.items = {
        {1, 1.0, 1.0},
        {2, 100.0, 10.0}
    };
    auto g_min_w = Knapsack01Problem::solve_greedy(min_w_trap, "min_weight_first");
    auto o_min_w = Knapsack01Problem::solve_exact_dp(min_w_trap);
    EXPECT_TRUE(verify(Knapsack01Problem::objective(), g_min_w, o_min_w).is_counterexample);
    ASSERT_FALSE(g_min_w.trace.empty());
    EXPECT_FALSE(g_min_w.trace.step_at(0).candidates_considered[0].notes.empty());

    // Max value first fails
    Knapsack01Instance max_v_trap;
    max_v_trap.capacity = 10;
    max_v_trap.items = {
        {1, 10.0, 10.0},
        {2, 9.0, 5.0},
        {3, 9.0, 5.0}
    };
    auto g_max_v = Knapsack01Problem::solve_greedy(max_v_trap, "max_value_first");
    auto o_max_v = Knapsack01Problem::solve_exact_dp(max_v_trap);
    EXPECT_TRUE(verify(Knapsack01Problem::objective(), g_max_v, o_max_v).is_counterexample);

    // Fractional weight avoids integer rounding trap (1.4 + 1.4 = 2.8 > 2.0)
    Knapsack01Instance frac_w;
    frac_w.capacity = 2.0;
    frac_w.items = {{1, 10.0, 1.4}, {2, 10.0, 1.4}};
    auto o_frac = Knapsack01Problem::solve_exact_dp(frac_w);
    EXPECT_DOUBLE_EQ(o_frac.optimal_value, 10.0);
}

TEST(Knapsack01Test, DpMatchesBruteForceOver5000RandomInstances) {
    std::mt19937_64 rng(20260103ULL);
    std::uniform_int_distribution<int64_t> dist_n(1, 10);
    std::uniform_int_distribution<int64_t> dist_v(1, 100);
    std::uniform_int_distribution<int64_t> dist_w(1, 25);
    std::uniform_int_distribution<int64_t> dist_c(1, 60);

    for (int iter = 0; iter < 5000; ++iter) {
        int64_t n = dist_n(rng);
        Knapsack01Instance inst;
        inst.capacity = static_cast<double>(dist_c(rng));
        for (int64_t i = 1; i <= n; ++i) {
            inst.items.push_back({i, static_cast<double>(dist_v(rng)), static_cast<double>(dist_w(rng))});
        }
        auto dp = Knapsack01Problem::solve_exact_dp(inst);
        auto bf = Knapsack01Problem::solve_exact_exhaustive(inst);
        ASSERT_DOUBLE_EQ(dp.optimal_value, bf.optimal_value) << "Mismatch at iter " << iter;
    }
}

TEST(Knapsack01Test, FractionalWeightN22UsesExactScaledDpNotBruteForce) {
    Knapsack01Instance inst;
    inst.capacity = 25.5;
    for (int i = 1; i <= 22; ++i) {
        inst.items.push_back({i, 10.0 + i * 1.5, 0.25 * ((i % 7) + 1)});
    }
    auto dp = Knapsack01Problem::solve_exact_dp(inst);
    EXPECT_EQ(dp.confidence, OracleConfidence::EXACT);
    EXPECT_NE(dp.oracle_method.find("Scaled Exact DP"), std::string::npos);
    EXPECT_DOUBLE_EQ(dp.optimal_value, 599.5);
    EXPECT_LT(dp.metrics.states_evaluated, 10000ULL);
}

TEST(Knapsack01Test, NonScalableFractionalNOver16ReportsApproximationHonestly) {
    Knapsack01Instance inst;
    inst.capacity = 10.0;
    for (int i = 1; i <= 18; ++i) {
        // Prime-like decimal irrational approximation (not in kExactScaleCandidates)
        inst.items.push_back({i, 10.0 + i, 0.314159265 + 0.01 * i});
    }
    auto res = Knapsack01Problem::solve_exact_dp(inst);
    EXPECT_EQ(res.confidence, OracleConfidence::APPROXIMATION);
    EXPECT_NE(res.oracle_method.find("Approximation"), std::string::npos);

    auto g = Knapsack01Problem::solve_greedy(inst, "value_density_descending");
    auto v = verify(Knapsack01Problem::objective(), g, res);
    EXPECT_FALSE(v.is_counterexample);
}
