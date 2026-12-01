#include <gtest/gtest.h>
#include "greedybreaker/problems/fractional_knapsack.hpp"
#include "greedybreaker/core/verification_result.hpp"
#include <algorithm>
#include <cmath>
#include <random>

using namespace greedybreaker::problems;
using namespace greedybreaker::core;

namespace {

// Independent brute-force/sort reference for fractional knapsack cross-checking
double reference_sort_fractional(const FractionalKnapsackInstance& inst) {
    auto items = inst.items;
    std::sort(items.begin(), items.end(), [](const KnapsackItem& a, const KnapsackItem& b) {
        return static_cast<long double>(a.value) * b.weight >
               static_cast<long double>(b.value) * a.weight;
    });
    long double rem = inst.capacity;
    long double val = 0.0L;
    for (const auto& itm : items) {
        if (rem <= 0.0L) break;
        if (itm.weight <= rem) {
            rem -= itm.weight;
            val += itm.value;
        } else {
            val += static_cast<long double>(itm.value) * (rem / static_cast<long double>(itm.weight));
            rem = 0.0L;
        }
    }
    return static_cast<double>(val);
}

} // namespace

TEST(FractionalKnapsackTest, ValueDensityIsOptimalAndContrasts01) {
    // Exact same instance that failed in 0/1 Knapsack:
    // Item 1: v=60,  w=10 -> density 6.0
    // Item 2: v=100, w=20 -> density 5.0
    // Item 3: v=120, w=30 -> density 4.0
    // Capacity = 50
    // In Fractional: take 100% Item 1 (60), 100% Item 2 (100), and 20/30 of Item 3 (80) = 240.0!
    FractionalKnapsackInstance inst;
    inst.capacity = 50;
    inst.items = {
        {1, 60.0, 10.0},
        {2, 100.0, 20.0},
        {3, 120.0, 30.0}
    };

    ASSERT_TRUE(FractionalKnapsackProblem::is_valid_instance(inst));

    auto greedy = FractionalKnapsackProblem::solve_greedy(inst, "value_density_descending");
    auto oracle = FractionalKnapsackProblem::solve_exact_lp(inst);

    auto ver = verify(FractionalKnapsackProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMAL);
    EXPECT_FALSE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 240.0);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 240.0);
    EXPECT_NE(oracle.solution_description.find("duality_certified=true"), std::string::npos);
}

TEST(FractionalKnapsackTest, MinWeightHeuristicFailsAndIsDiscovered) {
    // Item 1: v=1, w=1 (density 1.0)
    // Item 2: v=100, w=10 (density 10.0)
    // Capacity = 10
    // Min weight picks Item 1 (w=1, v=1), then 9/10 of Item 2 (w=9, v=90) -> Total = 91.0
    // Optimal picks 10/10 of Item 2 (w=10, v=100) -> Total = 100.0
    FractionalKnapsackInstance inst;
    inst.capacity = 10;
    inst.items = {
        {1, 1.0, 1.0},
        {2, 100.0, 10.0}
    };

    auto greedy = FractionalKnapsackProblem::solve_greedy(inst, "min_weight_first");
    auto oracle = FractionalKnapsackProblem::solve_exact_lp(inst);

    auto ver = verify(FractionalKnapsackProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMALITY_FAILURE);
    EXPECT_TRUE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 91.0);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 100.0);
    EXPECT_DOUBLE_EQ(ver.absolute_gap, 9.0);
    EXPECT_DOUBLE_EQ(ver.failure_percent, 9.0);
}

TEST(FractionalKnapsackTest, MaxValueHeuristicFailsAndExactCrossMultiplicationSeparatesNearTies) {
    // Densities differ by 1e-11 (would tie under old 1e-9 float epsilon!)
    FractionalKnapsackInstance inst;
    inst.capacity = 100000000000.0;
    inst.items = {
        {1, 100000000000.0, 100000000000.0}, // density 1.00000000000
        {2, 100000000001.0, 100000000000.0}  // density 1.00000000001
    };

    auto greedy_opt = FractionalKnapsackProblem::solve_greedy(inst, "value_density_descending");
    auto oracle = FractionalKnapsackProblem::solve_exact_lp(inst);
    EXPECT_TRUE(oracle.is_exact());
    EXPECT_DOUBLE_EQ(greedy_opt.objective_value, 100000000001.0);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 100000000001.0);

    // Max value heuristic fails on simple trap
    FractionalKnapsackInstance trap;
    trap.capacity = 10;
    trap.items = {
        {1, 10.0, 10.0},
        {2, 9.0, 1.0},
        {3, 9.0, 1.0}
    };
    auto greedy_bad = FractionalKnapsackProblem::solve_greedy(trap, "max_value_first");
    auto trap_oracle = FractionalKnapsackProblem::solve_exact_lp(trap);
    auto ver = verify(FractionalKnapsackProblem::objective(), greedy_bad, trap_oracle);
    EXPECT_TRUE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy_bad.objective_value, 10.0);
    EXPECT_DOUBLE_EQ(trap_oracle.optimal_value, 26.0);
}

TEST(FractionalKnapsackTest, WeightedMedianAndDualityCertificateMatchReferenceOver5000Instances) {
    std::mt19937_64 rng(20260102ULL);
    std::uniform_int_distribution<int64_t> dist_n(1, 10);
    std::uniform_int_distribution<int64_t> dist_v(1, 200);
    std::uniform_int_distribution<int64_t> dist_w(1, 50);
    std::uniform_int_distribution<int64_t> dist_c(1, 120);

    for (int iter = 0; iter < 5000; ++iter) {
        int64_t n = dist_n(rng);
        FractionalKnapsackInstance inst;
        inst.capacity = static_cast<double>(dist_c(rng));
        for (int64_t i = 1; i <= n; ++i) {
            inst.items.push_back({i, static_cast<double>(dist_v(rng)), static_cast<double>(dist_w(rng))});
        }
        auto oracle = FractionalKnapsackProblem::solve_exact_lp(inst);
        double ref = reference_sort_fractional(inst);
        ASSERT_TRUE(oracle.is_exact()) << "Duality certificate failed at iter " << iter;
        ASSERT_NE(oracle.solution_description.find("duality_certified=true"), std::string::npos);
        ASSERT_NEAR(oracle.optimal_value, ref, 1e-9) << "Mismatch at iter " << iter;
    }
}
