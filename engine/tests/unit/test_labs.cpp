#include <gtest/gtest.h>

#include "greedybreaker/cli/command_router.hpp"
#include "greedybreaker/labs/labs.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"

#include <random>

using namespace greedybreaker::labs;
using namespace greedybreaker::problems;
using namespace greedybreaker::cli;

TEST(LabsTest, KnapsackDensityOrBestItemOverridesSingleHugeItemAndNeverExceedsTwo) {
    Knapsack01Instance trap;
    trap.capacity = 100.0;
    trap.items = {
        {1, 2.0, 1.0},    // higher density (2.0), tiny value
        {2, 100.0, 100.0} // lower density (1.0), fits alone for value 100
    };

    auto g_plain = Knapsack01Problem::solve_greedy(trap, "value_density_descending");
    auto g_half = Knapsack01Problem::solve_greedy(trap, "density_or_best_item");
    auto o = Knapsack01Problem::solve_exact_dp(trap);

    EXPECT_DOUBLE_EQ(o.optimal_value, 100.0);
    EXPECT_DOUBLE_EQ(g_plain.objective_value, 2.0);
    EXPECT_DOUBLE_EQ(g_half.objective_value, 100.0);

    // 1,000 randomized stress checks confirming 1/2-approximation bound (OPT <= 2 * Greedy)
    std::mt19937_64 rng(998877ULL);
    for (int iter = 0; iter < 1000; ++iter) {
        Knapsack01Instance inst;
        int64_t cap = 10 + static_cast<int64_t>(rng() % 120ULL);
        inst.capacity = static_cast<double>(cap);
        int n = 3 + static_cast<int>(rng() % 7ULL);
        for (int i = 0; i < n; ++i) {
            int64_t w = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(cap));
            int64_t v = 1 + static_cast<int64_t>(rng() % 200ULL);
            inst.items.push_back({i + 1, static_cast<double>(v), static_cast<double>(w)});
        }
        auto g = Knapsack01Problem::solve_greedy(inst, "density_or_best_item");
        auto exact = Knapsack01Problem::solve_exact_dp(inst);
        if (exact.optimal_value > 0.0) {
            EXPECT_GE(g.objective_value * 2.0 + 1e-9, exact.optimal_value);
        }
    }
}

TEST(LabsTest, RatioHuntBreaksKnapsackDensityAndRespectsHalfApproxBound) {
    RatioHuntRequest req_plain;
    req_plain.problem_type = "knapsack_01";
    req_plain.strategy_id = "value_density_descending";
    req_plain.n = 4;
    req_plain.scale_bound = 80;
    req_plain.restarts = 6;
    req_plain.steps_per_restart = 60;
    req_plain.seed = 42;

    auto res1 = run_ratio_hunt(req_plain);
    auto res2 = run_ratio_hunt(req_plain);
    ASSERT_TRUE(res1.valid);
    EXPECT_GT(res1.worst_ratio, 3.0);
    EXPECT_EQ(to_json_result(res1).dump(), to_json_result(res2).dump());

    RatioHuntRequest req_half = req_plain;
    req_half.strategy_id = "density_or_best_item";
    auto res_half = run_ratio_hunt(req_half);
    ASSERT_TRUE(res_half.valid);
    EXPECT_LE(res_half.worst_ratio, 2.0 + 1e-9);
    EXPECT_TRUE(res_half.theoretical_bound_numeric.has_value());
    EXPECT_DOUBLE_EQ(*res_half.theoretical_bound_numeric, 2.0);
}

TEST(LabsTest, RatioHuntSupportsCoinActivityAndHuffmanViaRouter) {
    auto coin_resp = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "ratio_hunt"},
        {"problem_type", "coin_change"},
        {"n", 4},
        {"scale_bound", 60},
        {"restarts", 5},
        {"steps_per_restart", 50},
        {"seed", 77}
    });
    ASSERT_EQ(coin_resp.exit_code, 0);
    EXPECT_GT(coin_resp.payload["worst_ratio"].get<double>(), 1.1);

    auto huff_resp = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "ratio_hunt"},
        {"problem_type", "huffman_coding"},
        {"strategy_id", "shannon_fano"},
        {"n", 5},
        {"scale_bound", 80},
        {"restarts", 4},
        {"steps_per_restart", 20},
        {"seed", 12}
    });
    ASSERT_EQ(huff_resp.exit_code, 0);
    EXPECT_GE(huff_resp.payload["worst_ratio"].get<double>(), 1.0);
}

TEST(LabsTest, ComplexityLabMeasuresDoublingLadderWithValidSlopesAndBounds) {
    auto resp = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"sizes", {8, 16, 32, 64}},
        {"repeats", 5},
        {"seed", 42}
    });
    ASSERT_EQ(resp.exit_code, 0);
    ASSERT_EQ(resp.payload["points"].size(), 4u);
    EXPECT_GT(resp.payload["empirical_oracle_slope"].get<double>(), 0.0);
    EXPECT_GE(resp.payload["oracle_r2"].get<double>(), 0.0);
    EXPECT_LE(resp.payload["oracle_r2"].get<double>(), 1.0);
    EXPECT_TRUE(resp.payload["points"][0]["greedy_doubling_exponent"].is_null());
    EXPECT_TRUE(resp.payload["points"][1]["oracle_doubling_exponent"].is_number());

    // Reject oversized Huffman ladder above subset-DP N<=12 cap
    auto bad_huff = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "huffman_coding"},
        {"sizes", {4, 8, 20}}
    });
    EXPECT_NE(bad_huff.exit_code, 0);
    EXPECT_EQ(bad_huff.payload["error_code"], "INVALID_CONFIGURATION");
}

TEST(LabsTest, ComplexityLabIsSeedDeterministicAndReportsEnvironmentMetadata) {
    auto r1 = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"strategy_id", "value_density_descending"},
        {"sizes", {8, 16, 32, 64}},
        {"warmup_iterations", 2},
        {"repeats", 5},
        {"seed", 123},
        {"timeout_ms", 10000}
    });
    auto r2 = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"strategy_id", "value_density_descending"},
        {"sizes", {8, 16, 32, 64}},
        {"warmup_iterations", 2},
        {"repeats", 5},
        {"seed", 123},
        {"timeout_ms", 10000}
    });
    auto sub = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"strategy_id", "value_density_descending"},
        {"sizes", {16, 32}},
        {"warmup_iterations", 2},
        {"repeats", 5},
        {"seed", 123},
        {"timeout_ms", 10000}
    });

    ASSERT_EQ(r1.exit_code, 0);
    ASSERT_EQ(r2.exit_code, 0);
    ASSERT_EQ(sub.exit_code, 0);

    // Deterministic config digest and per-N point seeds
    EXPECT_EQ(r1.payload["config_digest"], r2.payload["config_digest"]);
    EXPECT_EQ(r1.payload["config_digest"].get<std::string>().size(), 64u);
    EXPECT_EQ(r1.payload["points"][1]["point_seed"], r2.payload["points"][1]["point_seed"]);
    EXPECT_EQ(r1.payload["points"][1]["point_seed"], sub.payload["points"][0]["point_seed"]);

    // Underconstrained 2-point sub-ladder triggers reliability caution
    EXPECT_TRUE(r1.payload["regression_reliable"].get<bool>());
    EXPECT_FALSE(sub.payload["regression_reliable"].get<bool>());
    EXPECT_FALSE(sub.payload["regression_warning"].get<std::string>().empty());

    // Percentile ordering and environment checks
    const auto& pt = r1.payload["points"][0];
    EXPECT_LE(pt["greedy_min_ns"].get<double>(), pt["greedy_q1_ns"].get<double>());
    EXPECT_LE(pt["greedy_q1_ns"].get<double>(), pt["greedy_median_ns"].get<double>());
    EXPECT_LE(pt["greedy_median_ns"].get<double>(), pt["greedy_q3_ns"].get<double>());
    EXPECT_LE(pt["greedy_q3_ns"].get<double>(), pt["greedy_max_ns"].get<double>());
    EXPECT_NEAR(
        pt["greedy_iqr_ns"].get<double>(),
        pt["greedy_q3_ns"].get<double>() - pt["greedy_q1_ns"].get<double>(),
        1e-6
    );
    EXPECT_TRUE(pt["oracle_batch_iterations"].is_number_integer());
    EXPECT_EQ(r1.payload["environment"]["cpp_standard"], "C++20");
    EXPECT_GE(r1.payload["environment"]["logical_cpus"].get<int>(), 1);
    EXPECT_GE(r1.payload["methodology_warnings"].size(), 4u);
    EXPECT_FALSE(r1.payload["theoretical_model"]["is_asymptotic_proof"].get<bool>());
}

TEST(LabsTest, ComplexityLabRejectsInsufficientSamplesMalformedInputsAndTimeouts) {
    // 1. Insufficient repetitions (< 3)
    auto low_rep = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"sizes", {8, 16, 32, 64}},
        {"repeats", 2}
    });
    EXPECT_NE(low_rep.exit_code, 0);
    EXPECT_EQ(low_rep.payload["error_code"], "INVALID_CONFIGURATION");

    // 2. Duplicate / non-ascending size progression
    auto dup_sizes = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"sizes", {8, 8, 16}}
    });
    EXPECT_NE(dup_sizes.exit_code, 0);
    EXPECT_EQ(dup_sizes.payload["error_code"], "INVALID_CONFIGURATION");

    auto desc_sizes = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"sizes", {32, 16, 8}}
    });
    EXPECT_NE(desc_sizes.exit_code, 0);
    EXPECT_EQ(desc_sizes.payload["error_code"], "INVALID_CONFIGURATION");

    // 3. Invalid warmup or unsupported strategy
    auto bad_warmup = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"warmup_iterations", -1}
    });
    EXPECT_NE(bad_warmup.exit_code, 0);
    EXPECT_EQ(bad_warmup.payload["error_code"], "INVALID_CONFIGURATION");

    auto bad_strat = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"strategy_id", "unknown_heuristic"}
    });
    EXPECT_NE(bad_strat.exit_code, 0);
    EXPECT_EQ(bad_strat.payload["error_code"], "INVALID_CONFIGURATION");

    // 4. Tight 1 ms timeout on O(3^N) Huffman subset DP triggers deterministic timeout
    auto timed_out = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "huffman_coding"},
        {"sizes", {4, 6, 8, 10, 12}},
        {"warmup_iterations", 5},
        {"repeats", 20},
        {"timeout_ms", 1}
    });
    EXPECT_NE(timed_out.exit_code, 0);
    EXPECT_EQ(timed_out.payload["error_code"], "TIMED_OUT");
    EXPECT_EQ(timed_out.payload["status_code"], 5);
    EXPECT_TRUE(timed_out.payload["timed_out"].get<bool>());

    // 5. Reject negative unsigned fields and 64-bit->32-bit int wraparound in command router
    auto wrap_size = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"sizes", {4294967304LL, 4294967312LL}}
    });
    EXPECT_NE(wrap_size.exit_code, 0);
    EXPECT_EQ(wrap_size.payload["error_code"], "INVALID_CONFIGURATION");

    auto neg_seed = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", "knapsack_01"},
        {"seed", -1}
    });
    EXPECT_NE(neg_seed.exit_code, 0);
    EXPECT_EQ(neg_seed.payload["error_code"], "INVALID_CONFIGURATION");
}
