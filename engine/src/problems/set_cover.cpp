#include "greedybreaker/problems/set_cover.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <sstream>
#include <vector>

namespace greedybreaker::problems {

void to_json(nlohmann::json& j, const SetCoverSubset& s) {
    j = nlohmann::json{{"id", s.id}, {"elements", s.elements}};
}

void from_json(const nlohmann::json& j, SetCoverSubset& s) {
    s.id = j.value("id", int64_t{0});
    if (j.contains("elements")) {
        s.elements = j.at("elements").get<std::vector<int64_t>>();
    }
}

void to_json(nlohmann::json& j, const SetCoverInstance& inst) {
    j = nlohmann::json{
        {"universe_size", inst.universe_size},
        {"subsets", inst.subsets}
    };
}

void from_json(const nlohmann::json& j, SetCoverInstance& inst) {
    inst.universe_size = j.value("universe_size", int64_t{0});
    if (j.contains("subsets")) {
        inst.subsets = j.at("subsets").get<std::vector<SetCoverSubset>>();
    }
}

bool SetCoverProblem::is_valid_instance(const SetCoverInstance& inst, std::string* error_msg) noexcept {
    if (inst.universe_size <= 0 || inst.universe_size > 64) {
        if (error_msg) *error_msg = "universe_size must be in [1, 64].";
        return false;
    }
    if (inst.subsets.empty()) {
        if (error_msg) *error_msg = "subsets list cannot be empty.";
        return false;
    }
    for (const auto& sub : inst.subsets) {
        for (int64_t el : sub.elements) {
            if (el < 0 || el >= inst.universe_size) {
                if (error_msg) *error_msg = "All subset elements must lie in [0, universe_size - 1].";
                return false;
            }
        }
    }
    return true;
}

core::GreedyResult SetCoverProblem::solve_greedy(
    const SetCoverInstance& inst,
    const std::string& strategy)
{
    const auto t0 = std::chrono::steady_clock::now();
    core::GreedyResult res;
    (void)strategy;

    if (!is_valid_instance(inst)) {
        res.feasible = false;
        res.objective_value = 0.0;
        res.solution_description = "Invalid Set Cover instance.";
        return res;
    }

    auto subsets = inst.subsets;
    std::sort(subsets.begin(), subsets.end(), [](const SetCoverSubset& a, const SetCoverSubset& b) {
        return a.id < b.id;
    });

    std::vector<uint8_t> covered(static_cast<size_t>(inst.universe_size), 0);
    std::vector<uint8_t> used(subsets.size(), 0);
    int64_t uncovered_count = inst.universe_size;
    std::vector<int64_t> selected_ids;
    uint64_t evals = 0;

    while (uncovered_count > 0) {
        int best_idx = -1;
        int64_t best_gain = 0;

        for (size_t i = 0; i < subsets.size(); ++i) {
            if (used[i]) continue;
            ++evals;
            int64_t gain = 0;
            // Deduplicate per subset with temporary tracking via sorted unique check or small loop
            std::vector<int64_t> uniq = subsets[i].elements;
            std::sort(uniq.begin(), uniq.end());
            uniq.erase(std::unique(uniq.begin(), uniq.end()), uniq.end());
            for (int64_t el : uniq) {
                if (!covered[static_cast<size_t>(el)]) ++gain;
            }
            if (gain > best_gain) {
                best_gain = gain;
                best_idx = static_cast<int>(i);
            }
        }

        core::DecisionStep step;
        step.step_index = res.trace.size();
        step.heuristic_rule = "Max newly covered elements";
        step.state_before = "Uncovered elements: " + std::to_string(uncovered_count);

        if (best_idx < 0 || best_gain == 0) {
            step.action_description = "No subset covers remaining elements (infeasible)";
            step.state_after = "Uncovered elements: " + std::to_string(uncovered_count);
            step.cumulative_objective = static_cast<double>(selected_ids.size());
            res.trace.add_step(step);
            break;
        }

        used[static_cast<size_t>(best_idx)] = 1;
        const auto& chosen = subsets[static_cast<size_t>(best_idx)];
        selected_ids.push_back(chosen.id);

        for (int64_t el : chosen.elements) {
            if (!covered[static_cast<size_t>(el)]) {
                covered[static_cast<size_t>(el)] = 1;
                --uncovered_count;
            }
        }

        core::CandidateChoice cand;
        cand.identifier = "Subset " + std::to_string(chosen.id);
        cand.heuristic_score = static_cast<double>(best_gain);
        cand.feasible = true;
        cand.notes = "Newly covered " + std::to_string(best_gain) + " elements";
        step.candidates_considered.push_back(cand);
        step.action_description = "Selected Subset " + std::to_string(chosen.id) + " (+" + std::to_string(best_gain) + " covered)";
        step.state_after = "Uncovered elements: " + std::to_string(uncovered_count);
        step.cumulative_objective = static_cast<double>(selected_ids.size());
        res.trace.add_step(step);
    }

    const auto t1 = std::chrono::steady_clock::now();
    res.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    res.metrics.states_evaluated = evals;

    if (uncovered_count == 0) {
        res.feasible = true;
        res.objective_value = static_cast<double>(selected_ids.size());
        res.items_selected = selected_ids;
        std::ostringstream oss;
        oss << "Covered universe with " << selected_ids.size() << " subsets: [";
        for (size_t i = 0; i < selected_ids.size(); ++i) {
            oss << selected_ids[i] << (i + 1 < selected_ids.size() ? ", " : "");
        }
        oss << "]";
        res.solution_description = oss.str();
    } else {
        res.feasible = false;
        res.objective_value = std::numeric_limits<double>::infinity();
        res.solution_description = "Greedy failed to cover all universe elements.";
    }
    return res;
}

core::OracleResult SetCoverProblem::solve_exact_dp(const SetCoverInstance& inst) {
    const auto t0 = std::chrono::steady_clock::now();
    core::OracleResult res;
    res.confidence = core::OracleConfidence::EXACT;
    res.oracle_method = "Universe Bitmask Shortest-Path BFS (O(M * 2^U), U <= 20)";

    if (!is_valid_instance(inst)) {
        res.optimal_value = std::numeric_limits<double>::infinity();
        res.solution_description = "Invalid Set Cover instance.";
        return res;
    }

    if (inst.universe_size > 20) {
        res.confidence = core::OracleConfidence::APPROXIMATION;
        res.oracle_method = "Greedy fallback (universe_size > 20 exact bitmask cap)";
        auto g = solve_greedy(inst, "max_newly_covered");
        res.optimal_value = g.feasible ? g.objective_value : std::numeric_limits<double>::infinity();
        res.items_selected = g.items_selected;
        res.solution_description = "Universe exceeded U<=20 exact cap; approximation fallback.";
        return res;
    }

    const uint32_t U = static_cast<uint32_t>(inst.universe_size);
    const uint32_t full_mask = (1U << U) - 1U;
    std::vector<uint32_t> smasks(inst.subsets.size(), 0);
    uint32_t union_all = 0;
    for (size_t i = 0; i < inst.subsets.size(); ++i) {
        uint32_t m = 0;
        for (int64_t el : inst.subsets[i].elements) {
            m |= (1U << static_cast<uint32_t>(el));
        }
        smasks[i] = m;
        union_all |= m;
    }

    if (union_all != full_mask) {
        const auto t1 = std::chrono::steady_clock::now();
        res.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
        res.optimal_value = std::numeric_limits<double>::infinity();
        res.solution_description = "No exact subset cover exists (union does not cover universe).";
        return res;
    }

    const uint32_t num_states = 1U << U;
    std::vector<int16_t> dist(num_states, -1);
    std::vector<uint32_t> parent_mask(num_states, 0);
    std::vector<int> parent_sub_idx(num_states, -1);
    std::vector<uint32_t> q;
    q.reserve(std::min<uint32_t>(num_states, 4096U));

    dist[0] = 0;
    q.push_back(0U);
    uint64_t states = 1;

    for (size_t head = 0; head < q.size(); ++head) {
        uint32_t mask = q[head];
        if (mask == full_mask) break;
        int16_t next_d = static_cast<int16_t>(dist[mask] + 1);
        for (size_t j = 0; j < smasks.size(); ++j) {
            uint32_t nm = mask | smasks[j];
            if (nm == mask) continue;
            if (dist[nm] == -1) {
                ++states;
                dist[nm] = next_d;
                parent_mask[nm] = mask;
                parent_sub_idx[nm] = static_cast<int>(j);
                q.push_back(nm);
            }
        }
    }

    const auto t1 = std::chrono::steady_clock::now();
    res.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    res.metrics.states_evaluated = states;

    if (dist[full_mask] == -1) {
        res.optimal_value = std::numeric_limits<double>::infinity();
        res.solution_description = "No exact subset cover exists.";
        return res;
    }

    std::vector<int64_t> selected;
    uint32_t cur = full_mask;
    while (cur != 0U) {
        int sidx = parent_sub_idx[cur];
        if (sidx < 0) break;
        selected.push_back(inst.subsets[static_cast<size_t>(sidx)].id);
        cur = parent_mask[cur];
    }
    std::reverse(selected.begin(), selected.end());
    res.optimal_value = static_cast<double>(selected.size());
    res.items_selected = selected;

    std::ostringstream oss;
    oss << "Exact optimal cover uses " << selected.size() << " subsets: [";
    for (size_t i = 0; i < selected.size(); ++i) {
        oss << selected[i] << (i + 1 < selected.size() ? ", " : "");
    }
    oss << "]";
    res.solution_description = oss.str();
    return res;
}

core::OracleResult SetCoverProblem::solve_exact_exhaustive(const SetCoverInstance& inst) {
    const auto t0 = std::chrono::steady_clock::now();
    if (!is_valid_instance(inst) || inst.universe_size > 20 || inst.subsets.size() > 22) {
        return solve_exact_dp(inst);
    }

    core::OracleResult res;
    res.confidence = core::OracleConfidence::EXACT;
    res.oracle_method = "Exhaustive 2^M Subset Enumeration";

    const size_t M = inst.subsets.size();
    const uint32_t full_mask = (1U << static_cast<uint32_t>(inst.universe_size)) - 1U;
    std::vector<uint32_t> smasks(M, 0);
    for (size_t i = 0; i < M; ++i) {
        for (int64_t el : inst.subsets[i].elements) {
            smasks[i] |= (1U << static_cast<uint32_t>(el));
        }
    }

    int best_count = std::numeric_limits<int>::max();
    uint64_t best_pick = 0;
    const uint64_t total = 1ULL << M;
    for (uint64_t mask = 1; mask < total; ++mask) {
        int pop = 0;
        uint32_t covered = 0;
        for (size_t i = 0; i < M; ++i) {
            if (mask & (1ULL << i)) {
                covered |= smasks[i];
                ++pop;
            }
        }
        if (covered == full_mask && pop < best_count) {
            best_count = pop;
            best_pick = mask;
        }
    }

    const auto t1 = std::chrono::steady_clock::now();
    res.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    res.metrics.states_evaluated = total;

    if (best_count == std::numeric_limits<int>::max()) {
        res.optimal_value = std::numeric_limits<double>::infinity();
        res.solution_description = "No subset cover exists.";
        return res;
    }

    res.optimal_value = static_cast<double>(best_count);
    for (size_t i = 0; i < M; ++i) {
        if (best_pick & (1ULL << i)) {
            res.items_selected.push_back(inst.subsets[i].id);
        }
    }
    res.solution_description = "Exhaustive exact minimum cover size: " + std::to_string(best_count);
    return res;
}

} // namespace greedybreaker::problems
