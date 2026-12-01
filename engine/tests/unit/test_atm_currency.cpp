#include <gtest/gtest.h>

#include "greedybreaker/certifiers/certifiers.hpp"
#include "greedybreaker/cli/command_router.hpp"

using namespace greedybreaker::certifiers;
using namespace greedybreaker::cli;

TEST(AtmCurrencyTest, BoundedAtmGreedyFailsOptimalExistsOn500_200_100) {
    AtmAuditRequest req;
    req.denominations = {500, 200, 100};
    req.counts = {1, 3, 0};
    req.min_amount = 600;
    req.max_amount = 600;
    req.step = 100;
    req.mc_trials = 0;

    auto res = audit_bounded_atm(req);
    ASSERT_TRUE(res.valid);
    ASSERT_EQ(res.outcomes.size(), 1u);
    EXPECT_EQ(res.outcomes[0].outcome, "GREEDY_FAILS_OPTIMAL_EXISTS");
    EXPECT_FALSE(res.outcomes[0].greedy_feasible);
    EXPECT_TRUE(res.outcomes[0].optimal_feasible);
    EXPECT_EQ(res.outcomes[0].optimal_notes, 3); // 3 x 200
    EXPECT_EQ(res.greedy_fail_optimal_ok_count, 1);
}

TEST(AtmCurrencyTest, BoundedAtmExtraNotesOnLimitedSmallDenominations) {
    // Stock: 1x4, 3x3, 1x1 -> target 6: greedy uses 4+1+... wait: 1+4=5 (fails!),
    // let's stock 2x1 so greedy uses 4+1+1 (3 notes) while optimal uses 3+3 (2 notes).
    AtmAuditRequest req;
    req.denominations = {4, 3, 1};
    req.counts = {1, 2, 2};
    req.min_amount = 6;
    req.max_amount = 6;
    req.step = 1;
    req.mc_trials = 0;

    auto res = audit_bounded_atm(req);
    ASSERT_TRUE(res.valid);
    ASSERT_EQ(res.outcomes.size(), 1u);
    EXPECT_EQ(res.outcomes[0].outcome, "EXTRA_NOTES");
    EXPECT_EQ(res.outcomes[0].greedy_notes, 3);
    EXPECT_EQ(res.outcomes[0].optimal_notes, 2);
    EXPECT_EQ(res.outcomes[0].extra_notes, 1);
    EXPECT_EQ(res.extra_note_count, 1);
}

TEST(AtmCurrencyTest, MonteCarloDepletionIsSeedDeterministic) {
    AtmAuditRequest req;
    req.denominations = {500, 200, 100};
    req.counts = {3, 6, 3};
    req.min_amount = 200;
    req.max_amount = 1000;
    req.step = 200;
    req.seed = 2026;
    req.mc_trials = 40;

    auto r1 = to_json_result(audit_bounded_atm(req));
    auto r2 = to_json_result(audit_bounded_atm(req));
    EXPECT_EQ(r1.dump(), r2.dump());
    EXPECT_EQ(r1["monte_carlo"].size(), 5u);
}

TEST(AtmCurrencyTest, RepairCoinSystemMakes134CanonicalByAdding2) {
    auto rep = repair_coin_system({1, 3, 4});
    ASSERT_TRUE(rep.valid);
    EXPECT_EQ(rep.status, "REPAIRED");
    EXPECT_FALSE(rep.already_canonical);
    ASSERT_TRUE(rep.added_denomination.has_value());
    EXPECT_EQ(*rep.added_denomination, 2);
    EXPECT_EQ(rep.repaired_denominations, (std::vector<int64_t>{1, 2, 3, 4}));

    auto recheck = certify_coin_system({rep.repaired_denominations});
    EXPECT_TRUE(recheck.valid);
    EXPECT_EQ(recheck.verdict, "CANONICAL");
}

TEST(AtmCurrencyTest, EuroDenominationsAndPreDecimalGbpAuditViaRouter) {
    // EUR in cents (largest denomination 20000) should be certified canonical
    auto eur_resp = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "coin_audit"},
        {"denominations", {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000}}
    });
    ASSERT_EQ(eur_resp.exit_code, 0);
    EXPECT_EQ(eur_resp.payload["verdict"], "CANONICAL");
    EXPECT_EQ(eur_resp.payload["max_extra_coins"], 0);

    // Pre-1971 UK coinage {1, 3, 6, 12, 24, 30, 60} fails at 48 (24+24 vs 30+12+6)
    auto pre_resp = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "coin_audit"},
        {"denominations", {1, 3, 6, 12, 24, 30, 60}}
    });
    ASSERT_EQ(pre_resp.exit_code, 0);
    EXPECT_EQ(pre_resp.payload["verdict"], "NON_CANONICAL");
    EXPECT_EQ(pre_resp.payload["smallest_counterexample"], 48);
    EXPECT_GE(pre_resp.payload["max_extra_coins"].get<int64_t>(), 1);
}

TEST(AtmCurrencyTest, AtmBoundsValidationRejectsExcessiveGridOrCounts) {
    auto bad_grid = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "atm_audit"},
        {"denominations", {100, 50}},
        {"counts", {10, 10}},
        {"min_amount", 1},
        {"max_amount", 500},
        {"step", 1}
    });
    EXPECT_NE(bad_grid.exit_code, 0);
    EXPECT_EQ(bad_grid.payload["error_code"], "INVALID_CONFIGURATION");

    auto bad_stock = dispatch_command({
        {"schema_version", "2.0"},
        {"command", "atm_audit"},
        {"denominations", {100}},
        {"counts", {500}},
        {"min_amount", 100},
        {"max_amount", 100},
        {"step", 100}
    });
    EXPECT_NE(bad_stock.exit_code, 0);
}

TEST(AtmCurrencyTest, VerifiedWorldCurrenciesAndScalingVariantsAuditViaRouter) {
    struct Case {
        std::vector<int64_t> denoms;
        std::string expected_verdict;
        int64_t expected_bound;
        int64_t expected_cx;
    };

    const std::vector<Case> cases = {
        // USD with $2 Federal Reserve note (200c) included
        {{1, 5, 10, 25, 50, 100, 200, 500, 1000, 2000, 5000, 10000}, "CANONICAL", 15000, -1},
        // EUR active Europa series + 8 coins, and with legal-tender EUR 500 (50000c)
        {{1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000}, "CANONICAL", 70000, -1},
        // INR active whole-rupee and 50-paise GCD-scaled legal-tender variant (1 unit = 0.50 INR)
        {{1, 2, 5, 10, 20, 50, 100, 200, 500}, "CANONICAL", 700, -1},
        {{1, 2, 4, 10, 20, 40, 100, 200, 400, 1000}, "CANONICAL", 1400, -1},
        // GBP (BoE polymer + Royal Mint coins) and with Scottish/NI GBP 100 (10000p)
        {{1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000}, "CANONICAL", 7000, -1},
        {{1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000}, "CANONICAL", 15000, -1},
        // JPY with valid 2,000-yen note listed on BOJ Notes Currently Issued
        {{1, 5, 10, 50, 100, 500, 1000, 2000, 5000, 10000}, "CANONICAL", 15000, -1},
        // Pre-1971 GBP halfpenny-scaled (1 unit = 0.5d -> 48d = 96) & without commemorative 60d crown
        {{1, 2, 6, 12, 24, 48, 60, 120}, "NON_CANONICAL", 180, 96},
        {{1, 3, 6, 12, 24, 30}, "NON_CANONICAL", 54, 48},
    };

    for (const auto& c : cases) {
        auto resp = dispatch_command({
            {"schema_version", "2.0"},
            {"command", "coin_audit"},
            {"denominations", c.denoms}
        });
        ASSERT_EQ(resp.exit_code, 0);
        EXPECT_EQ(resp.payload["verdict"], c.expected_verdict);
        EXPECT_EQ(resp.payload["kozen_zaks_bound"], c.expected_bound);
        if (c.expected_cx < 0) {
            EXPECT_TRUE(resp.payload["smallest_counterexample"].is_null());
            EXPECT_EQ(resp.payload["max_extra_coins"], 0);
        } else {
            EXPECT_EQ(resp.payload["smallest_counterexample"], c.expected_cx);
        }
    }
}
