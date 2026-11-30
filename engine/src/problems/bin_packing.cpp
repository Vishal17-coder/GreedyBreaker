#include "greedybreaker/problems/bin_packing.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <sstream>
#include <vector>

namespace greedybreaker::problems {

void to_json(nlohmann::json& j, const BinItem& item) {
    j = nlohmann::json{{"id", item.id}, {"size", item.size}};
}

void from_json(const nlohmann::json& j, BinItem& item) {
    item.id = j.value("id", int64_t{0});
    item.size = j.value("size", int64_t{0});
}

void to_json(nlohmann::json& j, const BinPackingInstance& inst) {
    j = nlohmann::json{
        {"bin_capacity", inst.bin_capacity},
        {"items", inst.items}
    };
}

void from_json(const nlohmann::json& j, BinPackingInstance& inst) {
    inst.bin_capacity = j.value("bin_capacity", int64_t{0});
    if (j.contains("items")) {
        inst.items = j.at("items").get<std::vector<BinItem>>();
    }
}

bool BinPackingProblem::is_valid_instance(const BinPackingInstance& inst, std::string* error_msg) noexcept {
    if (inst.bin_capacity <= 0) {
        if (error_msg) *error_msg = "bin_capacity must be strictly positive.";
        return false;
    }
    if (inst.items.empty()) {
        if (error_msg) *error_msg = "items list cannot be empty.";
        return false;
    }
    for (const auto& itm : inst.items) {
        if (itm.size <= 0 || itm.size > inst.bin_capacity) {
            if (error_msg) *error_msg = "Every item size must satisfy 0 < size <= bin_capacity.";
            return false;
        }
    }
    return true;
}

core::GreedyResult BinPackingProblem::solve_greedy(
    const BinPackingInstance& inst,
    const std::string& strategy)
{
    const auto t0 = std::chrono::steady_clock::now();
    core::GreedyResult res;

    if (!is_valid_instance(inst)) {
        res.feasible = false;
        res.objective_value = 0.0;
        res.solution_description = "Invalid Bin Packing instance.";
        return res;
    }

    auto items = inst.items;
    std::string strat = (strategy.empty() || strategy == "default") ? "first_fit_decreasing" : strategy;
    std::string rule_name = "First Fit Decreasing (FFD)";
    if (strat == "next_fit") {
        rule_name = "Next Fit (NF)";
    } else if (strat == "first_fit") {
        rule_name = "First Fit (FF)";
    } else if (strat == "best_fit_decreasing") {
        rule_name = "Best Fit Decreasing (BFD)";
        std::sort(items.begin(), items.end(), [](const BinItem& a, const BinItem& b) {
            if (a.size != b.size) return a.size > b.size;
            return a.id < b.id;
        });
    } else {
        // first_fit_decreasing
        std::sort(items.begin(), items.end(), [](const BinItem& a, const BinItem& b) {
            if (a.size != b.size) return a.size > b.size;
            return a.id < b.id;
        });
    }

    std::vector<int64_t> bin_rem;
    std::vector<std::vector<int64_t>> bin_contents;
    std::vector<int64_t> placed_ids;

    for (const auto& itm : items) {
        int chosen_bin = -1;
        int64_t best_slack = std::numeric_limits<int64_t>::max();

        if (strat == "next_fit") {
            if (!bin_rem.empty() && bin_rem.back() >= itm.size) {
                chosen_bin = static_cast<int>(bin_rem.size()) - 1;
            }
        } else if (strat == "best_fit_decreasing") {
            for (size_t b = 0; b < bin_rem.size(); ++b) {
                if (bin_rem[b] >= itm.size && (bin_rem[b] - itm.size) < best_slack) {
                    best_slack = bin_rem[b] - itm.size;
                    chosen_bin = static_cast<int>(b);
                }
            }
        } else {
            // first_fit or first_fit_decreasing
            for (size_t b = 0; b < bin_rem.size(); ++b) {
                if (bin_rem[b] >= itm.size) {
                    chosen_bin = static_cast<int>(b);
                    break;
                }
            }
        }

        core::DecisionStep step;
        step.step_index = res.trace.size();
        step.heuristic_rule = rule_name;
        step.state_before = "Open bins: " + std::to_string(bin_rem.size());

        bool opened_new = (chosen_bin < 0);
        if (opened_new) {
            chosen_bin = static_cast<int>(bin_rem.size());
            bin_rem.push_back(inst.bin_capacity - itm.size);
            bin_contents.push_back({itm.id});
        } else {
            bin_rem[static_cast<size_t>(chosen_bin)] -= itm.size;
            bin_contents[static_cast<size_t>(chosen_bin)].push_back(itm.id);
        }
        placed_ids.push_back(itm.id);

        core::CandidateChoice cand;
        cand.identifier = "Item " + std::to_string(itm.id) + " (size=" + std::to_string(itm.size) + ")";
        cand.heuristic_score = static_cast<double>(itm.size);
        cand.feasible = true;
        cand.notes = opened_new
            ? "Opened new Bin " + std::to_string(chosen_bin + 1)
            : "Placed in existing Bin " + std::to_string(chosen_bin + 1) + " (rem=" + std::to_string(bin_rem[static_cast<size_t>(chosen_bin)]) + ")";
        step.candidates_considered.push_back(cand);
        step.action_description = "Placed Item " + std::to_string(itm.id) + " (size=" + std::to_string(itm.size) +
            ") -> Bin " + std::to_string(chosen_bin + 1);
        step.state_after = "Open bins: " + std::to_string(bin_rem.size());
        step.cumulative_objective = static_cast<double>(bin_rem.size());
        res.trace.add_step(step);
    }

    const auto t1 = std::chrono::steady_clock::now();
    res.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    res.metrics.states_evaluated = items.size();

    res.feasible = true;
    res.objective_value = static_cast<double>(bin_rem.size());
    res.items_selected = placed_ids;

    std::ostringstream oss;
    oss << "Used " << bin_rem.size() << " bins (C=" << inst.bin_capacity << "): ";
    for (size_t b = 0; b < bin_contents.size(); ++b) {
        oss << "[";
        for (size_t k = 0; k < bin_contents[b].size(); ++k) {
            oss << bin_contents[b][k] << (k + 1 < bin_contents[b].size() ? "," : "");
        }
        oss << "]" << (b + 1 < bin_contents.size() ? " " : "");
    }
    res.solution_description = oss.str();
    return res;
}

core::OracleResult BinPackingProblem::solve_exact_dp(const BinPackingInstance& inst) {
    const auto t0 = std::chrono::steady_clock::now();
    core::OracleResult res;
    res.confidence = core::OracleConfidence::EXACT;
    res.oracle_method = "Exact Subset DP O(N * 2^N), N <= 16";

    if (!is_valid_instance(inst)) {
        res.optimal_value = std::numeric_limits<double>::infinity();
        res.solution_description = "Invalid Bin Packing instance.";
        return res;
    }

    const size_t N = inst.items.size();
    if (N > 16) {
        res.confidence = core::OracleConfidence::APPROXIMATION;
        res.oracle_method = "First-Fit-Decreasing Approximation (exceeded exact N<=16 cap)";
        auto g = solve_greedy(inst, "first_fit_decreasing");
        res.optimal_value = g.objective_value;
        res.items_selected = g.items_selected;
        res.solution_description = "Item count > 16 exact subset DP cap; FFD approximation.";
        return res;
    }

    struct State {
        int bins{std::numeric_limits<int>::max()};
        int64_t load{0};
        int last_item{-1};
    };

    const uint32_t num_masks = 1U << static_cast<uint32_t>(N);
    std::vector<State> dp(num_masks);
    dp[0] = {1, 0, -1};
    uint64_t states = 0;

    for (uint32_t mask = 0; mask < num_masks; ++mask) {
        if (dp[mask].bins >= std::numeric_limits<int>::max()) continue;
        for (size_t i = 0; i < N; ++i) {
            if (mask & (1U << i)) continue;
            ++states;
            int64_t sz = inst.items[i].size;
            int nb = (dp[mask].load + sz <= inst.bin_capacity) ? dp[mask].bins : (dp[mask].bins + 1);
            int64_t nl = (dp[mask].load + sz <= inst.bin_capacity) ? (dp[mask].load + sz) : sz;

            uint32_t nm = mask | (1U << i);
            if (nb < dp[nm].bins || (nb == dp[nm].bins && nl < dp[nm].load)) {
                dp[nm] = {nb, nl, static_cast<int>(i)};
            }
        }
    }

    const auto t1 = std::chrono::steady_clock::now();
    res.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    res.metrics.states_evaluated = states;

    const uint32_t full_mask = num_masks - 1U;
    std::vector<int64_t> order_ids;
    uint32_t cur = full_mask;
    while (cur != 0U) {
        int idx = dp[cur].last_item;
        if (idx < 0) break;
        order_ids.push_back(inst.items[static_cast<size_t>(idx)].id);
        cur &= ~(1U << static_cast<uint32_t>(idx));
    }
    std::reverse(order_ids.begin(), order_ids.end());

    res.optimal_value = static_cast<double>(dp[full_mask].bins);
    res.items_selected = order_ids;
    res.solution_description = "Exact subset DP minimum bins: " + std::to_string(dp[full_mask].bins);
    return res;
}

core::OracleResult BinPackingProblem::solve_exact_exhaustive(const BinPackingInstance& inst) {
    const auto t0 = std::chrono::steady_clock::now();
    if (!is_valid_instance(inst) || inst.items.size() > 10) {
        return solve_exact_dp(inst);
    }

    core::OracleResult res;
    res.confidence = core::OracleConfidence::EXACT;
    res.oracle_method = "Exhaustive Backtracking Partition Search";

    const size_t N = inst.items.size();
    int best_bins = static_cast<int>(N);
    std::vector<int64_t> bin_loads;
    uint64_t states = 0;

    auto dfs = [&](auto& self, size_t idx) -> void {
        ++states;
        if (static_cast<int>(bin_loads.size()) >= best_bins) return;
        if (idx == N) {
            best_bins = static_cast<int>(bin_loads.size());
            return;
        }
        int64_t sz = inst.items[idx].size;
        for (size_t b = 0; b < bin_loads.size(); ++b) {
            if (bin_loads[b] + sz <= inst.bin_capacity) {
                bin_loads[b] += sz;
                self(self, idx + 1);
                bin_loads[b] -= sz;
            }
        }
        bin_loads.push_back(sz);
        self(self, idx + 1);
        bin_loads.pop_back();
    };
    dfs(dfs, 0);

    const auto t1 = std::chrono::steady_clock::now();
    res.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    res.metrics.states_evaluated = states;
    res.optimal_value = static_cast<double>(best_bins);
    for (const auto& it : inst.items) res.items_selected.push_back(it.id);
    res.solution_description = "Exhaustive partition minimum bins: " + std::to_string(best_bins);
    return res;
}

} // namespace greedybreaker::problems
