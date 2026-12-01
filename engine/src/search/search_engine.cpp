#include "greedybreaker/search/search_engine.hpp"
#include "greedybreaker/problems/activity_selection.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/fractional_knapsack.hpp"
#include "greedybreaker/problems/huffman_coding.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"
#include "greedybreaker/problems/set_cover.hpp"
#include "greedybreaker/problems/bin_packing.hpp"
#include "greedybreaker/search/search_space.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace greedybreaker::search {

namespace {

bool is_valid_strategy_id(const std::string& problem_type, const std::string& sid) {
    if (sid == "default") return true;
    if (problem_type == "coin_change") {
        return sid == "largest_denomination_first";
    }
    if (problem_type == "knapsack_01") {
        return sid == "value_density_descending" || sid == "density_or_best_item" ||
               sid == "max_value_first" || sid == "min_weight_first";
    }
    if (problem_type == "fractional_knapsack") {
        return sid == "value_density_descending" || sid == "max_value_first" || sid == "min_weight_first";
    }
    if (problem_type == "activity_selection") {
        return sid == "earliest_finish_time" || sid == "shortest_interval" || sid == "earliest_start_time";
    }
    if (problem_type == "huffman_coding") {
        return sid == "standard_huffman" || sid == "shannon_fano";
    }
    if (problem_type == "set_cover") {
        return sid == "max_newly_covered";
    }
    if (problem_type == "bin_packing") {
        return sid == "next_fit" || sid == "first_fit" ||
               sid == "first_fit_decreasing" || sid == "best_fit_decreasing";
    }
    return false;
}

bool is_valid_oracle_id(const std::string& problem_type, const std::string& oid) {
    if (oid == "default") return true;
    if (problem_type == "coin_change") {
        return oid == "dp_exact" || oid == "bfs_exact";
    }
    if (problem_type == "knapsack_01") {
        return oid == "dp_exact" || oid == "exhaustive_exact";
    }
    if (problem_type == "fractional_knapsack") {
        return oid == "continuous_lp_exact";
    }
    if (problem_type == "activity_selection") {
        return oid == "dp_exact" || oid == "exhaustive_exact";
    }
    if (problem_type == "huffman_coding") {
        return oid == "subset_dp_exact" || oid == "priority_queue_exact";
    }
    if (problem_type == "set_cover") {
        return oid == "subset_dp_exact" || oid == "exhaustive_exact";
    }
    if (problem_type == "bin_packing") {
        return oid == "held_karp_exact" || oid == "exhaustive_exact";
    }
    return false;
}

std::string resolve_strategy_id(const std::string& problem_type, const std::string& sid) {
    if (sid != "default" && !sid.empty()) return sid;
    if (problem_type == "coin_change") return "largest_denomination_first";
    if (problem_type == "knapsack_01" || problem_type == "fractional_knapsack") return "value_density_descending";
    if (problem_type == "activity_selection") return "earliest_finish_time";
    if (problem_type == "huffman_coding") return "standard_huffman";
    if (problem_type == "set_cover") return "max_newly_covered";
    if (problem_type == "bin_packing") return "first_fit_decreasing";
    return sid;
}

std::string resolve_oracle_id(const std::string& problem_type, const std::string& oid) {
    if (oid != "default" && !oid.empty()) return oid;
    if (problem_type == "coin_change" || problem_type == "knapsack_01" || problem_type == "activity_selection") {
        return "dp_exact";
    }
    if (problem_type == "fractional_knapsack") return "continuous_lp_exact";
    if (problem_type == "huffman_coding" || problem_type == "set_cover") return "subset_dp_exact";
    if (problem_type == "bin_packing") return "held_karp_exact";
    return oid;
}

struct SearchRunState {
    const SearchConfig& config;
    std::chrono::steady_clock::time_point start;
    SearchResult& res;
    double total_gap{0.0};
    bool time_limit_hit{false};
    bool candidate_limit_hit{false};
    bool early_stopped_any{false};
    bool exhausted_space{false};
    bool truncated_space{false};
    uint64_t current_budget{0};

    bool can_continue() {
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        if (elapsed_ms >= 0 && static_cast<uint64_t>(elapsed_ms) >= config.max_time_ms) {
            time_limit_hit = true;
            return false;
        }
        if (res.instances_evaluated >= current_budget) {
            if (current_budget >= config.max_candidates &&
                config.strategy == SearchStrategy::EXHAUSTIVE) {
                candidate_limit_hit = true;
            }
            return false;
        }
        return true;
    }

    template <typename InstanceT, typename BetterFn>
    bool record_evaluation(
        const InstanceT& inst,
        const core::GreedyResult& greedy,
        const core::OracleResult& oracle,
        const core::VerificationResult& ver,
        BetterFn&& is_smaller_fn)
    {
        ++res.instances_evaluated;
        if (ver.is_counterexample) {
            ++res.counterexamples_found;
            total_gap += ver.absolute_gap;
            if (ver.absolute_gap > res.worst_gap) {
                res.worst_gap = ver.absolute_gap;
            }

            bool update_best = false;
            if (!res.has_counterexample) {
                update_best = true;
            } else if (config.mode == SearchMode::WORST) {
                if (ver.absolute_gap > res.best_verification.absolute_gap) {
                    update_best = true;
                }
            } else if (config.mode == SearchMode::SMALLEST) {
                auto prev_inst = res.best_instance.get<InstanceT>();
                if (is_smaller_fn(inst, prev_inst)) {
                    update_best = true;
                }
            }

            if (update_best) {
                res.has_counterexample = true;
                res.best_instance = inst;
                res.best_greedy = greedy;
                res.best_oracle = oracle;
                res.best_verification = ver;
            }

            if (config.mode == SearchMode::ANY) {
                early_stopped_any = true;
                return false;
            }
        }
        return true;
    }
};

// --- Streaming Exhaustive Generators (return true iff completed naturally without stopping) ---

bool stream_coin_combinations(
    int64_t next_val,
    int64_t max_val,
    size_t k_remaining,
    std::vector<int64_t>& cur,
    const IntRange& target_range,
    const std::function<bool(const problems::CoinChangeInstance&)>& emit)
{
    if (k_remaining == 0) {
        for (int64_t t = target_range.min; t <= target_range.max; ++t) {
            if (!emit(problems::CoinChangeInstance{cur, t})) {
                return false;
            }
        }
        return true;
    }
    const int64_t last_possible = max_val - static_cast<int64_t>(k_remaining) + 1;
    for (int64_t v = next_val; v <= last_possible; ++v) {
        cur.push_back(v);
        if (!stream_coin_combinations(v + 1, max_val, k_remaining - 1, cur, target_range, emit)) {
            cur.pop_back();
            return false;
        }
        cur.pop_back();
    }
    return true;
}

bool stream_knapsack_items(
    size_t idx,
    size_t n,
    double capacity,
    const IntRange& weight_range,
    const IntRange& value_range,
    std::vector<problems::KnapsackItem>& items,
    const std::function<bool(const problems::Knapsack01Instance&)>& emit)
{
    if (idx == n) {
        return emit(problems::Knapsack01Instance{items, capacity});
    }
    for (int64_t w = weight_range.min; w <= weight_range.max; ++w) {
        for (int64_t v = value_range.min; v <= value_range.max; ++v) {
            items[idx] = {static_cast<int64_t>(idx + 1), static_cast<double>(v), static_cast<double>(w)};
            if (!stream_knapsack_items(idx + 1, n, capacity, weight_range, value_range, items, emit)) {
                return false;
            }
        }
    }
    return true;
}

bool stream_activities(
    size_t idx,
    size_t n,
    const IntRange& time_range,
    const IntRange& duration_range,
    std::vector<problems::Activity>& acts,
    const std::function<bool(const problems::ActivitySelectionInstance&)>& emit)
{
    if (idx == n) {
        return emit(problems::ActivitySelectionInstance{acts});
    }
    for (int64_t s = time_range.min; s <= time_range.max; ++s) {
        for (int64_t d = duration_range.min; d <= duration_range.max; ++d) {
            acts[idx] = {static_cast<int64_t>(idx + 1), s, s + d};
            if (!stream_activities(idx + 1, n, time_range, duration_range, acts, emit)) {
                return false;
            }
        }
    }
    return true;
}

bool stream_huffman_symbols(
    size_t idx,
    size_t n,
    const IntRange& freq_range,
    std::vector<problems::HuffmanSymbol>& syms,
    const std::function<bool(const problems::HuffmanCodingInstance&)>& emit)
{
    if (idx == n) {
        return emit(problems::HuffmanCodingInstance{syms});
    }
    for (int64_t f = freq_range.min; f <= freq_range.max; ++f) {
        syms[idx] = {static_cast<int64_t>(idx + 1), "S" + std::to_string(idx + 1), f};
        if (!stream_huffman_symbols(idx + 1, n, freq_range, syms, emit)) {
            return false;
        }
    }
    return true;
}

bool stream_set_cover_tuples(
    size_t slot,
    size_t m,
    size_t start_pool_idx,
    int64_t u,
    const std::vector<std::vector<int64_t>>& subset_pool,
    std::vector<problems::SetCoverSubset>& chosen,
    const std::function<bool(const problems::SetCoverInstance&)>& emit)
{
    if (slot == m) {
        return emit(problems::SetCoverInstance{u, chosen});
    }
    for (size_t i = start_pool_idx; i < subset_pool.size(); ++i) {
        chosen[slot] = {static_cast<int64_t>(slot + 1), subset_pool[i]};
        if (!stream_set_cover_tuples(slot + 1, m, i, u, subset_pool, chosen, emit)) {
            return false;
        }
    }
    return true;
}

bool stream_bin_packing_items(
    size_t idx,
    size_t n,
    int64_t capacity,
    const IntRange& size_range,
    std::vector<problems::BinItem>& items,
    const std::function<bool(const problems::BinPackingInstance&)>& emit)
{
    if (idx == n) {
        return emit(problems::BinPackingInstance{capacity, items});
    }
    int64_t hi = std::min(size_range.max, capacity);
    for (int64_t sz = size_range.min; sz <= hi; ++sz) {
        items[idx] = {static_cast<int64_t>(idx + 1), sz};
        if (!stream_bin_packing_items(idx + 1, n, capacity, size_range, items, emit)) {
            return false;
        }
    }
    return true;
}

} // namespace

SearchResult SearchEngine::run(const SearchConfig& config) {
    const auto search_start = std::chrono::steady_clock::now();
    SearchResult res;
    res.experiment_id = config.experiment_id;
    res.problem_type = config.problem_type;
    res.strategy_id = resolve_strategy_id(config.problem_type, config.strategy_id);
    res.oracle_id = resolve_oracle_id(config.problem_type, config.oracle_id);
    res.mode = config.mode;
    res.strategy = config.strategy;

    res.integrity_hash = compute_integrity_hash(config, res.strategy_id, res.oracle_id);
    nlohmann::json bounds = config.search_space.is_null() ? nlohmann::json::object() : config.search_space;
    res.reproducibility_token = nlohmann::json{
        {"schema_version", "2.0"},
        {"engine_version", "2.0.0"},
        {"experiment_id", config.experiment_id},
        {"problem_type", config.problem_type},
        {"strategy_id", res.strategy_id},
        {"oracle_id", res.oracle_id},
        {"mode", std::string(to_string(config.mode))},
        {"strategy", std::string(to_string(config.strategy))},
        {"random_seed", config.random_seed},
        {"max_candidates", config.max_candidates},
        {"max_time_ms", config.max_time_ms},
        {"search_space", bounds},
        {"integrity_hash", res.integrity_hash},
        {"result_digest", ""}
    };

    if (config.max_candidates == 0 || config.max_candidates > 10'000'000ULL) {
        res.status = core::Status::InvalidConfiguration("max_candidates must be in [1, 10000000].");
        return res;
    }
    if (config.max_time_ms > 300'000ULL) {
        res.status = core::Status::InvalidConfiguration("max_time_ms cannot exceed 300000 ms.");
        return res;
    }
    const uint64_t attempts_cap = (config.max_candidates > std::numeric_limits<uint64_t>::max() / 4ULL)
        ? std::numeric_limits<uint64_t>::max()
        : (config.max_candidates * 4ULL);
    if (!is_valid_strategy_id(config.problem_type, config.strategy_id)) {
        res.status = core::Status::InvalidConfiguration(
            "Unsupported strategy_id '" + config.strategy_id + "' for problem '" + config.problem_type + "'.");
        return res;
    }
    if (!is_valid_oracle_id(config.problem_type, config.oracle_id)) {
        res.status = core::Status::InvalidConfiguration(
            "Unsupported oracle_id '" + config.oracle_id + "' for problem '" + config.problem_type + "'.");
        return res;
    }

    std::mt19937_64 rng(config.random_seed);
    SearchRunState state{config, search_start, res};
    state.current_budget = config.max_candidates;

    auto compute_stage_caps = [&](uint64_t& exh_cap, uint64_t& guided_cap) {
        if (config.strategy == SearchStrategy::EXHAUSTIVE) {
            exh_cap = config.max_candidates;
            guided_cap = exh_cap;
        } else if (config.strategy == SearchStrategy::GUIDED) {
            exh_cap = 0;
            guided_cap = config.max_candidates;
        } else if (config.strategy == SearchStrategy::HYBRID) {
            exh_cap = (config.max_candidates >= 3) ? (config.max_candidates / 3) : config.max_candidates;
            uint64_t rem = config.max_candidates - exh_cap;
            guided_cap = exh_cap + ((rem >= 2) ? (rem / 2) : rem);
        } else {
            exh_cap = 0;
            guided_cap = 0;
        }
    };

    if (config.problem_type == "coin_change") {
        CoinChangeSearchSpace space;
        if (!config.search_space.is_null() && !config.search_space.empty()) {
            space = config.search_space.get<CoinChangeSearchSpace>();
        }
        if (space.denomination_count.min < 1 || space.denomination_count.min > space.denomination_count.max ||
            space.denomination_count.max > 50 ||
            space.denomination_range.min < 1 || space.denomination_range.min > space.denomination_range.max ||
            space.denomination_range.max > 100'000 ||
            space.target_range.min < 1 || space.target_range.min > space.target_range.max ||
            space.target_range.max > 100'000 ||
            space.denomination_range.span() < space.denomination_count.min) {
            res.status = core::Status::InvalidConfiguration("Invalid coin_change search_space bounds.");
            return res;
        }
        res.estimated_space_size = space.estimate_cardinality();

        auto eval_coin = [&](const problems::CoinChangeInstance& inst) -> bool {
            if (!state.can_continue()) return false;
            auto greedy = problems::CoinChangeProblem::solve_greedy(inst, res.strategy_id);
            auto oracle = (config.oracle_id == "bfs_exact")
                ? problems::CoinChangeProblem::solve_exact_bfs(inst)
                : problems::CoinChangeProblem::solve_exact_dp(inst);
            auto ver = core::verify(problems::CoinChangeProblem::objective(), greedy, oracle);
            return state.record_evaluation(inst, greedy, oracle, ver,
                [](const problems::CoinChangeInstance& a, const problems::CoinChangeInstance& b) {
                    if (a.target != b.target) return a.target < b.target;
                    if (a.denominations.size() != b.denominations.size()) return a.denominations.size() < b.denominations.size();
                    return a.denominations < b.denominations;
                });
        };

        uint64_t exh_cap = 0, guided_cap = 0;
        compute_stage_caps(exh_cap, guided_cap);

        bool stop_all = false;
        if (exh_cap > 0) {
            state.current_budget = exh_cap;
            bool finished_all = true;
            for (int64_t k = space.denomination_count.min; k <= space.denomination_count.max; ++k) {
                if (space.denomination_range.span() < k) continue;
                std::vector<int64_t> cur;
                if (!stream_coin_combinations(space.denomination_range.min, space.denomination_range.max,
                                              static_cast<size_t>(k), cur, space.target_range, eval_coin)) {
                    finished_all = false;
                    break;
                }
            }
            if (finished_all) {
                state.exhausted_space = true;
                stop_all = true;
            } else if (state.early_stopped_any || state.time_limit_hit || config.strategy == SearchStrategy::EXHAUSTIVE) {
                stop_all = true;
            }
        }

        if (!stop_all && guided_cap > res.instances_evaluated) {
            state.current_budget = guided_cap;
            bool guided_done = false;
            // Remainder traps within bounds
            for (int64_t c = std::max<int64_t>(3, space.denomination_range.min + 2);
                 c <= space.denomination_range.max && !guided_done; ++c) {
                if (space.denomination_count.min <= 3 && space.denomination_count.max >= 3 &&
                    space.denomination_range.min <= 1) {
                    int64_t t1 = 2 * (c - 1);
                    if (t1 >= space.target_range.min && t1 <= space.target_range.max) {
                        if (!eval_coin({{1, c - 1, c}, t1})) { guided_done = true; break; }
                    }
                    if (c + 1 <= space.denomination_range.max) {
                        int64_t t2 = 2 * c;
                        if (t2 >= space.target_range.min && t2 <= space.target_range.max) {
                            if (!eval_coin({{1, c, c + 1}, t2})) { guided_done = true; break; }
                        }
                    }
                }
            }
            // Guided sampling biased toward non-canonical mid-range pairs
            std::uniform_int_distribution<int64_t> dist_k(space.denomination_count.min, space.denomination_count.max);
            std::uniform_int_distribution<int64_t> dist_d(space.denomination_range.min, space.denomination_range.max);
            std::uniform_int_distribution<int64_t> dist_t(space.target_range.min, space.target_range.max);
            uint64_t attempts = 0;
            const int64_t d_span = space.denomination_range.span();
            while (!guided_done && res.instances_evaluated < guided_cap && attempts < attempts_cap && state.can_continue()) {
                ++attempts;
                int64_t k = std::min(dist_k(rng), d_span);
                std::vector<int64_t> coins;
                if (space.denomination_range.min <= 1 && k >= 2) coins.push_back(1);
                while (static_cast<int64_t>(coins.size()) < k) {
                    int64_t v = dist_d(rng);
                    if (std::find(coins.begin(), coins.end(), v) == coins.end()) coins.push_back(v);
                }
                std::sort(coins.begin(), coins.end());
                int64_t t = (coins.size() >= 2 && coins[1] <= space.target_range.max / 2 && 2 * coins[1] >= space.target_range.min && (attempts % 2 == 0))
                    ? (2 * coins[1])
                    : dist_t(rng);
                if (!eval_coin({coins, t})) guided_done = true;
            }
            if (state.early_stopped_any || state.time_limit_hit) stop_all = true;
        }

        if (!stop_all && res.instances_evaluated < config.max_candidates) {
            state.current_budget = config.max_candidates;
            std::uniform_int_distribution<int64_t> dist_k(space.denomination_count.min, space.denomination_count.max);
            std::uniform_int_distribution<int64_t> dist_d(space.denomination_range.min, space.denomination_range.max);
            std::uniform_int_distribution<int64_t> dist_t(space.target_range.min, space.target_range.max);
            uint64_t attempts = 0;
            const int64_t d_span = space.denomination_range.span();
            while (res.instances_evaluated < config.max_candidates && attempts < attempts_cap && state.can_continue()) {
                ++attempts;
                int64_t k = std::min(dist_k(rng), d_span);
                std::vector<int64_t> coins;
                while (static_cast<int64_t>(coins.size()) < k) {
                    int64_t v = dist_d(rng);
                    if (std::find(coins.begin(), coins.end(), v) == coins.end()) coins.push_back(v);
                }
                std::sort(coins.begin(), coins.end());
                if (!eval_coin({coins, dist_t(rng)})) break;
            }
        }
    } else if (config.problem_type == "knapsack_01" || config.problem_type == "fractional_knapsack") {
        KnapsackSearchSpace space;
        if (!config.search_space.is_null() && !config.search_space.empty()) {
            space = config.search_space.get<KnapsackSearchSpace>();
        }
        if (space.item_count.min < 1 || space.item_count.min > space.item_count.max ||
            space.item_count.max > 50 ||
            space.weight_range.min < 1 || space.weight_range.min > space.weight_range.max ||
            space.weight_range.max > 100'000 ||
            space.value_range.min < 1 || space.value_range.min > space.value_range.max ||
            space.value_range.max > 100'000 ||
            space.capacity_range.min < 1 || space.capacity_range.min > space.capacity_range.max ||
            space.capacity_range.max > 100'000) {
            res.status = core::Status::InvalidConfiguration("Invalid knapsack search_space bounds.");
            return res;
        }
        res.estimated_space_size = space.estimate_cardinality();

        auto eval_knapsack = [&](const problems::Knapsack01Instance& inst) -> bool {
            if (!state.can_continue()) return false;
            core::GreedyResult greedy;
            core::OracleResult oracle;
            core::VerificationResult ver;
            if (config.problem_type == "knapsack_01") {
                greedy = problems::Knapsack01Problem::solve_greedy(inst, res.strategy_id);
                oracle = (config.oracle_id == "exhaustive_exact")
                    ? problems::Knapsack01Problem::solve_exact_exhaustive(inst)
                    : problems::Knapsack01Problem::solve_exact_dp(inst);
                ver = core::verify(problems::Knapsack01Problem::objective(), greedy, oracle);
            } else {
                problems::FractionalKnapsackInstance frac{inst.items, inst.capacity};
                greedy = problems::FractionalKnapsackProblem::solve_greedy(frac, res.strategy_id);
                oracle = problems::FractionalKnapsackProblem::solve_exact_lp(frac);
                ver = core::verify(problems::FractionalKnapsackProblem::objective(), greedy, oracle);
            }
            return state.record_evaluation(inst, greedy, oracle, ver,
                [](const problems::Knapsack01Instance& a, const problems::Knapsack01Instance& b) {
                    if (a.items.size() != b.items.size()) return a.items.size() < b.items.size();
                    return a.capacity < b.capacity;
                });
        };

        uint64_t exh_cap = 0, guided_cap = 0;
        compute_stage_caps(exh_cap, guided_cap);

        bool stop_all = false;
        if (exh_cap > 0) {
            state.current_budget = exh_cap;
            bool finished_all = true;
            for (int64_t n = space.item_count.min; n <= space.item_count.max && finished_all; ++n) {
                for (int64_t c = space.capacity_range.min; c <= space.capacity_range.max && finished_all; ++c) {
                    std::vector<problems::KnapsackItem> items(static_cast<size_t>(n));
                    if (!stream_knapsack_items(0, static_cast<size_t>(n), static_cast<double>(c),
                                               space.weight_range, space.value_range, items, eval_knapsack)) {
                        finished_all = false;
                    }
                }
            }
            if (finished_all) {
                state.exhausted_space = true;
                stop_all = true;
            } else if (state.early_stopped_any || state.time_limit_hit || config.strategy == SearchStrategy::EXHAUSTIVE) {
                stop_all = true;
            }
        }

        if (!stop_all && guided_cap > res.instances_evaluated) {
            state.current_budget = guided_cap;
            bool guided_done = false;
            // Guided capacity-stranding trap constrained inside configured bounds
            int64_t c_mid = (space.capacity_range.min + space.capacity_range.max) / 2;
            int64_t w_half = std::clamp(c_mid / 2, space.weight_range.min, space.weight_range.max);
            int64_t w_small = std::clamp(std::max<int64_t>(1, w_half / 2), space.weight_range.min, space.weight_range.max);
            int64_t v_high = space.value_range.max;
            int64_t v_med = std::clamp((v_high * 2) / 3, space.value_range.min, space.value_range.max);
            if (space.item_count.min <= 3 && space.item_count.max >= 3 && w_half * 2 <= space.capacity_range.max) {
                double c_trap = static_cast<double>(std::max(space.capacity_range.min, w_half * 2));
                problems::Knapsack01Instance trap{
                    {
                        {1, static_cast<double>(std::min(space.value_range.max, std::max<int64_t>(1, v_med))), static_cast<double>(w_small)},
                        {2, static_cast<double>(std::min(space.value_range.max, std::max(space.value_range.min, v_high - 1))), static_cast<double>(w_half)},
                        {3, static_cast<double>(v_high), static_cast<double>(w_half)}
                    },
                    c_trap
                };
                if (!eval_knapsack(trap)) guided_done = true;
            }

            // Guided capacity-tight sampling (items sum > capacity)
            std::uniform_int_distribution<int64_t> dist_n(space.item_count.min, space.item_count.max);
            std::uniform_int_distribution<int64_t> dist_w(space.weight_range.min, space.weight_range.max);
            std::uniform_int_distribution<int64_t> dist_v(space.value_range.min, space.value_range.max);
            std::uniform_int_distribution<int64_t> dist_c(space.capacity_range.min, space.capacity_range.max);
            while (!guided_done && res.instances_evaluated < guided_cap) {
                problems::Knapsack01Instance inst;
                int64_t n = dist_n(rng);
                int64_t c = dist_c(rng);
                inst.capacity = static_cast<double>(c);
                int64_t w_cap = std::min(space.weight_range.max, std::max(space.weight_range.min, c));
                std::uniform_int_distribution<int64_t> dist_w_tight(space.weight_range.min, w_cap);
                for (int64_t j = 1; j <= n; ++j) {
                    inst.items.push_back({j, static_cast<double>(dist_v(rng)), static_cast<double>(dist_w_tight(rng))});
                }
                if (!eval_knapsack(inst)) guided_done = true;
            }
            if (state.early_stopped_any || state.time_limit_hit) stop_all = true;
        }

        if (!stop_all && res.instances_evaluated < config.max_candidates) {
            state.current_budget = config.max_candidates;
            std::uniform_int_distribution<int64_t> dist_n(space.item_count.min, space.item_count.max);
            std::uniform_int_distribution<int64_t> dist_w(space.weight_range.min, space.weight_range.max);
            std::uniform_int_distribution<int64_t> dist_v(space.value_range.min, space.value_range.max);
            std::uniform_int_distribution<int64_t> dist_c(space.capacity_range.min, space.capacity_range.max);
            while (res.instances_evaluated < config.max_candidates) {
                problems::Knapsack01Instance inst;
                inst.capacity = static_cast<double>(dist_c(rng));
                int64_t n = dist_n(rng);
                for (int64_t j = 1; j <= n; ++j) {
                    inst.items.push_back({j, static_cast<double>(dist_v(rng)), static_cast<double>(dist_w(rng))});
                }
                if (!eval_knapsack(inst)) break;
            }
        }
    } else if (config.problem_type == "activity_selection") {
        ActivitySelectionSearchSpace space;
        if (!config.search_space.is_null() && !config.search_space.empty()) {
            space = config.search_space.get<ActivitySelectionSearchSpace>();
        }
        if (space.activity_count.min < 1 || space.activity_count.min > space.activity_count.max ||
            space.activity_count.max > 50 ||
            space.time_range.min < 0 || space.time_range.min > space.time_range.max ||
            space.time_range.max > 100'000 ||
            space.duration_range.min < 1 || space.duration_range.min > space.duration_range.max ||
            space.duration_range.max > 100'000) {
            res.status = core::Status::InvalidConfiguration("Invalid activity_selection search_space bounds.");
            return res;
        }
        res.estimated_space_size = space.estimate_cardinality();

        auto eval_activity = [&](const problems::ActivitySelectionInstance& inst) -> bool {
            if (!state.can_continue()) return false;
            auto greedy = problems::ActivitySelectionProblem::solve_greedy(inst, res.strategy_id);
            auto oracle = (config.oracle_id == "exhaustive_exact")
                ? problems::ActivitySelectionProblem::solve_exact_exhaustive(inst)
                : problems::ActivitySelectionProblem::solve_exact_dp(inst);
            auto ver = core::verify(problems::ActivitySelectionProblem::objective(), greedy, oracle);
            return state.record_evaluation(inst, greedy, oracle, ver,
                [](const problems::ActivitySelectionInstance& a, const problems::ActivitySelectionInstance& b) {
                    return a.activities.size() < b.activities.size();
                });
        };

        uint64_t exh_cap = 0, guided_cap = 0;
        compute_stage_caps(exh_cap, guided_cap);

        bool stop_all = false;
        if (exh_cap > 0) {
            state.current_budget = exh_cap;
            bool finished_all = true;
            for (int64_t n = space.activity_count.min; n <= space.activity_count.max && finished_all; ++n) {
                std::vector<problems::Activity> acts(static_cast<size_t>(n));
                if (!stream_activities(0, static_cast<size_t>(n), space.time_range, space.duration_range, acts, eval_activity)) {
                    finished_all = false;
                }
            }
            if (finished_all) {
                state.exhausted_space = true;
                stop_all = true;
            } else if (state.early_stopped_any || state.time_limit_hit || config.strategy == SearchStrategy::EXHAUSTIVE) {
                stop_all = true;
            }
        }

        if (!stop_all && guided_cap > res.instances_evaluated) {
            state.current_budget = guided_cap;
            bool guided_done = false;
            // Guided bridge-overlap trap inside bounds
            int64_t t0 = space.time_range.min;
            int64_t d_short = space.duration_range.min;
            int64_t d_long = std::min(space.duration_range.max, d_short + 2);
            if (space.activity_count.min <= 3 && space.activity_count.max >= 3 &&
                t0 + d_long <= space.time_range.max) {
                problems::ActivitySelectionInstance bridge{{
                    {1, t0, t0 + d_long},
                    {2, t0 + d_long - 1, t0 + d_long - 1 + d_short},
                    {3, t0 + d_long, t0 + 2 * d_long}
                }};
                if (!eval_activity(bridge)) guided_done = true;
            }
            // Guided dense-overlap sampling
            int64_t dense_t_max = std::min(space.time_range.max, space.time_range.min + std::max<int64_t>(2, space.duration_range.max * 2));
            std::uniform_int_distribution<int64_t> dist_n(space.activity_count.min, space.activity_count.max);
            std::uniform_int_distribution<int64_t> dist_s(space.time_range.min, dense_t_max);
            std::uniform_int_distribution<int64_t> dist_d(space.duration_range.min, space.duration_range.max);
            while (!guided_done && res.instances_evaluated < guided_cap) {
                problems::ActivitySelectionInstance inst;
                int64_t n = dist_n(rng);
                for (int64_t j = 1; j <= n; ++j) {
                    int64_t s = dist_s(rng);
                    inst.activities.push_back({j, s, s + dist_d(rng)});
                }
                if (!eval_activity(inst)) guided_done = true;
            }
            if (state.early_stopped_any || state.time_limit_hit) stop_all = true;
        }

        if (!stop_all && res.instances_evaluated < config.max_candidates) {
            state.current_budget = config.max_candidates;
            std::uniform_int_distribution<int64_t> dist_n(space.activity_count.min, space.activity_count.max);
            std::uniform_int_distribution<int64_t> dist_start(space.time_range.min, space.time_range.max);
            std::uniform_int_distribution<int64_t> dist_dur(space.duration_range.min, space.duration_range.max);
            while (res.instances_evaluated < config.max_candidates) {
                problems::ActivitySelectionInstance inst;
                int64_t n = dist_n(rng);
                for (int64_t j = 1; j <= n; ++j) {
                    int64_t s = dist_start(rng);
                    inst.activities.push_back({j, s, s + dist_dur(rng)});
                }
                if (!eval_activity(inst)) break;
            }
        }
    } else if (config.problem_type == "huffman_coding") {
        HuffmanCodingSearchSpace space;
        if (!config.search_space.is_null() && !config.search_space.empty()) {
            space = config.search_space.get<HuffmanCodingSearchSpace>();
        }
        if (space.symbol_count.min < 2 || space.symbol_count.min > space.symbol_count.max ||
            space.symbol_count.max > 14 ||
            space.frequency_range.min < 1 || space.frequency_range.min > space.frequency_range.max ||
            space.frequency_range.max > 100'000) {
            res.status = core::Status::InvalidConfiguration("Invalid huffman_coding search_space bounds (symbol_count in [2, 14], frequency_range <= 100000).");
            return res;
        }
        res.estimated_space_size = space.estimate_cardinality();

        auto eval_huffman = [&](const problems::HuffmanCodingInstance& inst) -> bool {
            if (!state.can_continue()) return false;
            auto greedy = problems::HuffmanCodingProblem::solve_greedy(inst, res.strategy_id);
            auto oracle = problems::HuffmanCodingProblem::solve_exact_subset_dp(inst);
            auto ver = core::verify(problems::HuffmanCodingProblem::objective(), greedy, oracle);
            return state.record_evaluation(inst, greedy, oracle, ver,
                [](const problems::HuffmanCodingInstance& a, const problems::HuffmanCodingInstance& b) {
                    if (a.symbols.size() != b.symbols.size()) return a.symbols.size() < b.symbols.size();
                    int64_t sa = 0, sb = 0;
                    for (const auto& s : a.symbols) sa += s.frequency;
                    for (const auto& s : b.symbols) sb += s.frequency;
                    return sa < sb;
                });
        };

        uint64_t exh_cap = 0, guided_cap = 0;
        compute_stage_caps(exh_cap, guided_cap);

        bool stop_all = false;
        if (exh_cap > 0) {
            state.current_budget = exh_cap;
            bool finished_all = true;
            for (int64_t n = space.symbol_count.min; n <= space.symbol_count.max && finished_all; ++n) {
                std::vector<problems::HuffmanSymbol> syms(static_cast<size_t>(n));
                if (!stream_huffman_symbols(0, static_cast<size_t>(n), space.frequency_range, syms, eval_huffman)) {
                    finished_all = false;
                }
            }
            if (finished_all) {
                state.exhausted_space = true;
                stop_all = true;
            } else if (state.early_stopped_any || state.time_limit_hit || config.strategy == SearchStrategy::EXHAUSTIVE) {
                stop_all = true;
            }
        }

        if (!stop_all && guided_cap > res.instances_evaluated) {
            state.current_budget = guided_cap;
            bool guided_done = false;
            // Guided Shannon-Fano partition-imbalance traps within bounds
            if (space.symbol_count.min <= 5 && space.symbol_count.max >= 5 &&
                space.frequency_range.min <= 15 && space.frequency_range.max >= 36) {
                problems::HuffmanCodingInstance sf_trap{{
                    {1, "S1", 36}, {2, "S2", 18}, {3, "S3", 16}, {4, "S4", 15}, {5, "S5", 15}
                }};
                if (!eval_huffman(sf_trap)) guided_done = true;
            }
            // Guided clustered-frequency sampling around median frequency
            int64_t f_mid = (space.frequency_range.min + space.frequency_range.max) / 2;
            int64_t f_lo = std::max(space.frequency_range.min, f_mid / 2);
            int64_t f_hi = std::min(space.frequency_range.max, std::max(f_lo + 1, f_mid + f_mid / 2));
            std::uniform_int_distribution<int64_t> dist_n(space.symbol_count.min, space.symbol_count.max);
            std::uniform_int_distribution<int64_t> dist_f(f_lo, f_hi);
            while (!guided_done && res.instances_evaluated < guided_cap) {
                problems::HuffmanCodingInstance inst;
                int64_t n = dist_n(rng);
                for (int64_t j = 1; j <= n; ++j) {
                    inst.symbols.push_back({j, "S" + std::to_string(j), dist_f(rng)});
                }
                if (!eval_huffman(inst)) guided_done = true;
            }
            if (state.early_stopped_any || state.time_limit_hit) stop_all = true;
        }

        if (!stop_all && res.instances_evaluated < config.max_candidates) {
            state.current_budget = config.max_candidates;
            std::uniform_int_distribution<int64_t> dist_n(space.symbol_count.min, space.symbol_count.max);
            std::uniform_int_distribution<int64_t> dist_f(space.frequency_range.min, space.frequency_range.max);
            while (res.instances_evaluated < config.max_candidates) {
                problems::HuffmanCodingInstance inst;
                int64_t n = dist_n(rng);
                for (int64_t j = 1; j <= n; ++j) {
                    inst.symbols.push_back({j, "S" + std::to_string(j), dist_f(rng)});
                }
                if (!eval_huffman(inst)) break;
            }
        }
    } else if (config.problem_type == "set_cover") {
        SetCoverSearchSpace space;
        if (!config.search_space.is_null() && !config.search_space.empty()) {
            space = config.search_space.get<SetCoverSearchSpace>();
        }
        if (space.universe_size.min < 2 || space.universe_size.min > space.universe_size.max ||
            space.universe_size.max > 20 ||
            space.subset_count.min < 2 || space.subset_count.min > space.subset_count.max ||
            space.subset_count.max > 16 ||
            space.subset_size_range.min < 1 || space.subset_size_range.min > space.subset_size_range.max ||
            space.subset_size_range.max > 20 ||
            space.subset_size_range.min > space.universe_size.max) {
            res.status = core::Status::InvalidConfiguration("Invalid set_cover search_space bounds (universe_size in [2,20], subset_count in [2,16]).");
            return res;
        }
        res.estimated_space_size = space.estimate_cardinality();

        auto eval_sc = [&](const problems::SetCoverInstance& inst) -> bool {
            if (!state.can_continue()) return false;
            auto greedy = problems::SetCoverProblem::solve_greedy(inst, res.strategy_id);
            auto oracle = (res.oracle_id == "exhaustive_exact")
                ? problems::SetCoverProblem::solve_exact_exhaustive(inst)
                : problems::SetCoverProblem::solve_exact_dp(inst);
            auto ver = core::verify(problems::SetCoverProblem::objective(), greedy, oracle);
            return state.record_evaluation(inst, greedy, oracle, ver,
                [](const problems::SetCoverInstance& a, const problems::SetCoverInstance& b) {
                    if (a.subsets.size() != b.subsets.size()) return a.subsets.size() < b.subsets.size();
                    return a.universe_size < b.universe_size;
                });
        };

        uint64_t exh_cap = 0, guided_cap = 0;
        compute_stage_caps(exh_cap, guided_cap);

        bool stop_all = false;
        if (exh_cap > 0) {
            state.current_budget = exh_cap;
            bool finished_all = true;
            for (int64_t u = space.universe_size.min; u <= space.universe_size.max && finished_all; ++u) {
                if (u > 10) {
                    // Pool of 2^u subsets would exceed streaming memory; exit to partial/sampled cleanly
                    finished_all = false;
                    state.truncated_space = true;
                    break;
                }
                std::vector<std::vector<int64_t>> pool;
                uint32_t max_mask = 1U << static_cast<uint32_t>(u);
                for (uint32_t mask = 1; mask < max_mask; ++mask) {
                    int pop = __builtin_popcount(mask);
                    if (pop >= space.subset_size_range.min && pop <= space.subset_size_range.max) {
                        std::vector<int64_t> els;
                        for (int64_t bit = 0; bit < u; ++bit) {
                            if (mask & (1U << static_cast<uint32_t>(bit))) els.push_back(bit);
                        }
                        pool.push_back(std::move(els));
                    }
                }
                if (pool.empty()) continue;
                for (int64_t m = space.subset_count.min; m <= space.subset_count.max && finished_all; ++m) {
                    std::vector<problems::SetCoverSubset> chosen(static_cast<size_t>(m));
                    if (!stream_set_cover_tuples(0, static_cast<size_t>(m), 0, u, pool, chosen, eval_sc)) {
                        finished_all = false;
                    }
                }
            }
            if (finished_all) {
                state.exhausted_space = true;
                stop_all = true;
            } else if (state.early_stopped_any || state.time_limit_hit || config.strategy == SearchStrategy::EXHAUSTIVE) {
                stop_all = true;
            }
        }

        if (!stop_all && guided_cap > res.instances_evaluated) {
            state.current_budget = guided_cap;
            bool guided_done = false;
            if (space.universe_size.min <= 6 && space.universe_size.max >= 6 &&
                space.subset_count.min <= 3 && space.subset_count.max >= 3 &&
                space.subset_size_range.min <= 3 && space.subset_size_range.max >= 4) {
                problems::SetCoverInstance chvatal{
                    6,
                    {{1, {0, 2, 4}}, {2, {1, 3, 5}}, {3, {0, 1, 2, 3}}}
                };
                if (!eval_sc(chvatal)) guided_done = true;
            }
            std::uniform_int_distribution<int64_t> dist_u(space.universe_size.min, space.universe_size.max);
            std::uniform_int_distribution<int64_t> dist_m(space.subset_count.min, space.subset_count.max);
            while (!guided_done && res.instances_evaluated < guided_cap) {
                int64_t u = dist_u(rng);
                int64_t m = dist_m(rng);
                problems::SetCoverInstance inst{u, {}};
                int64_t half = std::max<int64_t>(2, u / 2);
                int64_t lo_s = std::min(u, space.subset_size_range.min);
                int64_t hi_s = std::min(u, space.subset_size_range.max);
                std::uniform_int_distribution<int64_t> dist_k(lo_s, std::max(lo_s, hi_s));
                for (int64_t i = 1; i <= m; ++i) {
                    int64_t k = (i == 1 && half >= lo_s && half <= hi_s) ? half : dist_k(rng);
                    std::vector<int64_t> pool(static_cast<size_t>(u));
                    std::iota(pool.begin(), pool.end(), 0);
                    std::shuffle(pool.begin(), pool.end(), rng);
                    pool.resize(static_cast<size_t>(std::max<int64_t>(1, k)));
                    inst.subsets.push_back({i, std::move(pool)});
                }
                if (!eval_sc(inst)) guided_done = true;
            }
            if (state.early_stopped_any || state.time_limit_hit) stop_all = true;
        }

        if (!stop_all && res.instances_evaluated < config.max_candidates) {
            state.current_budget = config.max_candidates;
            std::uniform_int_distribution<int64_t> dist_u(space.universe_size.min, space.universe_size.max);
            std::uniform_int_distribution<int64_t> dist_m(space.subset_count.min, space.subset_count.max);
            while (res.instances_evaluated < config.max_candidates) {
                int64_t u = dist_u(rng);
                int64_t m = dist_m(rng);
                problems::SetCoverInstance inst{u, {}};
                int64_t lo_s = std::min(u, space.subset_size_range.min);
                int64_t hi_s = std::min(u, space.subset_size_range.max);
                std::uniform_int_distribution<int64_t> dist_k(lo_s, std::max(lo_s, hi_s));
                for (int64_t i = 1; i <= m; ++i) {
                    std::vector<int64_t> pool(static_cast<size_t>(u));
                    std::iota(pool.begin(), pool.end(), 0);
                    std::shuffle(pool.begin(), pool.end(), rng);
                    pool.resize(static_cast<size_t>(std::max<int64_t>(1, dist_k(rng))));
                    inst.subsets.push_back({i, std::move(pool)});
                }
                if (!eval_sc(inst)) break;
            }
        }
    } else if (config.problem_type == "bin_packing") {
        BinPackingSearchSpace space;
        if (!config.search_space.is_null() && !config.search_space.empty()) {
            space = config.search_space.get<BinPackingSearchSpace>();
        }
        if (space.item_count.min < 2 || space.item_count.min > space.item_count.max ||
            space.item_count.max > 16 ||
            space.size_range.min < 1 || space.size_range.min > space.size_range.max ||
            space.size_range.max > 1000 ||
            space.capacity_range.min < space.size_range.min ||
            space.capacity_range.min > space.capacity_range.max ||
            space.capacity_range.max > 1000) {
            res.status = core::Status::InvalidConfiguration("Invalid bin_packing search_space bounds (item_count in [2,16], size_range.min <= capacity_range.min, max <= 1000).");
            return res;
        }
        res.estimated_space_size = space.estimate_cardinality();

        auto eval_bp = [&](const problems::BinPackingInstance& inst) -> bool {
            if (!state.can_continue()) return false;
            auto greedy = problems::BinPackingProblem::solve_greedy(inst, res.strategy_id);
            auto oracle = (res.oracle_id == "exhaustive_exact")
                ? problems::BinPackingProblem::solve_exact_exhaustive(inst)
                : problems::BinPackingProblem::solve_exact_dp(inst);
            auto ver = core::verify(problems::BinPackingProblem::objective(), greedy, oracle);
            return state.record_evaluation(inst, greedy, oracle, ver,
                [](const problems::BinPackingInstance& a, const problems::BinPackingInstance& b) {
                    if (a.items.size() != b.items.size()) return a.items.size() < b.items.size();
                    return a.bin_capacity < b.bin_capacity;
                });
        };

        uint64_t exh_cap = 0, guided_cap = 0;
        compute_stage_caps(exh_cap, guided_cap);

        bool stop_all = false;
        if (exh_cap > 0) {
            state.current_budget = exh_cap;
            bool finished_all = true;
            for (int64_t cap = space.capacity_range.min; cap <= space.capacity_range.max && finished_all; ++cap) {
                for (int64_t n = space.item_count.min; n <= space.item_count.max && finished_all; ++n) {
                    std::vector<problems::BinItem> items(static_cast<size_t>(n));
                    if (!stream_bin_packing_items(0, static_cast<size_t>(n), cap, space.size_range, items, eval_bp)) {
                        finished_all = false;
                    }
                }
            }
            if (finished_all) {
                state.exhausted_space = true;
                stop_all = true;
            } else if (state.early_stopped_any || state.time_limit_hit || config.strategy == SearchStrategy::EXHAUSTIVE) {
                stop_all = true;
            }
        }

        if (!stop_all && guided_cap > res.instances_evaluated) {
            state.current_budget = guided_cap;
            bool guided_done = false;
            if (space.item_count.min <= 6 && space.item_count.max >= 6 &&
                space.capacity_range.min <= 10 && space.capacity_range.max >= 10 &&
                space.size_range.min <= 2 && space.size_range.max >= 5) {
                problems::BinPackingInstance ffd_trap{
                    10, {{1, 5}, {2, 4}, {3, 4}, {4, 3}, {5, 2}, {6, 2}}
                };
                if (!eval_bp(ffd_trap)) guided_done = true;
            }
            std::uniform_int_distribution<int64_t> dist_c(space.capacity_range.min, space.capacity_range.max);
            std::uniform_int_distribution<int64_t> dist_n(space.item_count.min, space.item_count.max);
            while (!guided_done && res.instances_evaluated < guided_cap) {
                int64_t cap = dist_c(rng);
                int64_t n = dist_n(rng);
                int64_t lo_s = space.size_range.min;
                int64_t hi_s = std::min(space.size_range.max, cap);
                std::uniform_int_distribution<int64_t> dist_s(lo_s, std::max(lo_s, hi_s));
                problems::BinPackingInstance inst{cap, {}};
                for (int64_t i = 1; i <= n; ++i) {
                    int64_t sz = (rng() % 3 == 0 && cap / 2 >= lo_s && cap / 2 <= hi_s)
                        ? std::clamp<int64_t>(cap / 2 - 1 + static_cast<int64_t>(rng() % 3), lo_s, hi_s)
                        : dist_s(rng);
                    inst.items.push_back({i, sz});
                }
                if (!eval_bp(inst)) guided_done = true;
            }
            if (state.early_stopped_any || state.time_limit_hit) stop_all = true;
        }

        if (!stop_all && res.instances_evaluated < config.max_candidates) {
            state.current_budget = config.max_candidates;
            std::uniform_int_distribution<int64_t> dist_c(space.capacity_range.min, space.capacity_range.max);
            std::uniform_int_distribution<int64_t> dist_n(space.item_count.min, space.item_count.max);
            while (res.instances_evaluated < config.max_candidates) {
                int64_t cap = dist_c(rng);
                int64_t n = dist_n(rng);
                int64_t hi_s = std::min(space.size_range.max, cap);
                std::uniform_int_distribution<int64_t> dist_s(space.size_range.min, std::max(space.size_range.min, hi_s));
                problems::BinPackingInstance inst{cap, {}};
                for (int64_t i = 1; i <= n; ++i) {
                    inst.items.push_back({i, dist_s(rng)});
                }
                if (!eval_bp(inst)) break;
            }
        }
    } else {
        res.status = core::Status::InvalidConfiguration("Unknown problem type: " + config.problem_type);
        return res;
    }

    const auto search_end = std::chrono::steady_clock::now();
    res.elapsed_time_ms = std::chrono::duration<double, std::milli>(search_end - search_start).count();

    if (res.instances_evaluated > 0) {
        res.failure_rate = static_cast<double>(res.counterexamples_found) / static_cast<double>(res.instances_evaluated);
    }
    if (res.counterexamples_found > 0) {
        res.average_gap = state.total_gap / static_cast<double>(res.counterexamples_found);
    }

    if (res.estimated_space_size > 0) {
        res.coverage_ratio = std::min(1.0, static_cast<double>(res.instances_evaluated) / static_cast<double>(res.estimated_space_size));
    } else {
        res.coverage_ratio = 0.0;
    }

    // Honest coverage computed strictly from actual counts and whether the full space completed
    if (state.exhausted_space && res.instances_evaluated > 0 &&
        !state.time_limit_hit && !state.candidate_limit_hit && !state.early_stopped_any && !state.truncated_space) {
        res.coverage = SearchCoverage::EXHAUSTIVE;
        res.coverage_ratio = 1.0;
    } else if (config.strategy == SearchStrategy::EXHAUSTIVE) {
        res.coverage = SearchCoverage::PARTIAL;
    } else {
        res.coverage = SearchCoverage::SAMPLED;
    }

    if (state.time_limit_hit) {
        res.status = core::Status::TimedOut("Search reached maximum time limit (" + std::to_string(config.max_time_ms) + " ms)");
    } else if (state.candidate_limit_hit || state.truncated_space) {
        res.status = core::Status::SearchIncomplete(state.truncated_space
            ? "Search space exceeded streaming enumeration cap and ended incomplete"
            : ("Search reached maximum candidate evaluation limit (" + std::to_string(config.max_candidates) + ")"));
    } else if (!res.has_counterexample) {
        res.status = core::Status::NoCounterexampleFound("Search completed: no counterexample discovered within bounds");
    } else {
        res.status = core::Status::OK();
    }

    res.result_digest = compute_result_digest(res);
    res.reproducibility_token["result_digest"] = res.result_digest;

    return res;
}

} // namespace greedybreaker::search
