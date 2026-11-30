#include <gtest/gtest.h>
#include "greedybreaker/search/search_engine.hpp"
#include "greedybreaker/search/search_space.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"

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

    auto res1 = SearchEngine::run(cfg1);
    auto res2 = SearchEngine::run(cfg2);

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
