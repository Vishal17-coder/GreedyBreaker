#include <gtest/gtest.h>
#include "greedybreaker/problems/huffman_coding.hpp"
#include "greedybreaker/core/verification_result.hpp"
#include <algorithm>
#include <map>
#include <random>

using namespace greedybreaker::problems;
using namespace greedybreaker::core;

namespace {

// Independent brute-force optimal prefix code solver for n <= 7:
// enumerates all non-increasing Kraft-tight depth tuples sum 2^{-l_i} == 1
// (since optimal tree assigns shorter depths to larger frequencies).
void enumerate_kraft_depths(
    size_t n,
    int current_depth,
    int max_depth,
    uint64_t remaining_kraft_num, // scaled by 2^max_depth
    std::vector<int>& current,
    std::vector<std::vector<int>>& out)
{
    if (current.size() == n) {
        if (remaining_kraft_num == 0) out.push_back(current);
        return;
    }
    const size_t slots_left = n - current.size();
    for (int d = current_depth; d <= max_depth; ++d) {
        uint64_t weight = 1ULL << (max_depth - d);
        if (weight > remaining_kraft_num) continue;
        if (slots_left * weight < remaining_kraft_num) break; // cannot reach sum 1
        current.push_back(d);
        enumerate_kraft_depths(n, d, max_depth, remaining_kraft_num - weight, current, out);
        current.pop_back();
    }
}

int64_t brute_force_optimal_prefix_cost(const HuffmanCodingInstance& inst,
                                        const std::map<size_t, std::vector<std::vector<int>>>& kraft_cache)
{
    std::vector<int64_t> freqs;
    freqs.reserve(inst.symbols.size());
    for (const auto& s : inst.symbols) freqs.push_back(s.frequency);
    std::sort(freqs.begin(), freqs.end(), std::greater<int64_t>());

    int64_t best = std::numeric_limits<int64_t>::max();
    for (const auto& depths : kraft_cache.at(freqs.size())) {
        int64_t cost = 0;
        for (size_t i = 0; i < freqs.size(); ++i) {
            cost += freqs[i] * depths[i];
        }
        best = std::min(best, cost);
    }
    return best;
}

} // namespace

TEST(HuffmanCodingTest, StandardHuffmanMatchesExactOptimum) {
    HuffmanCodingInstance inst;
    inst.symbols = {
        {1, "A", 45},
        {2, "B", 13},
        {3, "C", 12},
        {4, "D", 16},
        {5, "E", 9},
        {6, "F", 5}
    };

    ASSERT_TRUE(HuffmanCodingProblem::is_valid_instance(inst));

    auto greedy = HuffmanCodingProblem::solve_greedy(inst, "standard_huffman");
    auto oracle = HuffmanCodingProblem::solve_exact(inst);

    auto ver = verify(HuffmanCodingProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMAL);
    EXPECT_FALSE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy.objective_value, oracle.optimal_value);
}

TEST(HuffmanCodingTest, ShannonFanoHeuristicFailsAndIsDiscovered) {
    // Classic information-theoretic counterexample:
    // Frequencies: {36, 18, 16, 15, 15}
    // Shannon-Fano cost: 230
    // Huffman optimal cost: 228
    HuffmanCodingInstance inst;
    inst.symbols = {
        {1, "A", 36},
        {2, "B", 18},
        {3, "C", 16},
        {4, "D", 15},
        {5, "E", 15}
    };

    auto greedy = HuffmanCodingProblem::solve_greedy(inst, "shannon_fano");
    auto oracle = HuffmanCodingProblem::solve_exact(inst);

    auto ver = verify(HuffmanCodingProblem::objective(), greedy, oracle);
    EXPECT_EQ(ver.status, VerificationStatus::OPTIMALITY_FAILURE);
    EXPECT_TRUE(ver.is_counterexample);
    EXPECT_DOUBLE_EQ(greedy.objective_value, 230.0);
    EXPECT_DOUBLE_EQ(oracle.optimal_value, 228.0);
    EXPECT_DOUBLE_EQ(ver.absolute_gap, 2.0);
}

TEST(HuffmanCodingTest, SubsetDPMatchesBruteForceOver5000RandomInstances) {
    std::map<size_t, std::vector<std::vector<int>>> kraft_cache;
    for (size_t n = 2; n <= 7; ++n) {
        std::vector<int> cur;
        int max_d = static_cast<int>(n - 1);
        enumerate_kraft_depths(n, 1, max_d, 1ULL << max_d, cur, kraft_cache[n]);
    }

    std::mt19937_64 rng(20260101ULL);
    std::uniform_int_distribution<int64_t> dist_n(2, 7);
    std::uniform_int_distribution<int64_t> dist_f(1, 200);

    for (int iter = 0; iter < 5000; ++iter) {
        int64_t n = dist_n(rng);
        HuffmanCodingInstance inst;
        for (int64_t i = 1; i <= n; ++i) {
            inst.symbols.push_back({i, "S" + std::to_string(i), dist_f(rng)});
        }
        int64_t bf = brute_force_optimal_prefix_cost(inst, kraft_cache);
        auto dp = HuffmanCodingProblem::solve_exact_subset_dp(inst);
        auto huff = HuffmanCodingProblem::solve_greedy(inst, "standard_huffman");
        ASSERT_TRUE(dp.is_exact());
        ASSERT_EQ(static_cast<int64_t>(dp.optimal_value), bf) << "Failed at iter " << iter;
        ASSERT_EQ(static_cast<int64_t>(huff.objective_value), bf) << "Huffman mismatch at iter " << iter;
    }
}

TEST(HuffmanCodingTest, SubsetDPRejectsAboveLimitWithoutDelegatingToGreedy) {
    HuffmanCodingInstance inst;
    for (int64_t i = 1; i <= 15; ++i) {
        inst.symbols.push_back({i, "S" + std::to_string(i), i * 10});
    }
    auto res = HuffmanCodingProblem::solve_exact_subset_dp(inst);
    EXPECT_FALSE(res.is_exact());
}
