#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace greedybreaker::labs {

struct RatioHuntRequest {
    std::string problem_type{"knapsack_01"};
    std::string strategy_id{"value_density_descending"};
    int n{5};
    int64_t scale_bound{100};
    int restarts{8};
    int steps_per_restart{80};
    uint64_t seed{42};
};

struct RatioTrajectoryPoint {
    int eval_index{0};
    double current_ratio{1.0};
    double best_ratio{1.0};
};

struct RatioHuntResult {
    bool valid{true};
    std::string error_message;
    std::string problem_type;
    std::string strategy_id;
    std::string oracle_id;
    std::string objective_direction; // "MAXIMIZE" or "MINIMIZE"
    int n{0};
    int64_t scale_bound{0};
    int restarts{0};
    int steps_per_restart{0};
    uint64_t seed{0};
    int total_evaluations{0};
    double worst_ratio{1.0};
    double worst_gap{0.0};
    double greedy_value{0.0};
    double optimal_value{0.0};
    bool unbounded_ratio_seen{false};
    nlohmann::json best_instance;
    std::vector<int64_t> greedy_selection;
    std::vector<int64_t> optimal_selection;
    std::string known_theoretical_bound;
    std::optional<double> theoretical_bound_numeric;
    std::string disclaimer{"Empirical seeded hill-climbing lower bound on worst-case ratio; NOT a formal mathematical proof."};
    std::vector<RatioTrajectoryPoint> trajectory;
};

struct ComplexityLabRequest {
    std::string problem_type{"knapsack_01"};
    std::string strategy_id{"default"};
    std::vector<int> sizes;
    int warmup_iterations{3};
    int repeats{7};
    uint64_t seed{42};
    int64_t timeout_ms{15000};
};

struct ComplexityPoint {
    int n{0};
    int64_t auxiliary_param{0};
    uint64_t point_seed{0};
    int warmup_iterations{3};
    int repeats{7};
    int batch_iterations{1};
    int oracle_batch_iterations{1};
    double greedy_median_ns{0.0};
    double greedy_iqr_ns{0.0};
    double greedy_q1_ns{0.0};
    double greedy_q3_ns{0.0};
    double greedy_min_ns{0.0};
    double greedy_max_ns{0.0};
    double oracle_median_ns{0.0};
    double oracle_iqr_ns{0.0};
    double oracle_q1_ns{0.0};
    double oracle_q3_ns{0.0};
    double oracle_min_ns{0.0};
    double oracle_max_ns{0.0};
    std::optional<double> greedy_doubling_exponent;
    std::optional<double> oracle_doubling_exponent;
};

struct ComplexityLabResult {
    bool valid{true};
    bool timed_out{false};
    std::string error_message;
    std::string problem_type;
    std::string strategy_id;
    std::string oracle_id;
    std::vector<int> sizes;
    int warmup_iterations{3};
    int repeats{7};
    uint64_t seed{42};
    int64_t timeout_ms{15000};
    double empirical_greedy_slope{0.0};
    double greedy_r2{0.0};
    double empirical_oracle_slope{0.0};
    double oracle_r2{0.0};
    bool regression_reliable{false};
    std::string regression_warning;
    std::string theoretical_greedy;
    std::string theoretical_oracle;
    std::string auxiliary_scaling_rule;
    std::string caveat{
        "Empirical log-log OLS slopes reflect container CPU scheduling, caches, constant factors, and secondary inputs "
        "(e.g. capacity W or target T); they illustrate scaling empirically and are NOT a formal asymptotic proof."
    };
    std::vector<std::string> methodology_warnings;
    nlohmann::json environment;
    nlohmann::json benchmark_config;
    std::string config_digest;
    std::vector<ComplexityPoint> points;
};

[[nodiscard]] RatioHuntResult run_ratio_hunt(const RatioHuntRequest& req);
[[nodiscard]] nlohmann::json to_json_result(const RatioHuntResult& r);

[[nodiscard]] ComplexityLabResult run_complexity_lab(const ComplexityLabRequest& req);
[[nodiscard]] nlohmann::json to_json_result(const ComplexityLabResult& r);

} // namespace greedybreaker::labs
