#include "greedybreaker/certifiers/certifiers.hpp"

#include <algorithm>
#include <limits>
#include <unordered_set>

namespace greedybreaker::certifiers {

namespace {
constexpr size_t kMaxCoinSystemSize = 25;
constexpr int64_t kMaxCoinDenomination = 10'000;
} // namespace

CoinCertifyResult certify_coin_system(const CoinCertifyRequest& req) {
    CoinCertifyResult res;
    if (req.denominations.empty()) {
        res.valid = false;
        res.error_message = "denominations list must not be empty";
        return res;
    }
    if (req.denominations.size() > kMaxCoinSystemSize) {
        res.valid = false;
        res.error_message = "denominations count exceeds maximum limit of 25";
        return res;
    }

    std::unordered_set<int64_t> seen;
    std::vector<int64_t> coins;
    coins.reserve(req.denominations.size());
    for (int64_t d : req.denominations) {
        if (d <= 0 || d > kMaxCoinDenomination) {
            res.valid = false;
            res.error_message = "All denominations must be integers in [1, 10000]";
            return res;
        }
        if (!seen.insert(d).second) {
            res.valid = false;
            res.error_message = "Duplicate denomination detected: " + std::to_string(d);
            return res;
        }
        coins.push_back(d);
    }

    std::sort(coins.begin(), coins.end());
    if (coins.front() != 1) {
        res.valid = false;
        res.error_message = "Coin system must include denomination 1 so every positive amount is representable";
        return res;
    }

    res.denominations = coins;
    res.theorem = "Kozen-Zaks (1994): if greedy fails on c_1 < ... < c_n, a counterexample exists strictly below c_{n-1} + c_n.";
    res.complexity = "O(K * (c_{n-1} + c_n))";

    const size_t n = coins.size();
    if (n == 1) {
        res.kozen_zaks_bound = 2;
        res.max_amount_checked = 1;
        res.amounts_checked = 1;
        res.verdict = "CANONICAL";
        return res;
    }

    const int64_t exclusive_bound = coins[n - 2] + coins[n - 1];
    const int64_t max_amount = exclusive_bound - 1;
    res.kozen_zaks_bound = exclusive_bound;
    res.max_amount_checked = max_amount;

    const int64_t kInf = std::numeric_limits<int64_t>::max() / 4;
    std::vector<int64_t> dp(static_cast<size_t>(max_amount + 1), kInf);
    std::vector<int64_t> dp_choice(static_cast<size_t>(max_amount + 1), -1);
    std::vector<int64_t> greedy_dp(static_cast<size_t>(max_amount + 1), kInf);
    std::vector<int64_t> greedy_choice(static_cast<size_t>(max_amount + 1), -1);
    dp[0] = 0;
    greedy_dp[0] = 0;

    int64_t checked = 0;
    for (int64_t x = 1; x <= max_amount; ++x) {
        // 1. Exact unbounded knapsack DP (independent of greedy rule)
        for (int64_t c : coins) {
            if (c > x) break;
            if (dp[static_cast<size_t>(x - c)] + 1 < dp[static_cast<size_t>(x)]) {
                dp[static_cast<size_t>(x)] = dp[static_cast<size_t>(x - c)] + 1;
                dp_choice[static_cast<size_t>(x)] = c;
            }
        }

        // 2. Greedy largest-denomination-first step
        auto it = std::upper_bound(coins.begin(), coins.end(), x);
        --it;
        int64_t gc = *it;
        greedy_choice[static_cast<size_t>(x)] = gc;
        greedy_dp[static_cast<size_t>(x)] = 1 + greedy_dp[static_cast<size_t>(x - gc)];
        ++checked;

        if (greedy_dp[static_cast<size_t>(x)] > dp[static_cast<size_t>(x)]) {
            res.verdict = "NON_CANONICAL";
            res.amounts_checked = checked;
            res.smallest_counterexample = x;
            res.greedy_count = greedy_dp[static_cast<size_t>(x)];
            res.optimal_count = dp[static_cast<size_t>(x)];
            res.gap = res.greedy_count - res.optimal_count;

            int64_t rem = x;
            while (rem > 0) {
                int64_t c = greedy_choice[static_cast<size_t>(rem)];
                res.greedy_coins.push_back(c);
                rem -= c;
            }
            rem = x;
            while (rem > 0) {
                int64_t c = dp_choice[static_cast<size_t>(rem)];
                res.optimal_coins.push_back(c);
                rem -= c;
            }
            std::sort(res.optimal_coins.rbegin(), res.optimal_coins.rend());
            return res;
        }
    }

    res.verdict = "CANONICAL";
    res.amounts_checked = checked;
    return res;
}

nlohmann::json to_json_result(const CoinCertifyResult& r) {
    nlohmann::json j{
        {"schema_version", "2.0"},
        {"command", "certify_coin"},
        {"denominations", r.denominations},
        {"verdict", r.verdict},
        {"kozen_zaks_bound", r.kozen_zaks_bound},
        {"max_amount_checked", r.max_amount_checked},
        {"amounts_checked", r.amounts_checked},
        {"complexity", r.complexity},
        {"theorem", r.theorem},
        {"smallest_counterexample", r.smallest_counterexample.has_value() ? nlohmann::json(*r.smallest_counterexample) : nlohmann::json(nullptr)},
        {"greedy_coins", r.greedy_coins},
        {"optimal_coins", r.optimal_coins},
        {"greedy_count", r.greedy_count},
        {"optimal_count", r.optimal_count},
        {"gap", r.gap}
    };
    return j;
}

} // namespace greedybreaker::certifiers
