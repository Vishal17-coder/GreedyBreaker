#include <gtest/gtest.h>
#include "greedybreaker/certifiers/certifiers.hpp"
#include "greedybreaker/cli/command_router.hpp"
#include "greedybreaker/problems/coin_change.hpp"

#include <algorithm>
#include <random>
#include <set>
#include <vector>

using namespace greedybreaker;
using namespace greedybreaker::problems;

TEST(ProtocolRouterTest, CommandOmittedDefaultsToSearchExplicitAndUnknownCommandFailCleanly) {
    nlohmann::json omitted{
        {"experiment_id", "proto-1"},
        {"problem_type", "coin_change"},
        {"mode", "ANY"},
        {"strategy", "EXHAUSTIVE"},
        {"max_candidates", 5},
        {"search_space", {
            {"denomination_count", {{"min", 3}, {"max", 3}}},
            {"denomination_range", {{"min", 1}, {"max", 4}}},
            {"target_range", {{"min", 6}, {"max", 6}}}
        }}
    };
    auto r_omitted = cli::dispatch_command(omitted);
    EXPECT_EQ(r_omitted.exit_code, 0);
    EXPECT_EQ(r_omitted.payload["schema_version"], "2.0");
    EXPECT_EQ(r_omitted.payload["command"], "search");
    EXPECT_TRUE(r_omitted.payload.contains("search_result"));

    nlohmann::json explicit_cmd = omitted;
    explicit_cmd["schema_version"] = "2.0";
    explicit_cmd["command"] = "search";
    auto r_explicit = cli::dispatch_command(explicit_cmd);
    EXPECT_EQ(r_explicit.exit_code, 0);
    EXPECT_EQ(r_explicit.payload["search_result"]["integrity_hash"],
              r_omitted.payload["search_result"]["integrity_hash"]);

    nlohmann::json unknown{
        {"schema_version", "2.0"},
        {"command", "nonexistent_cmd"}
    };
    auto r_unknown = cli::dispatch_command(unknown);
    EXPECT_NE(r_unknown.exit_code, 0);
    EXPECT_EQ(r_unknown.payload["status"], "ERROR");
    EXPECT_EQ(r_unknown.payload["error_code"], "UNKNOWN_COMMAND");
    EXPECT_EQ(r_unknown.payload["schema_version"], "2.0");

    nlohmann::json bad_ver{
        {"schema_version", "99.9"},
        {"command", "search"}
    };
    auto r_ver = cli::dispatch_command(bad_ver);
    EXPECT_NE(r_ver.exit_code, 0);
    EXPECT_EQ(r_ver.payload["error_code"], "UNSUPPORTED_SCHEMA_VERSION");
}

TEST(CoinCertifierTest, CanonicalAndNonCanonicalSystems) {
    auto r_134 = certifiers::certify_coin_system({{1, 3, 4}});
    ASSERT_TRUE(r_134.valid);
    EXPECT_EQ(r_134.verdict, "NON_CANONICAL");
    EXPECT_EQ(r_134.kozen_zaks_bound, 7);
    ASSERT_TRUE(r_134.smallest_counterexample.has_value());
    EXPECT_EQ(*r_134.smallest_counterexample, 6);
    EXPECT_EQ(r_134.greedy_coins, (std::vector<int64_t>{4, 1, 1}));
    EXPECT_EQ(r_134.optimal_coins, (std::vector<int64_t>{3, 3}));
    EXPECT_EQ(r_134.gap, 1);

    auto r_us = certifiers::certify_coin_system({{1, 5, 10, 25}});
    ASSERT_TRUE(r_us.valid);
    EXPECT_EQ(r_us.verdict, "CANONICAL");
    EXPECT_FALSE(r_us.smallest_counterexample.has_value());
    EXPECT_EQ(r_us.kozen_zaks_bound, 35);
    EXPECT_EQ(r_us.amounts_checked, 34);

    for (int64_t c : {2, 3, 5, 7, 17, 99}) {
        auto r_pair = certifiers::certify_coin_system({{1, c}});
        ASSERT_TRUE(r_pair.valid);
        EXPECT_EQ(r_pair.verdict, "CANONICAL");
    }

    EXPECT_FALSE(certifiers::certify_coin_system({{2, 4, 5}}).valid);
    EXPECT_FALSE(certifiers::certify_coin_system({{1, 3, 3}}).valid);
    EXPECT_FALSE(certifiers::certify_coin_system({{1, 20000}}).valid);
}

TEST(CoinCertifierTest, Randomized20000SystemsMatchExactReferenceUpToTwiceBound) {
    std::mt19937_64 rng(20261130ULL);
    for (int iter = 0; iter < 20000; ++iter) {
        int k = 2 + static_cast<int>(rng() % 4); // K in [2, 5]
        std::set<int64_t> dset{1};
        while (static_cast<int>(dset.size()) < k) {
            dset.insert(2 + static_cast<int64_t>(rng() % 28));
        }
        std::vector<int64_t> coins(dset.begin(), dset.end());

        auto cert = certifiers::certify_coin_system({coins});
        ASSERT_TRUE(cert.valid);

        // Independent exact check up to 2 * Kozen-Zaks bound via CoinChangeProblem solver + DP
        int64_t twice_bound = 2 * (coins[coins.size() - 2] + coins.back());
        std::vector<int64_t> ref_dp(static_cast<size_t>(twice_bound + 1), 1'000'000);
        ref_dp[0] = 0;
        std::optional<int64_t> ref_smallest;
        for (int64_t x = 1; x <= twice_bound; ++x) {
            for (int64_t c : coins) {
                if (c <= x) ref_dp[x] = std::min(ref_dp[x], 1 + ref_dp[x - c]);
            }
            auto g = CoinChangeProblem::solve_greedy(CoinChangeInstance{coins, x});
            if (static_cast<int64_t>(g.objective_value) > ref_dp[x]) {
                ref_smallest = x;
                break;
            }
        }

        if (ref_smallest.has_value()) {
            EXPECT_EQ(cert.verdict, "NON_CANONICAL");
            ASSERT_TRUE(cert.smallest_counterexample.has_value());
            EXPECT_EQ(*cert.smallest_counterexample, *ref_smallest);
        } else {
            EXPECT_EQ(cert.verdict, "CANONICAL");
        }
    }
}

TEST(MatroidCertifierTest, PresetsAndConstructiveExchangeWitness) {
    for (const char* p : {"uniform", "partition", "graphic_k4"}) {
        certifiers::MatroidCertifyRequest req;
        req.preset = p;
        req.seed = 42;
        req.weight_trials = 25;
        auto res = certifiers::certify_matroid_system(req);
        ASSERT_TRUE(res.valid) << p;
        EXPECT_TRUE(res.axiom_non_empty);
        EXPECT_TRUE(res.axiom_hereditary);
        EXPECT_TRUE(res.axiom_exchange);
        EXPECT_EQ(res.verdict, "MATROID");
        EXPECT_TRUE(res.all_trials_matched);
        EXPECT_EQ(res.random_weight_trials.size(), 25U);
    }

    // 3-edge path matchings preset -> NOT_MATROID with A={e2}, B={e1,e3}
    certifiers::MatroidCertifyRequest p3;
    p3.preset = "path3_matchings";
    auto r3 = certifiers::certify_matroid_system(p3);
    ASSERT_TRUE(r3.valid);
    EXPECT_EQ(r3.verdict, "NOT_MATROID");
    EXPECT_EQ(r3.axiom_violated, "EXCHANGE");
    EXPECT_EQ(r3.witness_a, (std::vector<int>{1}));
    EXPECT_EQ(r3.witness_b, (std::vector<int>{0, 2}));
    EXPECT_EQ(r3.witness_weights, (std::vector<int64_t>{2, 3, 2}));
    EXPECT_EQ(r3.witness_greedy_value, 3);
    EXPECT_EQ(r3.witness_optimal_value, 4);
    EXPECT_LT(r3.witness_greedy_value, r3.witness_optimal_value);

    // Custom exchange failure n=4 verifying generic constructive weighting k(k+2) < (k+1)^2
    certifiers::MatroidCertifyRequest custom;
    custom.ground_set_size = 4;
    custom.independent_sets = {{}, {0}, {1}, {2}, {3}, {0, 1}, {2, 3}, {1, 2}};
    // {0, 1} size 2, {2, 3} size 2 -> OK; wait {0} size 1 vs {2,3} size 2 has NO exchange!
    auto rc = certifiers::certify_matroid_system(custom);
    ASSERT_TRUE(rc.valid);
    EXPECT_EQ(rc.verdict, "NOT_MATROID");
    EXPECT_EQ(rc.axiom_violated, "EXCHANGE");
    EXPECT_LT(rc.witness_greedy_value, rc.witness_optimal_value);

    // Bounds check n > 12 rejected cleanly
    certifiers::MatroidCertifyRequest bad_n;
    bad_n.ground_set_size = 13;
    bad_n.independent_sets = {{}};
    EXPECT_FALSE(certifiers::certify_matroid_system(bad_n).valid);
}
