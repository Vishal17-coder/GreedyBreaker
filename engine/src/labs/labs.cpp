#include "greedybreaker/labs/labs.hpp"

#include "greedybreaker/core/sha256.hpp"
#include "greedybreaker/problems/activity_selection.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/fractional_knapsack.hpp"
#include "greedybreaker/problems/huffman_coding.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <random>
#include <set>
#include <sstream>
#include <thread>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/utsname.h>
#endif

namespace greedybreaker::labs {

namespace {

uint64_t splitmix64_mix(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

uint64_t derive_point_seed(uint64_t base_seed, int n) {
    return splitmix64_mix(base_seed ^ (static_cast<uint64_t>(n) * 0x9e3779b97f4a7c15ULL));
}

double percentile_r7(const std::vector<double>& sorted, double p) {
    if (sorted.empty()) return 0.0;
    if (sorted.size() == 1) return sorted.front();
    double h = p * static_cast<double>(sorted.size() - 1);
    size_t lo = static_cast<size_t>(std::floor(h));
    size_t hi = static_cast<size_t>(std::ceil(h));
    double frac = h - static_cast<double>(lo);
    return sorted[lo] + frac * (sorted[hi] - sorted[lo]);
}

struct TimingSummary {
    double min_ns{0.0};
    double q1_ns{0.0};
    double median_ns{0.0};
    double q3_ns{0.0};
    double max_ns{0.0};
    double iqr_ns{0.0};
    bool timed_out{false};
};

nlohmann::json detect_engine_environment() {
    nlohmann::json env;
#if defined(__linux__)
    env["os"] = "Linux";
#elif defined(_WIN32)
    env["os"] = "Windows";
#elif defined(__APPLE__)
    env["os"] = "macOS";
#else
    env["os"] = "Unknown";
#endif

#if defined(__unix__) || defined(__APPLE__)
    struct utsname uts {};
    if (uname(&uts) == 0) {
        env["kernel_release"] = std::string(uts.release);
        env["architecture"] = std::string(uts.machine);
    } else {
        env["architecture"] = "unknown";
    }
#elif defined(_M_X64) || defined(__x86_64__)
    env["architecture"] = "x86_64";
#elif defined(_M_ARM64) || defined(__aarch64__)
    env["architecture"] = "arm64";
#else
    env["architecture"] = "unknown";
#endif

    std::string cpu_model = "Unavailable";
#if defined(__linux__)
    {
        std::ifstream cpuinfo("/proc/cpuinfo");
        std::string line;
        while (std::getline(cpuinfo, line)) {
            if (line.rfind("model name", 0) == 0) {
                auto pos = line.find(':');
                if (pos != std::string::npos) {
                    cpu_model = line.substr(pos + 1);
                    auto first = cpu_model.find_first_not_of(" \t");
                    cpu_model = (first == std::string::npos) ? "Unavailable" : cpu_model.substr(first);
                    break;
                }
            }
        }
    }
    std::error_code fs_ec;
    env["containerized"] = std::filesystem::exists("/.dockerenv", fs_ec);
#else
    env["containerized"] = false;
#endif
    env["cpu_model"] = cpu_model;
    unsigned int hw_threads = std::thread::hardware_concurrency();
    env["logical_cpus"] = hw_threads > 0 ? static_cast<int>(hw_threads) : 1;

#if defined(__clang__)
    env["compiler"] = std::string("Clang ") + __clang_version__;
#elif defined(__GNUC__)
    env["compiler"] = std::string("GNU g++ ") + __VERSION__;
#elif defined(_MSC_VER)
    env["compiler"] = "MSVC " + std::to_string(_MSC_VER);
#else
    env["compiler"] = "Unknown C++ compiler";
#endif
    env["cpp_standard"] = "C++20";
#if defined(NDEBUG)
    env["build_configuration"] = "Release (-O3 -DNDEBUG)";
#else
    env["build_configuration"] = "Debug / Unoptimized";
#endif
    env["timer_clock"] = "std::chrono::steady_clock";
    env["anti_optimization_barrier"] = "volatile double accumulator sink across batch iterations";
    return env;
}

std::pair<double, double> compute_loglog_ols(
    const std::vector<double>& xs,
    const std::vector<double>& ys)
{
    if (xs.size() < 2 || xs.size() != ys.size()) {
        return {0.0, 0.0};
    }
    const double m = static_cast<double>(xs.size());
    double sum_x = 0.0;
    double sum_y = 0.0;
    for (size_t i = 0; i < xs.size(); ++i) {
        sum_x += xs[i];
        sum_y += ys[i];
    }
    double mean_x = sum_x / m;
    double mean_y = sum_y / m;

    double sxx = 0.0;
    double sxy = 0.0;
    double syy = 0.0;
    for (size_t i = 0; i < xs.size(); ++i) {
        double dx = xs[i] - mean_x;
        double dy = ys[i] - mean_y;
        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }
    if (sxx <= 1e-12) {
        return {0.0, 0.0};
    }
    double slope = sxy / sxx;
    double r2 = (syy > 1e-12) ? ((sxy * sxy) / (sxx * syy)) : 1.0;
    r2 = std::clamp(r2, 0.0, 1.0);
    return {slope, r2};
}

template <typename Fn>
TimingSummary measure_timing_samples_ns(
    int warmup_iters,
    int repeats,
    int batch_iters,
    std::chrono::steady_clock::time_point deadline,
    Fn&& fn)
{
    TimingSummary summary;
    volatile double anti_opt_sink = 0.0;

    for (int w = 0; w < warmup_iters; ++w) {
        if (std::chrono::steady_clock::now() >= deadline) {
            summary.timed_out = true;
            return summary;
        }
        anti_opt_sink += fn();
    }

    std::vector<double> samples;
    samples.reserve(static_cast<size_t>(repeats));
    for (int r = 0; r < repeats; ++r) {
        if (std::chrono::steady_clock::now() >= deadline) {
            summary.timed_out = true;
            return summary;
        }
        auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < batch_iters; ++b) {
            anti_opt_sink += fn();
        }
        auto t1 = std::chrono::steady_clock::now();
        if (t1 >= deadline) {
            summary.timed_out = true;
            return summary;
        }
        double elapsed_ns = static_cast<double>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()
        );
        double per_call = std::max(1.0, elapsed_ns / static_cast<double>(batch_iters));
        samples.push_back(per_call);
    }
    (void)anti_opt_sink;

    std::sort(samples.begin(), samples.end());
    summary.min_ns = samples.front();
    summary.q1_ns = percentile_r7(samples, 0.25);
    summary.median_ns = percentile_r7(samples, 0.50);
    summary.q3_ns = percentile_r7(samples, 0.75);
    summary.max_ns = samples.back();
    summary.iqr_ns = std::max(0.0, summary.q3_ns - summary.q1_ns);
    return summary;
}

struct EvaluatedCandidate {
    double ratio{1.0};
    double gap{0.0};
    double greedy_val{0.0};
    double optimal_val{0.0};
    bool unbounded{false};
    nlohmann::json instance_json;
    std::vector<int64_t> greedy_selection;
    std::vector<int64_t> optimal_selection;
};

EvaluatedCandidate evaluate_knapsack_ratio(
    const problems::Knapsack01Instance& inst,
    const std::string& strategy_id)
{
    auto g = problems::Knapsack01Problem::solve_greedy(inst, strategy_id);
    auto o = problems::Knapsack01Problem::solve_exact_dp(inst);
    EvaluatedCandidate ev;
    ev.greedy_val = g.objective_value;
    ev.optimal_val = o.optimal_value;
    ev.gap = std::max(0.0, o.optimal_value - g.objective_value);
    if (g.objective_value <= 1e-12 && o.optimal_value > 1e-12) {
        ev.ratio = 1e6;
        ev.unbounded = true;
    } else if (o.optimal_value > 1e-12) {
        ev.ratio = std::max(1.0, o.optimal_value / g.objective_value);
    }
    ev.greedy_selection = g.items_selected;
    ev.optimal_selection = o.items_selected;
    ev.instance_json = inst;
    return ev;
}

EvaluatedCandidate evaluate_coin_ratio(
    const problems::CoinChangeInstance& inst,
    const std::string& strategy_id)
{
    auto g = problems::CoinChangeProblem::solve_greedy(inst, strategy_id);
    auto o = problems::CoinChangeProblem::solve_exact_dp(inst);
    EvaluatedCandidate ev;
    ev.greedy_val = g.objective_value;
    ev.optimal_val = o.optimal_value;
    if (std::isfinite(o.optimal_value) && o.optimal_value > 1e-12 && !g.feasible) {
        ev.ratio = 1e6;
        ev.unbounded = true;
    } else if (std::isfinite(o.optimal_value) && o.optimal_value > 1e-12) {
        ev.ratio = std::max(1.0, g.objective_value / o.optimal_value);
        ev.gap = std::max(0.0, g.objective_value - o.optimal_value);
    }
    ev.greedy_selection = g.items_selected;
    ev.optimal_selection = o.items_selected;
    ev.instance_json = inst;
    return ev;
}

EvaluatedCandidate evaluate_activity_ratio(
    const problems::ActivitySelectionInstance& inst,
    const std::string& strategy_id)
{
    auto g = problems::ActivitySelectionProblem::solve_greedy(inst, strategy_id);
    auto o = problems::ActivitySelectionProblem::solve_exact_dp(inst);
    EvaluatedCandidate ev;
    ev.greedy_val = g.objective_value;
    ev.optimal_val = o.optimal_value;
    ev.gap = std::max(0.0, o.optimal_value - g.objective_value);
    if (g.objective_value <= 1e-12 && o.optimal_value > 1e-12) {
        ev.ratio = 1e6;
        ev.unbounded = true;
    } else if (o.optimal_value > 1e-12) {
        ev.ratio = std::max(1.0, o.optimal_value / g.objective_value);
    }
    ev.greedy_selection = g.items_selected;
    ev.optimal_selection = o.items_selected;
    ev.instance_json = inst;
    return ev;
}

EvaluatedCandidate evaluate_huffman_ratio(
    const problems::HuffmanCodingInstance& inst,
    const std::string& strategy_id)
{
    auto g = problems::HuffmanCodingProblem::solve_greedy(inst, strategy_id);
    auto o = problems::HuffmanCodingProblem::solve_exact_subset_dp(inst);
    EvaluatedCandidate ev;
    ev.greedy_val = g.objective_value;
    ev.optimal_val = o.optimal_value;
    if (o.optimal_value > 1e-12) {
        ev.ratio = std::max(1.0, g.objective_value / o.optimal_value);
        ev.gap = std::max(0.0, g.objective_value - o.optimal_value);
    }
    ev.greedy_selection = g.items_selected;
    ev.optimal_selection = o.items_selected;
    ev.instance_json = inst;
    return ev;
}

} // namespace

RatioHuntResult run_ratio_hunt(const RatioHuntRequest& req) {
    RatioHuntResult res;
    res.problem_type = req.problem_type;
    res.restarts = std::clamp(req.restarts, 1, 16);
    res.steps_per_restart = std::clamp(req.steps_per_restart, 5, 200);
    res.seed = req.seed;

    if (req.scale_bound < 10 || req.scale_bound > 500) {
        res.valid = false;
        res.error_message = "scale_bound must be in [10, 500]";
        return res;
    }
    res.scale_bound = req.scale_bound;

    std::mt19937_64 rng(req.seed);

    if (req.problem_type == "knapsack_01") {
        std::string strat = (req.strategy_id.empty() || req.strategy_id == "default")
            ? "value_density_descending"
            : req.strategy_id;
        if (strat != "value_density_descending" && strat != "density_or_best_item" &&
            strat != "max_value_first" && strat != "min_weight_first") {
            res.valid = false;
            res.error_message = "Unsupported knapsack_01 strategy_id: " + strat;
            return res;
        }
        if (req.n < 2 || req.n > 14) {
            res.valid = false;
            res.error_message = "For knapsack_01 ratio_hunt, n must be in [2, 14]";
            return res;
        }
        res.n = req.n;
        res.strategy_id = strat;
        res.oracle_id = "dp_exact";
        res.objective_direction = "MAXIMIZE";
        if (strat == "density_or_best_item") {
            res.known_theoretical_bound = "Theoretical guarantee OPT/Greedy <= 2.0 (1/2-approximation; empirical search is not a proof)";
            res.theoretical_bound_numeric = 2.0;
        } else {
            res.known_theoretical_bound = "Unbounded OPT/Greedy in worst case as item ratios diverge";
        }

        auto make_random_inst = [&]() {
            problems::Knapsack01Instance inst;
            inst.capacity = static_cast<double>(10 + (rng() % static_cast<uint64_t>(req.scale_bound - 9)));
            int64_t cap = static_cast<int64_t>(inst.capacity);
            for (int i = 0; i < req.n; ++i) {
                int64_t w = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(cap));
                int64_t v = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound * 2));
                inst.items.push_back({i + 1, static_cast<double>(v), static_cast<double>(w)});
            }
            return inst;
        };

        auto mutate_inst = [&](problems::Knapsack01Instance cand) {
            int64_t cap = static_cast<int64_t>(cand.capacity);
            uint64_t mode = rng() % 5;
            size_t idx = static_cast<size_t>(rng() % cand.items.size());
            if (mode == 0) {
                // Randomize item weight within capacity (occasional tiny weight 1..3 or heavy near-cap)
                if (rng() % 3 == 0) {
                    cand.items[idx].weight = static_cast<double>(1 + (rng() % std::min<int64_t>(3, cap)));
                } else {
                    cand.items[idx].weight = static_cast<double>(1 + (rng() % static_cast<uint64_t>(cap)));
                }
            } else if (mode == 1) {
                cand.items[idx].value = static_cast<double>(1 + (rng() % static_cast<uint64_t>(req.scale_bound * 2)));
            } else if (mode == 2) {
                // Local +/- delta perturbation
                int64_t w = static_cast<int64_t>(cand.items[idx].weight);
                int64_t delta = static_cast<int64_t>(rng() % 11) - 5;
                cand.items[idx].weight = static_cast<double>(std::clamp<int64_t>(w + delta, 1, cap));
                int64_t v = static_cast<int64_t>(cand.items[idx].value);
                int64_t vdelta = static_cast<int64_t>(rng() % 21) - 10;
                cand.items[idx].value = static_cast<double>(std::clamp<int64_t>(v + vdelta, 1, req.scale_bound * 2));
            } else if (mode == 3) {
                // Rescale weight/value on another item relative to current density
                cand.items[idx].weight = static_cast<double>(std::max<int64_t>(1, cap - static_cast<int64_t>(rng() % 3)));
                cand.items[idx].value = static_cast<double>(1 + (rng() % static_cast<uint64_t>(cap)));
            } else {
                int64_t new_cap = 10 + static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound - 9));
                cand.capacity = static_cast<double>(new_cap);
                for (auto& it : cand.items) {
                    if (it.weight > cand.capacity) {
                        it.weight = cand.capacity;
                    }
                }
            }
            return cand;
        };

        EvaluatedCandidate global_best;
        for (int r = 0; r < res.restarts; ++r) {
            auto cur_inst = make_random_inst();
            auto cur_ev = evaluate_knapsack_ratio(cur_inst, strat);
            ++res.total_evaluations;
            if (cur_ev.ratio > global_best.ratio + 1e-12 || global_best.instance_json.is_null()) {
                global_best = cur_ev;
                res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
            }
            for (int s = 0; s < res.steps_per_restart; ++s) {
                auto next_inst = mutate_inst(cur_inst);
                auto next_ev = evaluate_knapsack_ratio(next_inst, strat);
                ++res.total_evaluations;
                if (next_ev.ratio >= cur_ev.ratio - 1e-12) {
                    cur_inst = std::move(next_inst);
                    cur_ev = next_ev;
                    if (cur_ev.ratio > global_best.ratio + 1e-12) {
                        global_best = cur_ev;
                        res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
                    }
                }
            }
            res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
        }

        res.worst_ratio = global_best.ratio;
        res.worst_gap = global_best.gap;
        res.greedy_value = global_best.greedy_val;
        res.optimal_value = global_best.optimal_val;
        res.unbounded_ratio_seen = global_best.unbounded;
        res.best_instance = global_best.instance_json;
        res.greedy_selection = global_best.greedy_selection;
        res.optimal_selection = global_best.optimal_selection;
        return res;
    }

    if (req.problem_type == "coin_change") {
        std::string strat = (req.strategy_id.empty() || req.strategy_id == "default")
            ? "largest_denomination_first"
            : req.strategy_id;
        if (strat != "largest_denomination_first") {
            res.valid = false;
            res.error_message = "Unsupported coin_change strategy_id: " + strat;
            return res;
        }
        if (req.n < 3 || req.n > 8) {
            res.valid = false;
            res.error_message = "For coin_change ratio_hunt, n (coin count) must be in [3, 8]";
            return res;
        }
        int64_t max_coin = std::min<int64_t>(req.scale_bound, 250);
        res.n = req.n;
        res.strategy_id = strat;
        res.oracle_id = "dp_exact";
        res.objective_direction = "MINIMIZE";
        res.known_theoretical_bound = "Arbitrarily large Greedy/OPT gap on tailored non-canonical coin systems";

        auto make_random_coin = [&]() {
            std::set<int64_t> s{1};
            while (static_cast<int>(s.size()) < req.n) {
                s.insert(2 + static_cast<int64_t>(rng() % static_cast<uint64_t>(max_coin - 1)));
            }
            problems::CoinChangeInstance inst;
            inst.denominations.assign(s.begin(), s.end());
            inst.target = 2 + static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound - 1));
            return inst;
        };

        auto mutate_coin = [&](problems::CoinChangeInstance cand) {
            if (rng() % 3 == 0) {
                cand.target = 2 + static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound - 1));
            } else {
                std::set<int64_t> s(cand.denominations.begin(), cand.denominations.end());
                size_t rm_idx = 1 + (rng() % (cand.denominations.size() - 1));
                s.erase(cand.denominations[rm_idx]);
                while (static_cast<int>(s.size()) < req.n) {
                    s.insert(2 + static_cast<int64_t>(rng() % static_cast<uint64_t>(max_coin - 1)));
                }
                cand.denominations.assign(s.begin(), s.end());
            }
            return cand;
        };

        EvaluatedCandidate global_best;
        for (int r = 0; r < res.restarts; ++r) {
            auto cur_inst = make_random_coin();
            auto cur_ev = evaluate_coin_ratio(cur_inst, strat);
            ++res.total_evaluations;
            if (cur_ev.ratio > global_best.ratio + 1e-12 || global_best.instance_json.is_null()) {
                global_best = cur_ev;
                res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
            }
            for (int s = 0; s < res.steps_per_restart; ++s) {
                auto next_inst = mutate_coin(cur_inst);
                auto next_ev = evaluate_coin_ratio(next_inst, strat);
                ++res.total_evaluations;
                if (next_ev.ratio >= cur_ev.ratio - 1e-12) {
                    cur_inst = std::move(next_inst);
                    cur_ev = next_ev;
                    if (cur_ev.ratio > global_best.ratio + 1e-12) {
                        global_best = cur_ev;
                        res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
                    }
                }
            }
            res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
        }

        res.worst_ratio = global_best.ratio;
        res.worst_gap = global_best.gap;
        res.greedy_value = global_best.greedy_val;
        res.optimal_value = global_best.optimal_val;
        res.unbounded_ratio_seen = global_best.unbounded;
        res.best_instance = global_best.instance_json;
        res.greedy_selection = global_best.greedy_selection;
        res.optimal_selection = global_best.optimal_selection;
        return res;
    }

    if (req.problem_type == "activity_selection") {
        std::string strat = (req.strategy_id.empty() || req.strategy_id == "default")
            ? "shortest_interval"
            : req.strategy_id;
        if (strat != "shortest_interval" && strat != "earliest_start_time" && strat != "earliest_finish_time") {
            res.valid = false;
            res.error_message = "Unsupported activity_selection strategy_id: " + strat;
            return res;
        }
        if (req.n < 3 || req.n > 14) {
            res.valid = false;
            res.error_message = "For activity_selection ratio_hunt, n must be in [3, 14]";
            return res;
        }
        res.n = req.n;
        res.strategy_id = strat;
        res.oracle_id = "dp_exact";
        res.objective_direction = "MAXIMIZE";
        res.known_theoretical_bound = (strat == "earliest_finish_time")
            ? "Optimal matroidal schedule: ratio = 1.0 always"
            : "Unbounded OPT/Greedy gap for " + strat;

        auto make_random_acts = [&]() {
            problems::ActivitySelectionInstance inst;
            for (int i = 0; i < req.n; ++i) {
                int64_t s = static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound));
                int64_t d = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(std::max<int64_t>(4, req.scale_bound / 2)));
                inst.activities.push_back({i + 1, s, s + d});
            }
            return inst;
        };

        auto mutate_acts = [&](problems::ActivitySelectionInstance cand) {
            size_t idx = static_cast<size_t>(rng() % cand.activities.size());
            int64_t s = static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound));
            int64_t d = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(std::max<int64_t>(4, req.scale_bound / 2)));
            cand.activities[idx].start_time = s;
            cand.activities[idx].finish_time = s + d;
            return cand;
        };

        EvaluatedCandidate global_best;
        for (int r = 0; r < res.restarts; ++r) {
            auto cur_inst = make_random_acts();
            auto cur_ev = evaluate_activity_ratio(cur_inst, strat);
            ++res.total_evaluations;
            if (cur_ev.ratio > global_best.ratio + 1e-12 || global_best.instance_json.is_null()) {
                global_best = cur_ev;
                res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
            }
            for (int s = 0; s < res.steps_per_restart; ++s) {
                auto next_inst = mutate_acts(cur_inst);
                auto next_ev = evaluate_activity_ratio(next_inst, strat);
                ++res.total_evaluations;
                if (next_ev.ratio >= cur_ev.ratio - 1e-12) {
                    cur_inst = std::move(next_inst);
                    cur_ev = next_ev;
                    if (cur_ev.ratio > global_best.ratio + 1e-12) {
                        global_best = cur_ev;
                        res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
                    }
                }
            }
            res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
        }

        res.worst_ratio = global_best.ratio;
        res.worst_gap = global_best.gap;
        res.greedy_value = global_best.greedy_val;
        res.optimal_value = global_best.optimal_val;
        res.unbounded_ratio_seen = global_best.unbounded;
        res.best_instance = global_best.instance_json;
        res.greedy_selection = global_best.greedy_selection;
        res.optimal_selection = global_best.optimal_selection;
        return res;
    }

    if (req.problem_type == "huffman_coding") {
        std::string strat = (req.strategy_id.empty() || req.strategy_id == "default")
            ? "shannon_fano"
            : req.strategy_id;
        if (strat != "shannon_fano" && strat != "standard_huffman") {
            res.valid = false;
            res.error_message = "Unsupported huffman_coding strategy_id: " + strat;
            return res;
        }
        if (req.n < 3 || req.n > 10) {
            res.valid = false;
            res.error_message = "For huffman_coding ratio_hunt, n must be in [3, 10] (subset DP O(3^N))";
            return res;
        }
        res.n = req.n;
        res.strategy_id = strat;
        res.oracle_id = "subset_dp_exact";
        res.objective_direction = "MINIMIZE";
        res.known_theoretical_bound = (strat == "standard_huffman")
            ? "Huffman coding is optimal prefix-free code: ratio = 1.0"
            : "Shannon-Fano can strictly exceed Huffman cost (avg length within H + 2 vs H + 1 bits)";

        auto make_random_huff = [&]() {
            problems::HuffmanCodingInstance inst;
            for (int i = 0; i < req.n; ++i) {
                int64_t freq = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound));
                inst.symbols.push_back({i + 1, std::string(1, static_cast<char>('A' + i)), freq});
            }
            return inst;
        };

        auto mutate_huff = [&](problems::HuffmanCodingInstance cand) {
            size_t idx = static_cast<size_t>(rng() % cand.symbols.size());
            cand.symbols[idx].frequency = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(req.scale_bound));
            return cand;
        };

        EvaluatedCandidate global_best;
        for (int r = 0; r < res.restarts; ++r) {
            auto cur_inst = make_random_huff();
            auto cur_ev = evaluate_huffman_ratio(cur_inst, strat);
            ++res.total_evaluations;
            if (cur_ev.ratio > global_best.ratio + 1e-12 || global_best.instance_json.is_null()) {
                global_best = cur_ev;
                res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
            }
            for (int s = 0; s < std::min(res.steps_per_restart, 40); ++s) {
                auto next_inst = mutate_huff(cur_inst);
                auto next_ev = evaluate_huffman_ratio(next_inst, strat);
                ++res.total_evaluations;
                if (next_ev.ratio >= cur_ev.ratio - 1e-12) {
                    cur_inst = std::move(next_inst);
                    cur_ev = next_ev;
                    if (cur_ev.ratio > global_best.ratio + 1e-12) {
                        global_best = cur_ev;
                        res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
                    }
                }
            }
            res.trajectory.push_back({res.total_evaluations, cur_ev.ratio, global_best.ratio});
        }

        res.worst_ratio = global_best.ratio;
        res.worst_gap = global_best.gap;
        res.greedy_value = global_best.greedy_val;
        res.optimal_value = global_best.optimal_val;
        res.unbounded_ratio_seen = global_best.unbounded;
        res.best_instance = global_best.instance_json;
        res.greedy_selection = global_best.greedy_selection;
        res.optimal_selection = global_best.optimal_selection;
        return res;
    }

    res.valid = false;
    res.error_message = "Unsupported problem_type for ratio_hunt: " + req.problem_type;
    return res;
}

nlohmann::json to_json_result(const RatioHuntResult& r) {
    nlohmann::json traj = nlohmann::json::array();
    for (const auto& pt : r.trajectory) {
        traj.push_back({
            {"eval_index", pt.eval_index},
            {"current_ratio", pt.current_ratio},
            {"best_ratio", pt.best_ratio}
        });
    }
    return nlohmann::json{
        {"schema_version", "2.0"},
        {"command", "ratio_hunt"},
        {"problem_type", r.problem_type},
        {"strategy_id", r.strategy_id},
        {"oracle_id", r.oracle_id},
        {"objective_direction", r.objective_direction},
        {"n", r.n},
        {"scale_bound", r.scale_bound},
        {"restarts", r.restarts},
        {"steps_per_restart", r.steps_per_restart},
        {"seed", r.seed},
        {"total_evaluations", r.total_evaluations},
        {"worst_ratio", r.worst_ratio},
        {"worst_gap", r.worst_gap},
        {"greedy_value", r.greedy_value},
        {"optimal_value", r.optimal_value},
        {"unbounded_ratio_seen", r.unbounded_ratio_seen},
        {"best_instance", r.best_instance},
        {"greedy_selection", r.greedy_selection},
        {"optimal_selection", r.optimal_selection},
        {"known_theoretical_bound", r.known_theoretical_bound},
        {"theoretical_bound_numeric", r.theoretical_bound_numeric.has_value()
            ? nlohmann::json(*r.theoretical_bound_numeric)
            : nlohmann::json(nullptr)},
        {"disclaimer", r.disclaimer},
        {"trajectory", traj}
    };
}

ComplexityLabResult run_complexity_lab(const ComplexityLabRequest& req) {
    ComplexityLabResult res;
    res.problem_type = req.problem_type;
    res.seed = req.seed;

    if (req.warmup_iterations < 0 || req.warmup_iterations > 20) {
        res.valid = false;
        res.error_message = "warmup_iterations must be in [0, 20] (got " + std::to_string(req.warmup_iterations) + ")";
        return res;
    }
    if (req.repeats < 3 || req.repeats > 30) {
        res.valid = false;
        res.error_message = "Insufficient or excessive sample repetitions: repeats must be in [3, 30] (got " +
            std::to_string(req.repeats) + "; at least 3 timed repeats are required for median/IQR)";
        return res;
    }
    if (req.timeout_ms < 1 || req.timeout_ms > 25000) {
        res.valid = false;
        res.error_message = "timeout_ms must be in [1, 25000] ms (got " + std::to_string(req.timeout_ms) + ")";
        return res;
    }
    res.warmup_iterations = req.warmup_iterations;
    res.repeats = req.repeats;
    res.timeout_ms = req.timeout_ms;

    std::vector<int> sizes = req.sizes;
    int min_n = 4;
    int max_n = 256;
    std::string sid = req.strategy_id;
    auto is_one_of = [](const std::string& val, std::initializer_list<const char*> opts) {
        for (const char* o : opts) {
            if (val == o) return true;
        }
        return false;
    };

    if (req.problem_type == "coin_change") {
        min_n = 2;
        max_n = 20;
        if (sizes.empty()) sizes = {4, 6, 8, 12, 16, 20};
        res.strategy_id = (sid.empty() || sid == "default") ? "largest_denomination_first" : sid;
        if (!is_one_of(res.strategy_id, {"largest_denomination_first"})) {
            res.valid = false;
            res.error_message = "Unsupported coin_change strategy_id for complexity_lab: " + res.strategy_id;
            return res;
        }
        res.oracle_id = "dp_exact";
        res.theoretical_greedy = "O(N) / O(K) per coin pick (up to T steps)";
        res.theoretical_oracle = "O(K * T) dynamic programming";
        res.auxiliary_scaling_rule = "T = max(60, 25 * N), making O(K * T) scale ~ O(N^2) in finite-N runs";
    } else if (req.problem_type == "knapsack_01") {
        min_n = 4;
        max_n = 256;
        if (sizes.empty()) sizes = {8, 16, 32, 64, 128, 256};
        res.strategy_id = (sid.empty() || sid == "default") ? "value_density_descending" : sid;
        if (!is_one_of(res.strategy_id, {"value_density_descending", "density_or_best_item", "max_value_first", "min_weight_first"})) {
            res.valid = false;
            res.error_message = "Unsupported knapsack_01 strategy_id for complexity_lab: " + res.strategy_id;
            return res;
        }
        res.oracle_id = "dp_exact";
        res.theoretical_greedy = "O(N log N) sorting + O(N) scan";
        res.theoretical_oracle = "O(N * W) 2D dynamic programming";
        res.auxiliary_scaling_rule = "W = 12 * N, making O(N * W) scale ~ O(N^2) in finite-N runs";
    } else if (req.problem_type == "activity_selection") {
        min_n = 8;
        max_n = 1024;
        if (sizes.empty()) sizes = {16, 32, 64, 128, 256, 512};
        res.strategy_id = (sid.empty() || sid == "default") ? "earliest_finish_time" : sid;
        if (!is_one_of(res.strategy_id, {"earliest_finish_time", "shortest_interval", "earliest_start_time"})) {
            res.valid = false;
            res.error_message = "Unsupported activity_selection strategy_id for complexity_lab: " + res.strategy_id;
            return res;
        }
        res.oracle_id = "dp_exact";
        res.theoretical_greedy = "O(N log N)";
        res.theoretical_oracle = "O(N log N) weighted-predecessor interval DP";
        res.auxiliary_scaling_rule = "No auxiliary capacity scaling (schedule window constant [0, 1200])";
    } else if (req.problem_type == "fractional_knapsack") {
        min_n = 8;
        max_n = 1024;
        if (sizes.empty()) sizes = {16, 32, 64, 128, 256, 512};
        res.strategy_id = (sid.empty() || sid == "default") ? "value_density_descending" : sid;
        if (!is_one_of(res.strategy_id, {"value_density_descending", "max_value_first", "min_weight_first"})) {
            res.valid = false;
            res.error_message = "Unsupported fractional_knapsack strategy_id for complexity_lab: " + res.strategy_id;
            return res;
        }
        res.oracle_id = "continuous_lp_exact";
        res.theoretical_greedy = "O(N log N)";
        res.theoretical_oracle = "O(N) weighted-median threshold selection";
        res.auxiliary_scaling_rule = "Capacity W = 10 * N (linear in N)";
    } else if (req.problem_type == "huffman_coding") {
        min_n = 3;
        max_n = 12;
        if (sizes.empty()) sizes = {4, 6, 8, 10, 12};
        res.strategy_id = (sid.empty() || sid == "default") ? "shannon_fano" : sid;
        if (!is_one_of(res.strategy_id, {"shannon_fano", "standard_huffman"})) {
            res.valid = false;
            res.error_message = "Unsupported huffman_coding strategy_id for complexity_lab: " + res.strategy_id;
            return res;
        }
        res.oracle_id = "subset_dp_exact";
        res.theoretical_greedy = "O(N log N)";
        res.theoretical_oracle = "O(3^N) bitmask subset DP (N <= 12 benchmark cap)";
        res.auxiliary_scaling_rule = "Exponential subset DP over 2^N states";
    } else {
        res.valid = false;
        res.error_message = "Unsupported problem_type for complexity_lab: " + req.problem_type;
        return res;
    }

    if (sizes.size() < 2 || sizes.size() > 10) {
        res.valid = false;
        res.error_message = "sizes ladder must contain between 2 and 10 integers";
        return res;
    }

    for (size_t i = 0; i < sizes.size(); ++i) {
        int sz = sizes[i];
        if (sz < min_n || sz > max_n) {
            res.valid = false;
            res.error_message = "For " + req.problem_type + ", each N must be in [" +
                std::to_string(min_n) + ", " + std::to_string(max_n) + "]";
            return res;
        }
        if (i > 0 && sz <= sizes[i - 1]) {
            res.valid = false;
            res.error_message = "sizes ladder must be strictly ascending without duplicates (failed at index " +
                std::to_string(i) + ": " + std::to_string(sizes[i - 1]) + " -> " + std::to_string(sz) + ")";
            return res;
        }
    }
    res.sizes = sizes;
    res.environment = detect_engine_environment();
    res.benchmark_config = nlohmann::json{
        {"problem_type", res.problem_type},
        {"strategy_id", res.strategy_id},
        {"oracle_id", res.oracle_id},
        {"sizes", res.sizes},
        {"warmup_iterations", res.warmup_iterations},
        {"repeats", res.repeats},
        {"seed", res.seed},
        {"timeout_ms", res.timeout_ms}
    };
    res.config_digest = core::sha256_hex(core::canonical_json(res.benchmark_config));
    res.methodology_warnings = {
        "CPU Scheduling & Frequency Scaling: OS context switches, turbo boost, and background processes affect finite-N timing variance.",
        "Cache Hierarchy & Memory Layout: Working-set transitions across L1/L2/L3 caches create non-smooth local doubling exponents.",
        "Container / Virtualization Overhead: Docker cgroup CPU quotas and VM scheduling add timer jitter independent of asymptotic order.",
        "JVM Warm-Up & IPC Scope: Spring Boot / JVM warm-up and stdin/stdout JSON IPC overhead sit outside the AOT C++ timed kernel.",
        "Asymptotic Scope: Finite-N log2-log2 OLS slopes measure observed scaling under the active auxiliary rule and are NOT a formal Big-O proof."
    };

    const auto start_tp = std::chrono::steady_clock::now();
    const auto deadline = start_tp + std::chrono::milliseconds(res.timeout_ms);

    std::vector<double> log_n;
    std::vector<double> log_g;
    std::vector<double> log_o;

    auto make_timeout_result = [&](int n_current) {
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_tp).count();
        res.valid = false;
        res.timed_out = true;
        res.error_message = "Complexity benchmark timed out after " + std::to_string(elapsed_ms) +
            " ms (limit timeout_ms=" + std::to_string(res.timeout_ms) + ") at N=" +
            std::to_string(n_current) + " after completing " + std::to_string(res.points.size()) +
            "/" + std::to_string(sizes.size()) + " ladder points.";
        return res;
    };

    for (size_t idx = 0; idx < sizes.size(); ++idx) {
        int n = sizes[idx];
        if (std::chrono::steady_clock::now() >= deadline) {
            return make_timeout_result(n);
        }

        ComplexityPoint pt;
        pt.n = n;
        pt.point_seed = derive_point_seed(req.seed, n);
        pt.warmup_iterations = res.warmup_iterations;
        pt.repeats = res.repeats;
        std::mt19937_64 point_rng(pt.point_seed);

        TimingSummary g_stats;
        TimingSummary o_stats;

        if (req.problem_type == "coin_change") {
            std::set<int64_t> dset{1};
            int64_t cap = std::max<int64_t>(30, 5 * n);
            while (static_cast<int>(dset.size()) < n) {
                dset.insert(2 + static_cast<int64_t>(point_rng() % static_cast<uint64_t>(cap)));
            }
            problems::CoinChangeInstance inst;
            inst.denominations.assign(dset.begin(), dset.end());
            inst.target = std::max<int64_t>(60, 25 * n);
            pt.auxiliary_param = inst.target;
            pt.batch_iterations = 24;
            pt.oracle_batch_iterations = 8;

            auto check_g = problems::CoinChangeProblem::solve_greedy(inst, res.strategy_id);
            auto check_o = problems::CoinChangeProblem::solve_exact_dp(inst);
            if (!check_g.feasible || check_o.confidence != core::OracleConfidence::EXACT) {
                res.valid = false;
                res.error_message = "Measurement integrity check failed for coin_change at N=" + std::to_string(n);
                return res;
            }

            g_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.batch_iterations, deadline, [&]() {
                return problems::CoinChangeProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            if (g_stats.timed_out) return make_timeout_result(n);
            o_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.oracle_batch_iterations, deadline, [&]() {
                return problems::CoinChangeProblem::solve_exact_dp(inst).optimal_value;
            });
            if (o_stats.timed_out) return make_timeout_result(n);
        } else if (req.problem_type == "knapsack_01") {
            problems::Knapsack01Instance inst;
            int64_t W = 12 * n;
            inst.capacity = static_cast<double>(W);
            pt.auxiliary_param = W;
            for (int i = 0; i < n; ++i) {
                int64_t w = 1 + static_cast<int64_t>(point_rng() % static_cast<uint64_t>(std::max<int64_t>(5, W / 3)));
                int64_t v = 1 + static_cast<int64_t>(point_rng() % 200ULL);
                inst.items.push_back({i + 1, static_cast<double>(v), static_cast<double>(w)});
            }
            pt.batch_iterations = n <= 64 ? 16 : 4;
            pt.oracle_batch_iterations = n <= 64 ? 4 : 1;

            auto check_g = problems::Knapsack01Problem::solve_greedy(inst, res.strategy_id);
            auto check_o = problems::Knapsack01Problem::solve_exact_dp(inst);
            if (!check_g.feasible || check_o.confidence != core::OracleConfidence::EXACT) {
                res.valid = false;
                res.error_message = "Oracle could not maintain EXACT confidence for knapsack_01 at N=" + std::to_string(n);
                return res;
            }

            g_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.batch_iterations, deadline, [&]() {
                return problems::Knapsack01Problem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            if (g_stats.timed_out) return make_timeout_result(n);
            o_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.oracle_batch_iterations, deadline, [&]() {
                return problems::Knapsack01Problem::solve_exact_dp(inst).optimal_value;
            });
            if (o_stats.timed_out) return make_timeout_result(n);
        } else if (req.problem_type == "activity_selection") {
            problems::ActivitySelectionInstance inst;
            for (int i = 0; i < n; ++i) {
                int64_t s = static_cast<int64_t>(point_rng() % 1000ULL);
                int64_t d = 1 + static_cast<int64_t>(point_rng() % 200ULL);
                inst.activities.push_back({i + 1, s, s + d});
            }
            pt.batch_iterations = n <= 128 ? 16 : 4;
            pt.oracle_batch_iterations = pt.batch_iterations;

            auto check_g = problems::ActivitySelectionProblem::solve_greedy(inst, res.strategy_id);
            auto check_o = problems::ActivitySelectionProblem::solve_exact_dp(inst);
            if (!check_g.feasible || check_o.confidence != core::OracleConfidence::EXACT) {
                res.valid = false;
                res.error_message = "Measurement integrity check failed for activity_selection at N=" + std::to_string(n);
                return res;
            }

            g_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.batch_iterations, deadline, [&]() {
                return problems::ActivitySelectionProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            if (g_stats.timed_out) return make_timeout_result(n);
            o_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.oracle_batch_iterations, deadline, [&]() {
                return problems::ActivitySelectionProblem::solve_exact_dp(inst).optimal_value;
            });
            if (o_stats.timed_out) return make_timeout_result(n);
        } else if (req.problem_type == "fractional_knapsack") {
            problems::FractionalKnapsackInstance inst;
            inst.capacity = static_cast<double>(10 * n);
            pt.auxiliary_param = 10 * n;
            for (int i = 0; i < n; ++i) {
                int64_t w = 1 + static_cast<int64_t>(point_rng() % 50ULL);
                int64_t v = 1 + static_cast<int64_t>(point_rng() % 200ULL);
                inst.items.push_back({i + 1, static_cast<double>(v), static_cast<double>(w)});
            }
            pt.batch_iterations = n <= 128 ? 16 : 4;
            pt.oracle_batch_iterations = pt.batch_iterations;

            auto check_g = problems::FractionalKnapsackProblem::solve_greedy(inst, res.strategy_id);
            auto check_o = problems::FractionalKnapsackProblem::solve_exact_lp(inst);
            if (!check_g.feasible || check_o.confidence != core::OracleConfidence::EXACT) {
                res.valid = false;
                res.error_message = "Measurement integrity check failed for fractional_knapsack at N=" + std::to_string(n);
                return res;
            }

            g_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.batch_iterations, deadline, [&]() {
                return problems::FractionalKnapsackProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            if (g_stats.timed_out) return make_timeout_result(n);
            o_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.oracle_batch_iterations, deadline, [&]() {
                return problems::FractionalKnapsackProblem::solve_exact_lp(inst).optimal_value;
            });
            if (o_stats.timed_out) return make_timeout_result(n);
        } else if (req.problem_type == "huffman_coding") {
            problems::HuffmanCodingInstance inst;
            for (int i = 0; i < n; ++i) {
                int64_t f = 1 + static_cast<int64_t>(point_rng() % 200ULL);
                inst.symbols.push_back({i + 1, "S" + std::to_string(i), f});
            }
            pt.batch_iterations = 24;
            pt.oracle_batch_iterations = n <= 8 ? 8 : 1;

            auto check_g = problems::HuffmanCodingProblem::solve_greedy(inst, res.strategy_id);
            auto check_o = problems::HuffmanCodingProblem::solve_exact_subset_dp(inst);
            if (!check_g.feasible || check_o.confidence != core::OracleConfidence::EXACT) {
                res.valid = false;
                res.error_message = "Measurement integrity check failed for huffman_coding at N=" + std::to_string(n);
                return res;
            }

            g_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.batch_iterations, deadline, [&]() {
                return problems::HuffmanCodingProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            if (g_stats.timed_out) return make_timeout_result(n);
            o_stats = measure_timing_samples_ns(res.warmup_iterations, res.repeats, pt.oracle_batch_iterations, deadline, [&]() {
                return problems::HuffmanCodingProblem::solve_exact_subset_dp(inst).optimal_value;
            });
            if (o_stats.timed_out) return make_timeout_result(n);
        }

        pt.greedy_median_ns = g_stats.median_ns;
        pt.greedy_iqr_ns = g_stats.iqr_ns;
        pt.greedy_q1_ns = g_stats.q1_ns;
        pt.greedy_q3_ns = g_stats.q3_ns;
        pt.greedy_min_ns = g_stats.min_ns;
        pt.greedy_max_ns = g_stats.max_ns;

        pt.oracle_median_ns = o_stats.median_ns;
        pt.oracle_iqr_ns = o_stats.iqr_ns;
        pt.oracle_q1_ns = o_stats.q1_ns;
        pt.oracle_q3_ns = o_stats.q3_ns;
        pt.oracle_min_ns = o_stats.min_ns;
        pt.oracle_max_ns = o_stats.max_ns;

        if (idx > 0) {
            const auto& prev = res.points.back();
            double ln_ratio = std::log2(static_cast<double>(pt.n) / static_cast<double>(prev.n));
            if (ln_ratio > 1e-9 && prev.greedy_median_ns > 0.0 && pt.greedy_median_ns > 0.0) {
                pt.greedy_doubling_exponent = std::log2(pt.greedy_median_ns / prev.greedy_median_ns) / ln_ratio;
            }
            if (ln_ratio > 1e-9 && prev.oracle_median_ns > 0.0 && pt.oracle_median_ns > 0.0) {
                pt.oracle_doubling_exponent = std::log2(pt.oracle_median_ns / prev.oracle_median_ns) / ln_ratio;
            }
        }

        log_n.push_back(std::log2(static_cast<double>(n)));
        log_g.push_back(std::log2(std::max(1.0, pt.greedy_median_ns)));
        log_o.push_back(std::log2(std::max(1.0, pt.oracle_median_ns)));
        res.points.push_back(pt);
    }

    auto [g_slope, g_r2] = compute_loglog_ols(log_n, log_g);
    auto [o_slope, o_r2] = compute_loglog_ols(log_n, log_o);
    res.empirical_greedy_slope = g_slope;
    res.greedy_r2 = g_r2;
    res.empirical_oracle_slope = o_slope;
    res.oracle_r2 = o_r2;

    if (res.points.size() < 4) {
        res.regression_reliable = false;
        res.regression_warning = (res.points.size() == 2)
            ? "Underconstrained regression: only 2 ladder points were provided, so R^2 = 1.000 is mathematically trivial. Supply >= 4 sizes for reliable slope fitting."
            : "Small ladder sample (" + std::to_string(res.points.size()) + " points < 4 recommended): OLS slope variance is elevated.";
    } else if (res.greedy_r2 < 0.80 || res.oracle_r2 < 0.80) {
        res.regression_reliable = false;
        res.regression_warning = "Low log-log OLS linearity (R^2 < 0.80) detected; finite-N cache/constant-factor regimes or small-T clamping likely dominate over asymptotic slope.";
    } else {
        res.regression_reliable = true;
        res.regression_warning = "";
    }
    return res;
}

nlohmann::json to_json_result(const ComplexityLabResult& r) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& pt : r.points) {
        arr.push_back({
            {"n", pt.n},
            {"auxiliary_param", pt.auxiliary_param},
            {"point_seed", pt.point_seed},
            {"warmup_iterations", pt.warmup_iterations},
            {"repeats", pt.repeats},
            {"batch_iterations", pt.batch_iterations},
            {"oracle_batch_iterations", pt.oracle_batch_iterations},
            {"greedy_median_ns", pt.greedy_median_ns},
            {"greedy_iqr_ns", pt.greedy_iqr_ns},
            {"greedy_q1_ns", pt.greedy_q1_ns},
            {"greedy_q3_ns", pt.greedy_q3_ns},
            {"greedy_min_ns", pt.greedy_min_ns},
            {"greedy_max_ns", pt.greedy_max_ns},
            {"oracle_median_ns", pt.oracle_median_ns},
            {"oracle_iqr_ns", pt.oracle_iqr_ns},
            {"oracle_q1_ns", pt.oracle_q1_ns},
            {"oracle_q3_ns", pt.oracle_q3_ns},
            {"oracle_min_ns", pt.oracle_min_ns},
            {"oracle_max_ns", pt.oracle_max_ns},
            {"greedy_doubling_exponent", pt.greedy_doubling_exponent.has_value()
                ? nlohmann::json(*pt.greedy_doubling_exponent)
                : nlohmann::json(nullptr)},
            {"oracle_doubling_exponent", pt.oracle_doubling_exponent.has_value()
                ? nlohmann::json(*pt.oracle_doubling_exponent)
                : nlohmann::json(nullptr)}
        });
    }
    return nlohmann::json{
        {"schema_version", "2.0"},
        {"command", "complexity_lab"},
        {"problem_type", r.problem_type},
        {"strategy_id", r.strategy_id},
        {"oracle_id", r.oracle_id},
        {"sizes", r.sizes},
        {"warmup_iterations", r.warmup_iterations},
        {"repeats", r.repeats},
        {"seed", r.seed},
        {"timeout_ms", r.timeout_ms},
        {"empirical_greedy_slope", r.empirical_greedy_slope},
        {"greedy_r2", r.greedy_r2},
        {"empirical_oracle_slope", r.empirical_oracle_slope},
        {"oracle_r2", r.oracle_r2},
        {"regression_reliable", r.regression_reliable},
        {"regression_warning", r.regression_warning},
        {"theoretical_greedy", r.theoretical_greedy},
        {"theoretical_oracle", r.theoretical_oracle},
        {"auxiliary_scaling_rule", r.auxiliary_scaling_rule},
        {"theoretical_model", {
            {"greedy_big_o", r.theoretical_greedy},
            {"oracle_big_o", r.theoretical_oracle},
            {"auxiliary_scaling_rule", r.auxiliary_scaling_rule},
            {"is_asymptotic_proof", false}
        }},
        {"empirical_model", {
            {"fit_method", "Ordinary least squares on (log2 N, log2 median_ns)"},
            {"greedy_exponent", r.empirical_greedy_slope},
            {"greedy_r2", r.greedy_r2},
            {"oracle_exponent", r.empirical_oracle_slope},
            {"oracle_r2", r.oracle_r2},
            {"points_count", r.points.size()},
            {"underconstrained", r.points.size() < 4},
            {"regression_reliable", r.regression_reliable},
            {"regression_warning", r.regression_warning}
        }},
        {"caveat", r.caveat},
        {"methodology_warnings", r.methodology_warnings},
        {"environment", r.environment},
        {"benchmark_config", r.benchmark_config},
        {"config_digest", r.config_digest},
        {"points", arr}
    };
}

} // namespace greedybreaker::labs
