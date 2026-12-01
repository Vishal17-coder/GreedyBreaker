#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace greedybreaker::certifiers {

struct CoinCertifyRequest {
    std::vector<int64_t> denominations;
};

struct CoinCertifyResult {
    bool valid{true};
    std::string error_message;
    std::vector<int64_t> denominations;
    std::string verdict; // "CANONICAL" | "NON_CANONICAL"
    int64_t kozen_zaks_bound{0};   // exclusive bound c_{n-1} + c_n (or 2 for {1})
    int64_t max_amount_checked{0}; // inclusive bound c_{n-1} + c_n - 1 (or 1 for {1})
    int64_t amounts_checked{0};
    std::string complexity;
    std::string theorem;
    std::optional<int64_t> smallest_counterexample;
    std::vector<int64_t> greedy_coins;
    std::vector<int64_t> optimal_coins;
    int64_t greedy_count{0};
    int64_t optimal_count{0};
    int64_t gap{0};
};

struct MatroidCertifyRequest {
    std::string preset; // optional: "uniform", "partition", "graphic_k4", "path3_matchings"
    int ground_set_size{0};
    std::vector<std::vector<int>> independent_sets;
    std::vector<std::string> labels;
    uint64_t seed{42};
    int weight_trials{25};
};

struct MatroidTrialSummary {
    int trial_index{0};
    std::vector<int64_t> weights;
    std::vector<int> greedy_set;
    std::vector<int> optimal_set;
    int64_t greedy_value{0};
    int64_t optimal_value{0};
    bool matched{true};
};

struct MatroidCertifyResult {
    bool valid{true};
    std::string error_message;
    std::string preset;
    int ground_set_size{0};
    std::vector<std::string> labels;
    int independent_set_count{0};
    bool axiom_non_empty{false};
    bool axiom_hereditary{false};
    bool axiom_exchange{false};
    std::string verdict; // "MATROID" | "NOT_MATROID"
    std::string axiom_violated; // "NONE", "NON_EMPTY", "HEREDITARY", "EXCHANGE"
    std::vector<int> witness_a;
    std::vector<int> witness_b;
    std::vector<int64_t> witness_weights;
    std::vector<int> witness_greedy_set;
    std::vector<int> witness_optimal_set;
    int64_t witness_greedy_value{0};
    int64_t witness_optimal_value{0};
    std::vector<MatroidTrialSummary> random_weight_trials;
    bool all_trials_matched{false};
    std::string theorem{"Edmonds-Rado Theorem: greedy maximization is optimal for all weightings iff (E, I) is a matroid."};
};

[[nodiscard]] CoinCertifyResult certify_coin_system(const CoinCertifyRequest& req);
[[nodiscard]] nlohmann::json to_json_result(const CoinCertifyResult& r);

// --- Tier 4: Coin Repair, Currency Statistics & Bounded ATM Simulator ---

struct CoinAuditStats {
    double average_extra_coins{0.0};
    int64_t max_extra_coins{0};
    int64_t failed_amounts_count{0};
    int64_t checked_range{0};
};

struct CoinRepairResult {
    bool valid{true};
    std::string error_message;
    std::vector<int64_t> original_denominations;
    bool already_canonical{false};
    std::optional<int64_t> added_denomination;
    std::vector<int64_t> repaired_denominations;
    int64_t candidates_tested{0};
    std::string status; // "ALREADY_CANONICAL", "REPAIRED", "NO_SINGLE_REPAIR_IN_RANGE"
};

struct AtmAuditRequest {
    std::vector<int64_t> denominations;
    std::vector<int64_t> counts;
    int64_t min_amount{100};
    int64_t max_amount{1500};
    int64_t step{100};
    uint64_t seed{42};
    int mc_trials{50};
};

struct AtmAmountOutcome {
    int64_t amount{0};
    bool greedy_feasible{false};
    bool optimal_feasible{false};
    int64_t greedy_notes{0};
    int64_t optimal_notes{0};
    int64_t extra_notes{0};
    std::vector<int64_t> greedy_breakdown;
    std::vector<int64_t> optimal_breakdown;
    std::string outcome; // "OK", "GREEDY_FAILS_OPTIMAL_EXISTS", "EXTRA_NOTES", "BOTH_INFEASIBLE"
};

struct AtmMonteCarloPoint {
    int64_t amount{0};
    int trials_run{0};
    int optimal_feasible_trials{0};
    int greedy_failures{0};
    double greedy_failure_rate{0.0};
    double avg_extra_notes{0.0};
};

struct AtmAuditResult {
    bool valid{true};
    std::string error_message;
    std::vector<int64_t> denominations;
    std::vector<int64_t> counts;
    int64_t min_amount{0};
    int64_t max_amount{0};
    int64_t step{100};
    uint64_t seed{42};
    int mc_trials{0};
    int64_t greedy_fail_optimal_ok_count{0};
    int64_t extra_note_count{0};
    int64_t total_extra_notes{0};
    std::vector<AtmAmountOutcome> outcomes;
    std::vector<AtmMonteCarloPoint> monte_carlo;
};

[[nodiscard]] CoinAuditStats measure_coin_extra_cost(const std::vector<int64_t>& sorted_coins, int64_t max_n);
[[nodiscard]] CoinRepairResult repair_coin_system(const std::vector<int64_t>& denominations);
[[nodiscard]] nlohmann::json to_json_result(const CoinRepairResult& r);

[[nodiscard]] AtmAuditResult audit_bounded_atm(const AtmAuditRequest& req);
[[nodiscard]] nlohmann::json to_json_result(const AtmAuditResult& r);

[[nodiscard]] MatroidCertifyResult certify_matroid_system(const MatroidCertifyRequest& req);
[[nodiscard]] nlohmann::json to_json_result(const MatroidCertifyResult& r);

} // namespace greedybreaker::certifiers
