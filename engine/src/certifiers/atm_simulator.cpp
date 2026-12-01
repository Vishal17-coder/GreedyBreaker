#include "greedybreaker/certifiers/certifiers.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <random>
#include <unordered_set>

namespace greedybreaker::certifiers {

namespace {
constexpr size_t kMaxAtmDenoms = 12;
constexpr int64_t kMaxAtmDenomVal = 50'000;
constexpr int64_t kMaxAtmCountPerCassette = 200;
constexpr int64_t kMaxAtmAmount = 50'000;
constexpr int kMaxAtmAuditPoints = 250;
constexpr int kMaxMcTrials = 200;

// Runs greedy descending dispensing respecting cassette stock limits.
std::pair<bool, std::vector<int64_t>> dispense_greedy_bounded(
    const std::vector<int64_t>& sorted_desc_denoms,
    const std::vector<int64_t>& counts_for_desc,
    int64_t amount)
{
    std::vector<int64_t> used(sorted_desc_denoms.size(), 0);
    int64_t rem = amount;
    for (size_t i = 0; i < sorted_desc_denoms.size() && rem > 0; ++i) {
        int64_t d = sorted_desc_denoms[i];
        int64_t take = std::min(counts_for_desc[i], rem / d);
        used[i] = take;
        rem -= take * d;
    }
    return {rem == 0, used};
}

// Precomputes exact bounded minimum-note DP over binary-split bundles up to max_amt.
struct BoundedDpTable {
    std::vector<int64_t> min_notes;
    std::vector<int> chosen_bundle;
    struct Bundle {
        size_t denom_idx;
        int64_t mult;
        int64_t value;
    };
    std::vector<Bundle> bundles;
};

BoundedDpTable solve_bounded_atm_dp_all(
    const std::vector<int64_t>& denoms,
    const std::vector<int64_t>& counts,
    int64_t max_amt)
{
    const int64_t kInf = std::numeric_limits<int64_t>::max() / 4;
    BoundedDpTable tbl;
    tbl.min_notes.assign(static_cast<size_t>(max_amt + 1), kInf);
    tbl.chosen_bundle.assign(static_cast<size_t>(max_amt + 1), -1);
    tbl.min_notes[0] = 0;

    for (size_t i = 0; i < denoms.size(); ++i) {
        int64_t rem_count = counts[i];
        int64_t pow2 = 1;
        while (rem_count > 0) {
            int64_t take = std::min(pow2, rem_count);
            rem_count -= take;
            int64_t bundle_val = take * denoms[i];
            if (bundle_val <= max_amt) {
                int b_idx = static_cast<int>(tbl.bundles.size());
                tbl.bundles.push_back({i, take, bundle_val});
                for (int64_t a = max_amt; a >= bundle_val; --a) {
                    int64_t prev = tbl.min_notes[static_cast<size_t>(a - bundle_val)];
                    if (prev + take < tbl.min_notes[static_cast<size_t>(a)]) {
                        tbl.min_notes[static_cast<size_t>(a)] = prev + take;
                        tbl.chosen_bundle[static_cast<size_t>(a)] = b_idx;
                    }
                }
            }
            pow2 <<= 1;
        }
    }
    return tbl;
}

std::vector<int64_t> backtrack_dp_breakdown(
    const BoundedDpTable& tbl,
    size_t denom_count,
    int64_t amount)
{
    std::vector<int64_t> used(denom_count, 0);
    int64_t cur = amount;
    while (cur > 0) {
        int b_idx = tbl.chosen_bundle[static_cast<size_t>(cur)];
        if (b_idx < 0) break;
        const auto& b = tbl.bundles[static_cast<size_t>(b_idx)];
        used[b.denom_idx] += b.mult;
        cur -= b.value;
    }
    return used;
}

} // namespace

CoinAuditStats measure_coin_extra_cost(const std::vector<int64_t>& sorted_coins, int64_t max_n) {
    CoinAuditStats stats;
    if (sorted_coins.empty() || sorted_coins.front() != 1 || max_n <= 0) {
        return stats;
    }
    int64_t bound_cap = std::min<int64_t>(max_n, 2000);
    const int64_t kInf = std::numeric_limits<int64_t>::max() / 4;
    std::vector<int64_t> dp(static_cast<size_t>(bound_cap + 1), kInf);
    std::vector<int64_t> greedy(static_cast<size_t>(bound_cap + 1), kInf);
    dp[0] = 0;
    greedy[0] = 0;

    int64_t extra_sum = 0;
    for (int64_t x = 1; x <= bound_cap; ++x) {
        for (int64_t c : sorted_coins) {
            if (c > x) break;
            dp[static_cast<size_t>(x)] = std::min(dp[static_cast<size_t>(x)], 1 + dp[static_cast<size_t>(x - c)]);
        }
        auto it = std::upper_bound(sorted_coins.begin(), sorted_coins.end(), x);
        --it;
        greedy[static_cast<size_t>(x)] = 1 + greedy[static_cast<size_t>(x - *it)];

        int64_t extra = greedy[static_cast<size_t>(x)] - dp[static_cast<size_t>(x)];
        if (extra > 0) {
            extra_sum += extra;
            stats.max_extra_coins = std::max(stats.max_extra_coins, extra);
            ++stats.failed_amounts_count;
        }
    }
    stats.checked_range = bound_cap;
    stats.average_extra_coins = static_cast<double>(extra_sum) / static_cast<double>(bound_cap);
    return stats;
}

CoinRepairResult repair_coin_system(const std::vector<int64_t>& denominations) {
    CoinRepairResult out;
    auto base = certify_coin_system({denominations});
    if (!base.valid) {
        out.valid = false;
        out.error_message = base.error_message;
        return out;
    }
    out.original_denominations = base.denominations;
    if (base.verdict == "CANONICAL") {
        out.already_canonical = true;
        out.repaired_denominations = base.denominations;
        out.status = "ALREADY_CANONICAL";
        return out;
    }

    if (base.denominations.size() >= 25U) { // coin_certifier::kMaxCoinSystemSize = 25
        out.status = "NO_SINGLE_REPAIR_IN_RANGE";
        return out;
    }

    std::unordered_set<int64_t> present(base.denominations.begin(), base.denominations.end());
    int64_t max_c = base.denominations.back();
    int64_t prev_c = base.denominations.size() >= 2 ? base.denominations[base.denominations.size() - 2] : 1;
    int64_t search_limit = std::min<int64_t>(prev_c + max_c, 250);

    for (int64_t cand = 2; cand <= search_limit; ++cand) {
        if (present.contains(cand)) continue;
        ++out.candidates_tested;
        std::vector<int64_t> trial = base.denominations;
        trial.push_back(cand);
        auto res = certify_coin_system({trial});
        if (res.valid && res.verdict == "CANONICAL") {
            out.added_denomination = cand;
            out.repaired_denominations = res.denominations;
            out.status = "REPAIRED";
            return out;
        }
    }

    out.status = "NO_SINGLE_REPAIR_IN_RANGE";
    return out;
}

nlohmann::json to_json_result(const CoinRepairResult& r) {
    return nlohmann::json{
        {"schema_version", "2.0"},
        {"command", "repair_coin"},
        {"status", r.status},
        {"original_denominations", r.original_denominations},
        {"already_canonical", r.already_canonical},
        {"added_denomination", r.added_denomination.has_value() ? nlohmann::json(*r.added_denomination) : nlohmann::json(nullptr)},
        {"repaired_denominations", r.repaired_denominations},
        {"candidates_tested", r.candidates_tested}
    };
}

AtmAuditResult audit_bounded_atm(const AtmAuditRequest& req) {
    AtmAuditResult res;
    if (req.denominations.empty() || req.denominations.size() > kMaxAtmDenoms) {
        res.valid = false;
        res.error_message = "denominations size must be in [1, 12]";
        return res;
    }
    if (req.denominations.size() != req.counts.size()) {
        res.valid = false;
        res.error_message = "denominations and counts must have identical lengths";
        return res;
    }
    if (req.min_amount <= 0 || req.max_amount < req.min_amount || req.max_amount > kMaxAtmAmount || req.step <= 0) {
        res.valid = false;
        res.error_message = "Invalid ATM amount range or step (max_amount <= 50000)";
        return res;
    }

    int64_t grid_count = ((req.max_amount - req.min_amount) / req.step) + 1;
    if (grid_count > kMaxAtmAuditPoints) {
        res.valid = false;
        res.error_message = "Amount audit range cannot exceed 250 points";
        return res;
    }

    // Sort pairs descending by denomination so UI/greedy order is consistent
    std::vector<std::pair<int64_t, int64_t>> pairs;
    std::unordered_set<int64_t> seen;
    for (size_t i = 0; i < req.denominations.size(); ++i) {
        int64_t d = req.denominations[i];
        int64_t c = req.counts[i];
        if (d <= 0 || d > kMaxAtmDenomVal || c < 0 || c > kMaxAtmCountPerCassette) {
            res.valid = false;
            res.error_message = "Denomination must be in [1, 50000] and count in [0, 200]";
            return res;
        }
        if (!seen.insert(d).second) {
            res.valid = false;
            res.error_message = "Duplicate ATM denomination: " + std::to_string(d);
            return res;
        }
        pairs.emplace_back(d, c);
    }
    std::sort(pairs.begin(), pairs.end(), [](const auto& a, const auto& b) {
        return a.first > b.first;
    });

    for (const auto& [d, c] : pairs) {
        res.denominations.push_back(d);
        res.counts.push_back(c);
    }
    res.min_amount = req.min_amount;
    res.max_amount = req.max_amount;
    res.step = req.step;
    res.seed = req.seed;
    res.mc_trials = std::clamp(req.mc_trials, 0, kMaxMcTrials);

    const int64_t kInf = std::numeric_limits<int64_t>::max() / 4;
    BoundedDpTable base_dp = solve_bounded_atm_dp_all(res.denominations, res.counts, req.max_amount);

    std::vector<int64_t> amounts;
    for (int64_t a = req.min_amount; a <= req.max_amount; a += req.step) {
        amounts.push_back(a);
        auto [g_ok, g_used] = dispense_greedy_bounded(res.denominations, res.counts, a);
        bool o_ok = base_dp.min_notes[static_cast<size_t>(a)] < kInf;

        AtmAmountOutcome row;
        row.amount = a;
        row.greedy_feasible = g_ok;
        row.optimal_feasible = o_ok;
        if (g_ok) {
            row.greedy_breakdown = g_used;
            row.greedy_notes = std::accumulate(g_used.begin(), g_used.end(), int64_t{0});
        } else {
            row.greedy_breakdown.assign(res.denominations.size(), 0);
        }
        if (o_ok) {
            row.optimal_notes = base_dp.min_notes[static_cast<size_t>(a)];
            row.optimal_breakdown = backtrack_dp_breakdown(base_dp, res.denominations.size(), a);
        } else {
            row.optimal_breakdown.assign(res.denominations.size(), 0);
        }

        if (!g_ok && o_ok) {
            row.outcome = "GREEDY_FAILS_OPTIMAL_EXISTS";
            ++res.greedy_fail_optimal_ok_count;
        } else if (g_ok && o_ok && row.greedy_notes > row.optimal_notes) {
            row.outcome = "EXTRA_NOTES";
            row.extra_notes = row.greedy_notes - row.optimal_notes;
            ++res.extra_note_count;
            res.total_extra_notes += row.extra_notes;
        } else if (!o_ok) {
            row.outcome = "BOTH_INFEASIBLE";
        } else {
            row.outcome = "OK";
        }
        res.outcomes.push_back(std::move(row));
    }

    // 4c: Seeded Monte Carlo depletion model
    if (res.mc_trials > 0 && !amounts.empty()) {
        std::mt19937_64 rng(req.seed);
        res.monte_carlo.resize(amounts.size());
        for (size_t i = 0; i < amounts.size(); ++i) {
            res.monte_carlo[i].amount = amounts[i];
        }

        for (int trial = 0; trial < res.mc_trials; ++trial) {
            std::vector<int64_t> stock = res.counts;
            // Perform 1..8 random customer withdrawals from the configured amount grid
            int depletes = 1 + static_cast<int>(rng() % 8);
            for (int w = 0; w < depletes; ++w) {
                int64_t withdraw_amt = amounts[rng() % amounts.size()];
                auto [ok, used] = dispense_greedy_bounded(res.denominations, stock, withdraw_amt);
                if (ok) {
                    for (size_t k = 0; k < stock.size(); ++k) stock[k] -= used[k];
                }
            }

            BoundedDpTable t_dp = solve_bounded_atm_dp_all(res.denominations, stock, req.max_amount);
            for (size_t i = 0; i < amounts.size(); ++i) {
                int64_t a = amounts[i];
                auto& pt = res.monte_carlo[i];
                ++pt.trials_run;
                bool o_ok = t_dp.min_notes[static_cast<size_t>(a)] < kInf;
                if (!o_ok) continue;
                ++pt.optimal_feasible_trials;

                auto [g_ok, g_used] = dispense_greedy_bounded(res.denominations, stock, a);
                int64_t o_cnt = t_dp.min_notes[static_cast<size_t>(a)];
                if (!g_ok) {
                    ++pt.greedy_failures;
                } else {
                    int64_t g_cnt = std::accumulate(g_used.begin(), g_used.end(), int64_t{0});
                    if (g_cnt > o_cnt) {
                        ++pt.greedy_failures;
                        pt.avg_extra_notes += static_cast<double>(g_cnt - o_cnt);
                    }
                }
            }
        }

        for (auto& pt : res.monte_carlo) {
            if (pt.optimal_feasible_trials > 0) {
                pt.greedy_failure_rate = static_cast<double>(pt.greedy_failures) / static_cast<double>(pt.optimal_feasible_trials);
                pt.avg_extra_notes /= static_cast<double>(pt.optimal_feasible_trials);
            }
        }
    }

    return res;
}

nlohmann::json to_json_result(const AtmAuditResult& r) {
    nlohmann::json out_arr = nlohmann::json::array();
    for (const auto& o : r.outcomes) {
        out_arr.push_back({
            {"amount", o.amount},
            {"greedy_feasible", o.greedy_feasible},
            {"optimal_feasible", o.optimal_feasible},
            {"greedy_notes", o.greedy_notes},
            {"optimal_notes", o.optimal_notes},
            {"extra_notes", o.extra_notes},
            {"greedy_breakdown", o.greedy_breakdown},
            {"optimal_breakdown", o.optimal_breakdown},
            {"outcome", o.outcome}
        });
    }

    nlohmann::json mc_arr = nlohmann::json::array();
    for (const auto& m : r.monte_carlo) {
        mc_arr.push_back({
            {"amount", m.amount},
            {"trials_run", m.trials_run},
            {"optimal_feasible_trials", m.optimal_feasible_trials},
            {"greedy_failures", m.greedy_failures},
            {"greedy_failure_rate", m.greedy_failure_rate},
            {"avg_extra_notes", m.avg_extra_notes}
        });
    }

    return nlohmann::json{
        {"schema_version", "2.0"},
        {"command", "atm_audit"},
        {"denominations", r.denominations},
        {"counts", r.counts},
        {"min_amount", r.min_amount},
        {"max_amount", r.max_amount},
        {"step", r.step},
        {"seed", r.seed},
        {"mc_trials", r.mc_trials},
        {"greedy_fail_optimal_ok_count", r.greedy_fail_optimal_ok_count},
        {"extra_note_count", r.extra_note_count},
        {"total_extra_notes", r.total_extra_notes},
        {"outcomes", out_arr},
        {"monte_carlo", mc_arr}
    };
}

} // namespace greedybreaker::certifiers
