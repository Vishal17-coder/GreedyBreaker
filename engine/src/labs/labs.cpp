#include "greedybreaker/labs/labs.hpp"

#include "greedybreaker/problems/activity_selection.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/fractional_knapsack.hpp"
#include "greedybreaker/problems/huffman_coding.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>
#include <random>
#include <set>
#include <sstream>

namespace greedybreaker::labs {

namespace {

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
std::pair<double, double> measure_median_and_iqr_ns(int repeats, int batch_iters, Fn&& fn) {
    // Warmup executions (not measured)
    for (int w = 0; w < 2; ++w) {
        fn();
    }

    std::vector<double> samples;
    samples.reserve(static_cast<size_t>(repeats));
    volatile double anti_opt_sink = 0.0;
    for (int r = 0; r < repeats; ++r) {
        auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < batch_iters; ++b) {
            anti_opt_sink += fn();
        }
        auto t1 = std::chrono::steady_clock::now();
        double elapsed_ns = static_cast<double>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()
        );
        double per_call = std::max(1.0, elapsed_ns / static_cast<double>(batch_iters));
        samples.push_back(per_call);
    }
    (void)anti_opt_sink;

    std::sort(samples.begin(), samples.end());
    size_t mid = samples.size() / 2;
    double median = (samples.size() % 2 == 1)
        ? samples[mid]
        : 0.5 * (samples[mid - 1] + samples[mid]);
    double q25 = samples[samples.size() / 4];
    double q75 = samples[(3 * samples.size()) / 4];
    return {median, std::max(0.0, q75 - q25)};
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
    if (o.optimal_value > 1e-12 && !g.feasible) {
        ev.ratio = 1e6;
        ev.unbounded = true;
    } else if (o.optimal_value > 1e-12) {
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
    res.repeats = std::clamp(req.repeats, 3, 15);
    res.seed = req.seed;

    std::vector<int> sizes = req.sizes;
    int min_n = 4;
    int max_n = 256;
    std::string sid = req.strategy_id;

    if (req.problem_type == "coin_change") {
        min_n = 2;
        max_n = 20;
        if (sizes.empty()) sizes = {4, 6, 8, 12, 16, 20};
        res.strategy_id = (sid.empty() || sid == "default") ? "largest_denomination_first" : sid;
        res.oracle_id = "dp_exact";
        res.theoretical_greedy = "O(N) / O(K) per step, worst-case T iterations";
        res.theoretical_oracle = "O(K * T) dynamic programming (here T scales linearly with K -> ~O(N^2))";
    } else if (req.problem_type == "knapsack_01") {
        min_n = 4;
        max_n = 256;
        if (sizes.empty()) sizes = {8, 16, 32, 64, 128, 256};
        res.strategy_id = (sid.empty() || sid == "default") ? "value_density_descending" : sid;
        res.oracle_id = "dp_exact";
        res.theoretical_greedy = "O(N log N) sorting + O(N) pass";
        res.theoretical_oracle = "O(N * W) 2D DP (with W = 12*N here -> ~O(N^2))";
    } else if (req.problem_type == "activity_selection") {
        min_n = 8;
        max_n = 1024;
        if (sizes.empty()) sizes = {16, 32, 64, 128, 256, 512};
        res.strategy_id = (sid.empty() || sid == "default") ? "earliest_finish_time" : sid;
        res.oracle_id = "dp_exact";
        res.theoretical_greedy = "O(N log N)";
        res.theoretical_oracle = "O(N log N) weighted-precedessor interval DP";
    } else if (req.problem_type == "fractional_knapsack") {
        min_n = 8;
        max_n = 1024;
        if (sizes.empty()) sizes = {16, 32, 64, 128, 256, 512};
        res.strategy_id = (sid.empty() || sid == "default") ? "value_density_descending" : sid;
        res.oracle_id = "continuous_lp_exact";
        res.theoretical_greedy = "O(N log N)";
        res.theoretical_oracle = "O(N) weighted-median threshold selection";
    } else if (req.problem_type == "huffman_coding") {
        min_n = 3;
        max_n = 12;
        if (sizes.empty()) sizes = {4, 6, 8, 10, 12};
        res.strategy_id = (sid.empty() || sid == "default") ? "shannon_fano" : sid;
        res.oracle_id = "subset_dp_exact";
        res.theoretical_greedy = "O(N log N)";
        res.theoretical_oracle = "O(3^N) bitmask subset DP (N <= 12 benchmark cap)";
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

    std::sort(sizes.begin(), sizes.end());
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    for (int sz : sizes) {
        if (sz < min_n || sz > max_n) {
            res.valid = false;
            res.error_message = "For " + req.problem_type + ", each N must be in [" +
                std::to_string(min_n) + ", " + std::to_string(max_n) + "]";
            return res;
        }
    }

    std::mt19937_64 rng(req.seed);
    std::vector<double> log_n;
    std::vector<double> log_g;
    std::vector<double> log_o;

    for (size_t idx = 0; idx < sizes.size(); ++idx) {
        int n = sizes[idx];
        ComplexityPoint pt;
        pt.n = n;

        if (req.problem_type == "coin_change") {
            std::set<int64_t> dset{1};
            int64_t cap = std::max<int64_t>(30, 5 * n);
            while (static_cast<int>(dset.size()) < n) {
                dset.insert(2 + static_cast<int64_t>(rng() % static_cast<uint64_t>(cap)));
            }
            problems::CoinChangeInstance inst;
            inst.denominations.assign(dset.begin(), dset.end());
            inst.target = std::max<int64_t>(60, 25 * n);
            pt.auxiliary_param = inst.target;
            pt.batch_iterations = 24;

            auto [g_med, g_iqr] = measure_median_and_iqr_ns(res.repeats, pt.batch_iterations, [&]() {
                return problems::CoinChangeProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            auto [o_med, o_iqr] = measure_median_and_iqr_ns(res.repeats, 8, [&]() {
                return problems::CoinChangeProblem::solve_exact_dp(inst).optimal_value;
            });
            pt.greedy_median_ns = g_med;
            pt.greedy_iqr_ns = g_iqr;
            pt.oracle_median_ns = o_med;
            pt.oracle_iqr_ns = o_iqr;
        } else if (req.problem_type == "knapsack_01") {
            problems::Knapsack01Instance inst;
            int64_t W = 12 * n;
            inst.capacity = static_cast<double>(W);
            pt.auxiliary_param = W;
            for (int i = 0; i < n; ++i) {
                int64_t w = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(std::max<int64_t>(5, W / 3)));
                int64_t v = 1 + static_cast<int64_t>(rng() % 200ULL);
                inst.items.push_back({i + 1, static_cast<double>(v), static_cast<double>(w)});
            }
            pt.batch_iterations = n <= 64 ? 16 : 4;
            int o_batch = n <= 64 ? 4 : 1;

            auto [g_med, g_iqr] = measure_median_and_iqr_ns(res.repeats, pt.batch_iterations, [&]() {
                return problems::Knapsack01Problem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            auto [o_med, o_iqr] = measure_median_and_iqr_ns(res.repeats, o_batch, [&]() {
                return problems::Knapsack01Problem::solve_exact_dp(inst).optimal_value;
            });
            pt.greedy_median_ns = g_med;
            pt.greedy_iqr_ns = g_iqr;
            pt.oracle_median_ns = o_med;
            pt.oracle_iqr_ns = o_iqr;
        } else if (req.problem_type == "activity_selection") {
            problems::ActivitySelectionInstance inst;
            for (int i = 0; i < n; ++i) {
                int64_t s = static_cast<int64_t>(rng() % 1000ULL);
                int64_t d = 1 + static_cast<int64_t>(rng() % 200ULL);
                inst.activities.push_back({i + 1, s, s + d});
            }
            pt.batch_iterations = n <= 128 ? 16 : 4;
            auto [g_med, g_iqr] = measure_median_and_iqr_ns(res.repeats, pt.batch_iterations, [&]() {
                return problems::ActivitySelectionProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            auto [o_med, o_iqr] = measure_median_and_iqr_ns(res.repeats, pt.batch_iterations, [&]() {
                return problems::ActivitySelectionProblem::solve_exact_dp(inst).optimal_value;
            });
            pt.greedy_median_ns = g_med;
            pt.greedy_iqr_ns = g_iqr;
            pt.oracle_median_ns = o_med;
            pt.oracle_iqr_ns = o_iqr;
        } else if (req.problem_type == "fractional_knapsack") {
            problems::FractionalKnapsackInstance inst;
            inst.capacity = static_cast<double>(10 * n);
            pt.auxiliary_param = 10 * n;
            for (int i = 0; i < n; ++i) {
                int64_t w = 1 + static_cast<int64_t>(rng() % 50ULL);
                int64_t v = 1 + static_cast<int64_t>(rng() % 200ULL);
                inst.items.push_back({i + 1, static_cast<double>(v), static_cast<double>(w)});
            }
            pt.batch_iterations = n <= 128 ? 16 : 4;
            auto [g_med, g_iqr] = measure_median_and_iqr_ns(res.repeats, pt.batch_iterations, [&]() {
                return problems::FractionalKnapsackProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            auto [o_med, o_iqr] = measure_median_and_iqr_ns(res.repeats, pt.batch_iterations, [&]() {
                return problems::FractionalKnapsackProblem::solve_exact_lp(inst).optimal_value;
            });
            pt.greedy_median_ns = g_med;
            pt.greedy_iqr_ns = g_iqr;
            pt.oracle_median_ns = o_med;
            pt.oracle_iqr_ns = o_iqr;
        } else if (req.problem_type == "huffman_coding") {
            problems::HuffmanCodingInstance inst;
            for (int i = 0; i < n; ++i) {
                int64_t f = 1 + static_cast<int64_t>(rng() % 200ULL);
                inst.symbols.push_back({i + 1, "S" + std::to_string(i), f});
            }
            pt.batch_iterations = 24;
            int o_batch = n <= 8 ? 8 : 1;
            auto [g_med, g_iqr] = measure_median_and_iqr_ns(res.repeats, pt.batch_iterations, [&]() {
                return problems::HuffmanCodingProblem::solve_greedy(inst, res.strategy_id).objective_value;
            });
            auto [o_med, o_iqr] = measure_median_and_iqr_ns(res.repeats, o_batch, [&]() {
                return problems::HuffmanCodingProblem::solve_exact_subset_dp(inst).optimal_value;
            });
            pt.greedy_median_ns = g_med;
            pt.greedy_iqr_ns = g_iqr;
            pt.oracle_median_ns = o_med;
            pt.oracle_iqr_ns = o_iqr;
        }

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
    return res;
}

nlohmann::json to_json_result(const ComplexityLabResult& r) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& pt : r.points) {
        arr.push_back({
            {"n", pt.n},
            {"auxiliary_param", pt.auxiliary_param},
            {"batch_iterations", pt.batch_iterations},
            {"greedy_median_ns", pt.greedy_median_ns},
            {"greedy_iqr_ns", pt.greedy_iqr_ns},
            {"oracle_median_ns", pt.oracle_median_ns},
            {"oracle_iqr_ns", pt.oracle_iqr_ns},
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
        {"repeats", r.repeats},
        {"seed", r.seed},
        {"empirical_greedy_slope", r.empirical_greedy_slope},
        {"greedy_r2", r.greedy_r2},
        {"empirical_oracle_slope", r.empirical_oracle_slope},
        {"oracle_r2", r.oracle_r2},
        {"theoretical_greedy", r.theoretical_greedy},
        {"theoretical_oracle", r.theoretical_oracle},
        {"caveat", r.caveat},
        {"points", arr}
    };
}

} // namespace greedybreaker::labs
