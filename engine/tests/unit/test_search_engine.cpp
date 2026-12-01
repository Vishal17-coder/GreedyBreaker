#include <gtest/gtest.h>
#include <limits>
#include "greedybreaker/search/search_engine.hpp"
#include "greedybreaker/search/search_space.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"
#include "greedybreaker/problems/fractional_knapsack.hpp"

using namespace greedybreaker::search;
using namespace greedybreaker::core;

TEST(SearchEngineTest, CoinChangeExhaustiveDiscovery) {
    SearchConfig cfg;
    cfg.experiment_id = "test_coin_change_exhaustive";
    cfg.problem_type = "coin_change";
    cfg.strategy_id = "largest_denomination_first";
    cfg.mode = SearchMode::ANY;
    cfg.strategy = SearchStrategy::EXHAUSTIVE;
    cfg.max_candidates = 500;
    cfg.max_time_ms = 2000;

    CoinChangeSearchSpace space;
    space.denomination_count = {3, 3};
    space.denomination_range = {1, 10};
    space.target_range = {1, 15};
    cfg.search_space = space;

    auto res = SearchEngine::run(cfg);
    EXPECT_TRUE(res.status.ok());
    EXPECT_TRUE(res.has_counterexample);
    EXPECT_GT(res.instances_evaluated, 0);
    EXPECT_GT(res.counterexamples_found, 0);

    // Verify discovered instance is indeed a valid counterexample
    auto inst = res.best_instance.get<greedybreaker::problems::CoinChangeInstance>();
    auto greedy = greedybreaker::problems::CoinChangeProblem::solve_greedy(inst);
    auto oracle = greedybreaker::problems::CoinChangeProblem::solve_exact_dp(inst);
    auto ver = verify(ObjectiveDirection::MINIMIZE, greedy, oracle);
    EXPECT_TRUE(ver.is_counterexample);
}

TEST(SearchEngineTest, CoinChangeProfileMode) {
    SearchConfig cfg;
    cfg.experiment_id = "test_coin_profile";
    cfg.problem_type = "coin_change";
    cfg.mode = SearchMode::PROFILE;
    cfg.strategy = SearchStrategy::GUIDED;
    cfg.max_candidates = 50;

    CoinChangeSearchSpace space;
    space.denomination_count = {3, 3};
    space.denomination_range = {1, 15};
    space.target_range = {1, 30};
    cfg.search_space = space;

    auto res = SearchEngine::run(cfg);
    EXPECT_TRUE(res.status.ok());
    EXPECT_GT(res.instances_evaluated, 0);
    EXPECT_GT(res.counterexamples_found, 0);
    EXPECT_GT(res.failure_rate, 0.0);
    EXPECT_GT(res.average_gap, 0.0);
}

TEST(SearchEngineTest, Knapsack01DiscoversFailureWhileFractionalFindsZero) {
    SearchConfig cfg_01;
    cfg_01.experiment_id = "knapsack_01_search";
    cfg_01.problem_type = "knapsack_01";
    cfg_01.strategy_id = "value_density_descending";
    cfg_01.mode = SearchMode::ANY;
    cfg_01.strategy = SearchStrategy::GUIDED;
    cfg_01.max_candidates = 20;

    auto res_01 = SearchEngine::run(cfg_01);
    EXPECT_TRUE(res_01.status.ok());
    EXPECT_TRUE(res_01.has_counterexample);

    // Contrast with Fractional Knapsack under the exact same density strategy
    SearchConfig cfg_frac = cfg_01;
    cfg_frac.problem_type = "fractional_knapsack";
    auto res_frac = SearchEngine::run(cfg_frac);
    EXPECT_FALSE(res_frac.has_counterexample);
    EXPECT_EQ(res_frac.counterexamples_found, 0);
    EXPECT_EQ(res_frac.status.code(), ErrorCode::NO_COUNTEREXAMPLE_FOUND);
}

TEST(SearchEngineTest, ActivitySelectionInvarianceTest) {
    // Optimal strategy: Earliest Finish Time must produce 0 counterexamples
    SearchConfig cfg;
    cfg.experiment_id = "activity_invariance";
    cfg.problem_type = "activity_selection";
    cfg.strategy_id = "earliest_finish_time";
    cfg.mode = SearchMode::PROFILE;
    cfg.strategy = SearchStrategy::RANDOMIZED;
    cfg.random_seed = 12345;
    cfg.max_candidates = 100;

    auto res = SearchEngine::run(cfg);
    EXPECT_EQ(res.counterexamples_found, 0);
    EXPECT_FALSE(res.has_counterexample);
    EXPECT_EQ(res.status.code(), ErrorCode::NO_COUNTEREXAMPLE_FOUND);
}

TEST(SearchEngineTest, ReproducibilityWithIdenticalSeed) {
    SearchConfig cfg1;
    cfg1.experiment_id = "repro_test";
    cfg1.problem_type = "coin_change";
    cfg1.mode = SearchMode::ANY;
    cfg1.strategy = SearchStrategy::RANDOMIZED;
    cfg1.random_seed = 987654321ULL;
    cfg1.max_candidates = 100;

    SearchConfig cfg2 = cfg1;
    cfg2.experiment_id = "different_experiment_id_same_config";

    auto res1 = SearchEngine::run(cfg1);
    auto res2 = SearchEngine::run(cfg2);

    EXPECT_EQ(res1.integrity_hash.size(), 64U);
    EXPECT_EQ(res1.result_digest.size(), 64U);
    EXPECT_EQ(res1.integrity_hash, res2.integrity_hash);
    EXPECT_EQ(res1.result_digest, res2.result_digest);

    SearchConfig cfg3 = cfg1;
    cfg3.random_seed = 987654322ULL;
    auto res3 = SearchEngine::run(cfg3);
    EXPECT_NE(res1.integrity_hash, res3.integrity_hash);

    EXPECT_EQ(res1.instances_evaluated, res2.instances_evaluated);
    EXPECT_EQ(res1.counterexamples_found, res2.counterexamples_found);
    EXPECT_EQ(res1.has_counterexample, res2.has_counterexample);
    if (res1.has_counterexample) {
        EXPECT_EQ(res1.best_instance, res2.best_instance);
        EXPECT_DOUBLE_EQ(res1.best_verification.absolute_gap, res2.best_verification.absolute_gap);
    }
}

TEST(SearchEngineTest, RespectsOracleIdAndRejectsUnknownIds) {
    SearchConfig cfg_bfs;
    cfg_bfs.experiment_id = "bfs_oracle_test";
    cfg_bfs.problem_type = "coin_change";
    cfg_bfs.strategy_id = "largest_denomination_first";
    cfg_bfs.oracle_id = "bfs_exact";
    cfg_bfs.mode = SearchMode::ANY;
    cfg_bfs.strategy = SearchStrategy::GUIDED;
    cfg_bfs.max_candidates = 20;
    auto res_bfs = SearchEngine::run(cfg_bfs);
    ASSERT_TRUE(res_bfs.has_counterexample);
    EXPECT_NE(res_bfs.best_oracle.oracle_method.find("Breadth-First Search"), std::string::npos);

    SearchConfig cfg_exh;
    cfg_exh.experiment_id = "exh_oracle_test";
    cfg_exh.problem_type = "knapsack_01";
    cfg_exh.strategy_id = "value_density_descending";
    cfg_exh.oracle_id = "exhaustive_exact";
    cfg_exh.mode = SearchMode::ANY;
    cfg_exh.strategy = SearchStrategy::GUIDED;
    cfg_exh.max_candidates = 20;
    auto res_exh = SearchEngine::run(cfg_exh);
    ASSERT_TRUE(res_exh.has_counterexample);
    EXPECT_NE(res_exh.best_oracle.oracle_method.find("Exhaustive Subset Search"), std::string::npos);

    SearchConfig cfg_bad = cfg_bfs;
    cfg_bad.oracle_id = "non_existent_oracle";
    auto res_bad = SearchEngine::run(cfg_bad);
    EXPECT_EQ(res_bad.status.code(), ErrorCode::INVALID_CONFIGURATION);
}

TEST(SearchEngineTest, TrueExhaustiveAndHonestPartialCoverageAcrossFamilies) {
    // 1. Knapsack EXHAUSTIVE completes full small space (2^2 * 2 = 8? Wait: w[1,2], v[1,2], n=2, cap=2..2 -> 16)
    SearchConfig cfg_full;
    cfg_full.problem_type = "knapsack_01";
    cfg_full.strategy_id = "value_density_descending";
    cfg_full.mode = SearchMode::PROFILE;
    cfg_full.strategy = SearchStrategy::EXHAUSTIVE;
    cfg_full.max_candidates = 100;
    KnapsackSearchSpace ks;
    ks.item_count = {2, 2};
    ks.weight_range = {1, 2};
    ks.value_range = {1, 2};
    ks.capacity_range = {2, 2};
    cfg_full.search_space = ks;

    auto res_full = SearchEngine::run(cfg_full);
    EXPECT_EQ(res_full.estimated_space_size, 16ULL);
    EXPECT_EQ(res_full.instances_evaluated, 16ULL);
    EXPECT_EQ(res_full.coverage, SearchCoverage::EXHAUSTIVE);
    EXPECT_DOUBLE_EQ(res_full.coverage_ratio, 1.0);

    // 2. Capped EXHAUSTIVE must report PARTIAL & SEARCH_INCOMPLETE, never EXHAUSTIVE
    SearchConfig cfg_partial = cfg_full;
    cfg_partial.max_candidates = 5;
    auto res_partial = SearchEngine::run(cfg_partial);
    EXPECT_EQ(res_partial.instances_evaluated, 5ULL);
    EXPECT_EQ(res_partial.coverage, SearchCoverage::PARTIAL);
    EXPECT_EQ(res_partial.status.code(), ErrorCode::SEARCH_INCOMPLETE);
    EXPECT_NEAR(res_partial.coverage_ratio, 5.0 / 16.0, 1e-9);

    // 3. Activity Selection EXHAUSTIVE small space (n=2, s in [0,1], d in [1,2] -> 4^2 = 16)
    SearchConfig cfg_act;
    cfg_act.problem_type = "activity_selection";
    cfg_act.strategy_id = "earliest_finish_time";
    cfg_act.mode = SearchMode::PROFILE;
    cfg_act.strategy = SearchStrategy::EXHAUSTIVE;
    cfg_act.max_candidates = 100;
    ActivitySelectionSearchSpace as;
    as.activity_count = {2, 2};
    as.time_range = {0, 1};
    as.duration_range = {1, 2};
    cfg_act.search_space = as;
    auto res_act = SearchEngine::run(cfg_act);
    EXPECT_EQ(res_act.instances_evaluated, 16ULL);
    EXPECT_EQ(res_act.coverage, SearchCoverage::EXHAUSTIVE);
    EXPECT_EQ(res_act.counterexamples_found, 0ULL);

    // 4. Huffman Coding EXHAUSTIVE small space (n=2, f in [1,4] -> 16)
    SearchConfig cfg_huff;
    cfg_huff.problem_type = "huffman_coding";
    cfg_huff.strategy_id = "standard_huffman";
    cfg_huff.mode = SearchMode::PROFILE;
    cfg_huff.strategy = SearchStrategy::EXHAUSTIVE;
    cfg_huff.max_candidates = 100;
    HuffmanCodingSearchSpace hs;
    hs.symbol_count = {2, 2};
    hs.frequency_range = {1, 4};
    cfg_huff.search_space = hs;
    auto res_huff = SearchEngine::run(cfg_huff);
    EXPECT_EQ(res_huff.instances_evaluated, 16ULL);
    EXPECT_EQ(res_huff.coverage, SearchCoverage::EXHAUSTIVE);
    EXPECT_EQ(res_huff.counterexamples_found, 0ULL);
}

TEST(SearchEngineTest, GuidedAndHybridWorkAcrossAllFamilies) {
    // Guided Activity Selection (shortest_interval fails immediately on guided bridge trap)
    SearchConfig cfg_act;
    cfg_act.problem_type = "activity_selection";
    cfg_act.strategy_id = "shortest_interval";
    cfg_act.mode = SearchMode::ANY;
    cfg_act.strategy = SearchStrategy::GUIDED;
    cfg_act.max_candidates = 10;
    auto res_act = SearchEngine::run(cfg_act);
    EXPECT_TRUE(res_act.has_counterexample);
    EXPECT_EQ(res_act.coverage, SearchCoverage::SAMPLED);

    // Guided Huffman (shannon_fano fails on guided split trap)
    SearchConfig cfg_huff;
    cfg_huff.problem_type = "huffman_coding";
    cfg_huff.strategy_id = "shannon_fano";
    cfg_huff.mode = SearchMode::ANY;
    cfg_huff.strategy = SearchStrategy::GUIDED;
    cfg_huff.max_candidates = 10;
    auto res_huff = SearchEngine::run(cfg_huff);
    EXPECT_TRUE(res_huff.has_counterexample);
    EXPECT_EQ(res_huff.coverage, SearchCoverage::SAMPLED);

    // Hybrid Coin Change is deterministic with identical seed
    SearchConfig cfg_hyb;
    cfg_hyb.problem_type = "coin_change";
    cfg_hyb.mode = SearchMode::PROFILE;
    cfg_hyb.strategy = SearchStrategy::HYBRID;
    cfg_hyb.random_seed = 777;
    cfg_hyb.max_candidates = 30;
    auto h1 = SearchEngine::run(cfg_hyb);
    auto h2 = SearchEngine::run(cfg_hyb);
    EXPECT_EQ(h1.instances_evaluated, 30ULL);
    EXPECT_EQ(h1.counterexamples_found, h2.counterexamples_found);
    EXPECT_EQ(h1.coverage, SearchCoverage::SAMPLED);
}

TEST(SearchEngineTest, CoverageCodePathsCapHitEarlyStopAndTimeout) {
    // 1. Candidate cap hit on EXHAUSTIVE coin_change -> PARTIAL with exact space_size / evaluated / coverage_fraction
    SearchConfig cfg_cap;
    cfg_cap.problem_type = "coin_change";
    cfg_cap.strategy_id = "largest_denomination_first";
    cfg_cap.mode = SearchMode::PROFILE;
    cfg_cap.strategy = SearchStrategy::EXHAUSTIVE;
    cfg_cap.max_candidates = 10;
    cfg_cap.max_time_ms = 5000;
    CoinChangeSearchSpace cs_cap;
    cs_cap.denomination_count = {3, 3};
    cs_cap.denomination_range = {1, 6}; // C(6, 3) = 20 combos
    cs_cap.target_range = {5, 6};       // x 2 targets = 40 total space
    cfg_cap.search_space = cs_cap;

    auto res_cap = SearchEngine::run(cfg_cap);
    EXPECT_EQ(res_cap.status.code(), ErrorCode::SEARCH_INCOMPLETE);
    EXPECT_EQ(res_cap.coverage, SearchCoverage::PARTIAL);
    EXPECT_EQ(res_cap.estimated_space_size, 40ULL);
    EXPECT_EQ(res_cap.instances_evaluated, 10ULL);
    EXPECT_NEAR(res_cap.coverage_ratio, 10.0 / 40.0, 1e-12);

    nlohmann::json j_cap = res_cap;
    EXPECT_EQ(j_cap["coverage"], "PARTIAL");
    EXPECT_EQ(j_cap["space_size"], 40ULL);
    EXPECT_EQ(j_cap["evaluated"], 10ULL);
    EXPECT_NEAR(j_cap["coverage_fraction"].get<double>(), 0.25, 1e-12);

    // 2. Early stop (ANY mode) during EXHAUSTIVE before space completed -> PARTIAL
    SearchConfig cfg_early = cfg_cap;
    cfg_early.mode = SearchMode::ANY;
    cfg_early.max_candidates = 100;
    cs_cap.denomination_range = {1, 8}; // C(8,3)=56
    cs_cap.target_range = {5, 12};      // x 8 = 448 total
    cfg_early.search_space = cs_cap;

    auto res_early = SearchEngine::run(cfg_early);
    EXPECT_TRUE(res_early.has_counterexample);
    EXPECT_EQ(res_early.status.code(), ErrorCode::SUCCESS);
    EXPECT_EQ(res_early.coverage, SearchCoverage::PARTIAL);
    EXPECT_LT(res_early.instances_evaluated, res_early.estimated_space_size);
    EXPECT_NEAR(res_early.coverage_ratio,
        static_cast<double>(res_early.instances_evaluated) / static_cast<double>(res_early.estimated_space_size),
        1e-12);

    // 3. Timeout on EXHAUSTIVE -> TIMED_OUT + PARTIAL; timeout on RANDOMIZED -> TIMED_OUT + SAMPLED
    SearchConfig cfg_to_exh = cfg_cap;
    cfg_to_exh.max_time_ms = 0;
    auto res_to_exh = SearchEngine::run(cfg_to_exh);
    EXPECT_EQ(res_to_exh.status.code(), ErrorCode::TIMED_OUT);
    EXPECT_EQ(res_to_exh.coverage, SearchCoverage::PARTIAL);
    EXPECT_EQ(res_to_exh.instances_evaluated, 0ULL);
    EXPECT_DOUBLE_EQ(res_to_exh.coverage_ratio, 0.0);

    SearchConfig cfg_to_rnd = cfg_cap;
    cfg_to_rnd.strategy = SearchStrategy::RANDOMIZED;
    cfg_to_rnd.max_time_ms = 0;
    auto res_to_rnd = SearchEngine::run(cfg_to_rnd);
    EXPECT_EQ(res_to_rnd.status.code(), ErrorCode::TIMED_OUT);
    EXPECT_EQ(res_to_rnd.coverage, SearchCoverage::SAMPLED);
    EXPECT_EQ(res_to_rnd.instances_evaluated, 0ULL);
}

TEST(SearchEngineTest, PreventsInfiniteLoopFalseExhaustiveAndOverflows) {
    // 1. Coin change with denomination_count.max > denomination_range.span() must not spin infinitely in GUIDED/RANDOMIZED
    SearchConfig coin_tight;
    coin_tight.problem_type = "coin_change";
    coin_tight.strategy_id = "largest_denomination_first";
    coin_tight.mode = SearchMode::PROFILE;
    coin_tight.strategy = SearchStrategy::GUIDED;
    coin_tight.max_candidates = 10;
    coin_tight.max_time_ms = 1000;
    CoinChangeSearchSpace cs_tight;
    cs_tight.denomination_count = {2, 4};
    cs_tight.denomination_range = {1, 2}; // span = 2 < max=4
    cs_tight.target_range = {4, 6};
    coin_tight.search_space = cs_tight;
    auto res_coin = SearchEngine::run(coin_tight);
    EXPECT_TRUE(res_coin.status.ok() || res_coin.status.code() == ErrorCode::NO_COUNTEREXAMPLE_FOUND);
    EXPECT_LE(res_coin.instances_evaluated, 10ULL);

    // 2. Set cover with universe_size > 10 in EXHAUSTIVE must NOT report NO_COUNTEREXAMPLE_FOUND with 0 evals
    SearchConfig sc_large_u;
    sc_large_u.problem_type = "set_cover";
    sc_large_u.strategy = SearchStrategy::EXHAUSTIVE;
    sc_large_u.mode = SearchMode::PROFILE;
    sc_large_u.max_candidates = 100;
    sc_large_u.search_space = {
        {"universe_size", {{"min", 11}, {"max", 12}}},
        {"subset_count", {{"min", 2}, {"max", 3}}},
        {"subset_size_range", {{"min", 2}, {"max", 4}}}
    };
    auto res_sc_large = SearchEngine::run(sc_large_u);
    EXPECT_EQ(res_sc_large.instances_evaluated, 0ULL);
    EXPECT_EQ(res_sc_large.coverage, SearchCoverage::PARTIAL);
    EXPECT_EQ(res_sc_large.status.code(), ErrorCode::SEARCH_INCOMPLETE);

    // 3. Set cover EXHAUSTIVE cardinality matches actual evaluated unordered tuples
    SearchConfig sc_exact;
    sc_exact.problem_type = "set_cover";
    sc_exact.strategy = SearchStrategy::EXHAUSTIVE;
    sc_exact.mode = SearchMode::PROFILE;
    sc_exact.max_candidates = 500;
    sc_exact.search_space = {
        {"universe_size", {{"min", 3}, {"max", 3}}},
        {"subset_count", {{"min", 3}, {"max", 3}}},
        {"subset_size_range", {{"min", 1}, {"max", 3}}}
    };
    auto res_sc_exact = SearchEngine::run(sc_exact);
    EXPECT_EQ(res_sc_exact.coverage, SearchCoverage::EXHAUSTIVE);
    EXPECT_EQ(res_sc_exact.instances_evaluated, res_sc_exact.estimated_space_size);

    // 4. Bin packing cardinality respects size <= capacity clamp
    SearchConfig bp_exact;
    bp_exact.problem_type = "bin_packing";
    bp_exact.strategy = SearchStrategy::EXHAUSTIVE;
    bp_exact.mode = SearchMode::PROFILE;
    bp_exact.max_candidates = 500;
    bp_exact.search_space = {
        {"item_count", {{"min", 2}, {"max", 2}}},
        {"size_range", {{"min", 1}, {"max", 5}}},
        {"capacity_range", {{"min", 3}, {"max", 3}}}
    };
    auto res_bp_exact = SearchEngine::run(bp_exact);
    EXPECT_EQ(res_bp_exact.coverage, SearchCoverage::EXHAUSTIVE);
    EXPECT_EQ(res_bp_exact.estimated_space_size, 9ULL);
    EXPECT_EQ(res_bp_exact.instances_evaluated, 9ULL);

    // 5. IntRange::span() handles INT64_MAX safely without signed overflow
    IntRange wide{0, std::numeric_limits<int64_t>::max()};
    EXPECT_EQ(wide.span(), std::numeric_limits<int64_t>::max());

    // 6. Fractional knapsack rejects non-finite NaN/Inf inputs cleanly
    greedybreaker::problems::FractionalKnapsackInstance bad_frac{
        {{1, std::numeric_limits<double>::quiet_NaN(), 2.0}},
        5.0
    };
    EXPECT_FALSE(greedybreaker::problems::FractionalKnapsackProblem::is_valid_instance(bad_frac));
}
