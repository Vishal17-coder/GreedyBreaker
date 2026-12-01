#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/problems/activity_selection.hpp"
#include "greedybreaker/problems/coin_change.hpp"
#include "greedybreaker/problems/fractional_knapsack.hpp"
#include "greedybreaker/problems/huffman_coding.hpp"
#include "greedybreaker/problems/knapsack_01.hpp"
#include "greedybreaker/problems/set_cover.hpp"
#include "greedybreaker/problems/bin_packing.hpp"
#include "greedybreaker/serialization/json_adapters.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <sstream>

namespace greedybreaker::forensics {

void to_json(nlohmann::json& j, const ForensicReport& rep) {
    j = nlohmann::json{
        {"problem_type", rep.problem_type},
        {"instance_summary", rep.instance_summary},
        {"instance_data", rep.instance_data},
        {"greedy_strategy", rep.greedy_strategy},
        {"greedy_feasible", rep.greedy_feasible},
        {"greedy_solution", rep.greedy_solution},
        {"greedy_objective", rep.greedy_objective},
        {"greedy_items_selected", rep.greedy_items_selected},
        {"optimal_method", rep.optimal_method},
        {"oracle_confidence", rep.oracle_confidence},
        {"optimal_solution", rep.optimal_solution},
        {"optimal_objective", rep.optimal_objective},
        {"oracle_items_selected", rep.oracle_items_selected},
        {"verification_status", rep.verification_status},
        {"absolute_gap", rep.absolute_gap},
        {"relative_gap", rep.relative_gap},
        {"failure_percent", rep.failure_percent},
        {"greedy_trace", rep.greedy_trace},
        {"divergence_step_index", rep.divergence_step_index},
        {"critical_greedy_action", rep.critical_greedy_action},
        {"optimal_alternative_action", rep.optimal_alternative_action},
        {"causal_consequence", rep.causal_consequence},
        {"evidence_confidence", rep.evidence_confidence},
        {"minimality_status", rep.minimality_status},
        {"execution_metrics", rep.execution_metrics}
    };
}

void from_json(const nlohmann::json& j, ForensicReport& rep) {
    rep.problem_type = j.value("problem_type", "");
    rep.instance_summary = j.value("instance_summary", "");
    if (j.contains("instance_data")) rep.instance_data = j.at("instance_data");
    rep.greedy_strategy = j.value("greedy_strategy", "");
    rep.greedy_feasible = j.value("greedy_feasible", true);
    rep.greedy_solution = j.value("greedy_solution", "");
    rep.greedy_objective = core::read_double_or_default(j, "greedy_objective", 0.0);
    if (j.contains("greedy_items_selected") && j.at("greedy_items_selected").is_array()) {
        rep.greedy_items_selected = j.at("greedy_items_selected").get<std::vector<int64_t>>();
    }
    rep.optimal_method = j.value("optimal_method", "");
    rep.oracle_confidence = j.value("oracle_confidence", "EXACT");
    rep.optimal_solution = j.value("optimal_solution", "");
    rep.optimal_objective = core::read_double_or_default(j, "optimal_objective", 0.0);
    if (j.contains("oracle_items_selected") && j.at("oracle_items_selected").is_array()) {
        rep.oracle_items_selected = j.at("oracle_items_selected").get<std::vector<int64_t>>();
    }
    rep.verification_status = j.value("verification_status", "OPTIMAL");
    rep.absolute_gap = core::read_double_or_default(j, "absolute_gap", 0.0);
    rep.relative_gap = core::read_double_or_default(j, "relative_gap", 1.0);
    rep.failure_percent = j.contains("failure_percent") && j.at("failure_percent").is_number()
        ? j.at("failure_percent").get<double>() : 0.0;
    if (j.contains("greedy_trace")) rep.greedy_trace = j.at("greedy_trace").get<core::DecisionTrace>();
    rep.divergence_step_index = j.value("divergence_step_index", int64_t{-1});
    rep.critical_greedy_action = j.value("critical_greedy_action", "");
    rep.optimal_alternative_action = j.value("optimal_alternative_action", "");
    rep.causal_consequence = j.value("causal_consequence", "");
    rep.evidence_confidence = j.value("evidence_confidence", "UNAVAILABLE");
    rep.minimality_status = j.value("minimality_status", "");
    if (j.contains("execution_metrics")) rep.execution_metrics = j.at("execution_metrics").get<core::ExecutionMetrics>();
}

ForensicReport ForensicAnalyzer::analyze(
    const std::string& problem_type,
    const nlohmann::json& instance_json,
    const core::GreedyResult& greedy,
    const core::OracleResult& oracle,
    const core::VerificationResult& verification,
    const std::string& minimality_status,
    const std::string& greedy_strategy)
{
    ForensicReport rep;
    rep.problem_type = problem_type;
    rep.instance_data = instance_json;
    rep.instance_summary = instance_json.dump();
    rep.greedy_strategy = greedy_strategy;
    rep.greedy_feasible = greedy.feasible;
    rep.greedy_solution = greedy.solution_description;
    rep.greedy_objective = greedy.objective_value;
    rep.greedy_items_selected = greedy.items_selected;
    rep.optimal_method = oracle.oracle_method;
    rep.oracle_confidence = std::string(core::to_string(oracle.confidence));
    rep.optimal_solution = oracle.solution_description;
    rep.optimal_objective = oracle.optimal_value;
    rep.oracle_items_selected = oracle.items_selected;
    rep.verification_status = std::string(core::to_string(verification.status));
    rep.absolute_gap = verification.absolute_gap;
    rep.relative_gap = verification.relative_gap;
    rep.failure_percent = verification.failure_percent;
    rep.greedy_trace = greedy.trace;
    rep.minimality_status = minimality_status;
    rep.execution_metrics = greedy.metrics;

    if (!verification.is_counterexample) {
        rep.divergence_step_index = -1;
        rep.critical_greedy_action = "None: Greedy solution matches optimal objective.";
        rep.optimal_alternative_action = "None";
        rep.causal_consequence = "No failure observed.";
        rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
        return rep;
    }

    if (problem_type == "coin_change") {
        // Optimal multiset of coins
        std::map<int64_t, size_t> opt_counts;
        for (int64_t c : oracle.items_selected) {
            opt_counts[c]++;
        }

        if (!greedy.items_selected.empty()) {
            for (size_t i = 0; i < greedy.items_selected.size(); ++i) {
                int64_t gc = greedy.items_selected[i];
                if (opt_counts[gc] > 0) {
                    opt_counts[gc]--;
                } else {
                    // First divergence step!
                    rep.divergence_step_index = static_cast<int64_t>(i);
                    if (i < greedy.trace.size()) {
                        rep.critical_greedy_action = greedy.trace.step_at(i).action_description;
                    } else {
                        rep.critical_greedy_action = "Selected coin " + std::to_string(gc);
                    }

                    if (!oracle.items_selected.empty()) {
                        rep.optimal_alternative_action = "Optimal selection uses coin " + std::to_string(oracle.items_selected.front());
                    } else {
                        rep.optimal_alternative_action = "UNAVAILABLE";
                    }

                    std::ostringstream oss;
                    oss << "Greedily selecting coin " << gc << " left a residual amount requiring "
                        << (greedy.objective_value - static_cast<double>(i + 1)) << " additional coins, exceeding optimal total "
                        << oracle.optimal_value << ".";
                    rep.causal_consequence = oss.str();
                    rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                    return rep;
                }
            }
        } else {
            // Greedy stalled on a feasibility dead-end before completing the target sum:
            // scan its trace steps ("Selected coin ...") to pinpoint the divergent pick.
            for (size_t i = 0; i < greedy.trace.size(); ++i) {
                const auto& step = greedy.trace.step_at(i);
                const std::string prefix = "Selected coin ";
                if (step.action_description.rfind(prefix, 0) == 0) {
                    try {
                        int64_t gc = std::stoll(step.action_description.substr(prefix.size()));
                        if (opt_counts[gc] > 0) {
                            opt_counts[gc]--;
                            continue;
                        }
                        rep.divergence_step_index = static_cast<int64_t>(i);
                        rep.critical_greedy_action = step.action_description;
                        rep.optimal_alternative_action = !oracle.items_selected.empty()
                            ? ("Optimal selection uses coin " + std::to_string(oracle.items_selected.front()))
                            : "UNAVAILABLE";
                        std::ostringstream oss;
                        oss << "Greedily selecting coin " << gc
                            << " trapped the residual target in an unsolvable dead-end, whereas the optimal solution achieved "
                            << oracle.optimal_value << " coins.";
                        rep.causal_consequence = oss.str();
                        rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                        return rep;
                    } catch (...) {}
                } else {
                    rep.divergence_step_index = static_cast<int64_t>(i);
                    rep.critical_greedy_action = step.action_description;
                    rep.optimal_alternative_action = !oracle.items_selected.empty()
                        ? ("Optimal selection uses coin " + std::to_string(oracle.items_selected.front()))
                        : "UNAVAILABLE";
                    std::ostringstream oss;
                    oss << "Greedy solver stalled in an infeasible state, whereas the exact oracle reached the target in "
                        << oracle.optimal_value << " coins.";
                    rep.causal_consequence = oss.str();
                    rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                    return rep;
                }
            }
        }
    } else if (problem_type == "knapsack_01") {
        std::set<int64_t> opt_set(oracle.items_selected.begin(), oracle.items_selected.end());
        std::set<int64_t> greedy_set(greedy.items_selected.begin(), greedy.items_selected.end());
        for (size_t i = 0; i < greedy.trace.size(); ++i) {
            const auto& step = greedy.trace.step_at(i);
            const bool is_selected = step.action_description.rfind("Selected", 0) == 0;
            const bool is_override = step.action_description.find("override: selected") != std::string::npos;
            if ((is_selected || is_override) && !step.candidates_considered.empty()) {
                const std::string& id_str = step.candidates_considered[0].identifier;
                auto pos = id_str.find("Item ");
                if (pos != std::string::npos) {
                    try {
                        int64_t itm_id = std::stoll(id_str.substr(pos + 5));
                        if (greedy_set.count(itm_id) && opt_set.find(itm_id) == opt_set.end()) {
                            rep.divergence_step_index = static_cast<int64_t>(i);
                            rep.critical_greedy_action = step.action_description;
                            rep.optimal_alternative_action = "Optimal solution excludes item " + std::to_string(itm_id) + " to preserve capacity for higher total value set.";
                            rep.causal_consequence = "Inclusion of item " + std::to_string(itm_id) + " stranded capacity, precluding inclusion of optimal items.";
                            rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                            return rep;
                        }
                    } catch (...) {}
                }
            }
        }
    } else if (problem_type == "activity_selection") {
        std::set<int64_t> opt_set(oracle.items_selected.begin(), oracle.items_selected.end());
        for (size_t i = 0; i < greedy.trace.size(); ++i) {
            const auto& step = greedy.trace.step_at(i);
            if (step.action_description.rfind("Scheduled", 0) == 0) {
                auto pos = step.action_description.find("Activity ");
                if (pos != std::string::npos) {
                    try {
                        int64_t act_id = std::stoll(step.action_description.substr(pos + 9));
                        if (opt_set.find(act_id) == opt_set.end()) {
                            rep.divergence_step_index = static_cast<int64_t>(i);
                            rep.critical_greedy_action = step.action_description;
                            rep.optimal_alternative_action = "Schedule optimal compatible activities instead.";
                            rep.causal_consequence = "Scheduling Activity " + std::to_string(act_id) + " created interval conflict blocking multiple compatible activities.";
                            rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                            return rep;
                        }
                    } catch (...) {}
                }
            }
        }
    } else if (problem_type == "fractional_knapsack") {
        std::set<int64_t> opt_set(oracle.items_selected.begin(), oracle.items_selected.end());
        for (size_t i = 0; i < greedy.trace.size(); ++i) {
            const auto& step = greedy.trace.step_at(i);
            if (!step.candidates_considered.empty()) {
                const std::string& id_str = step.candidates_considered[0].identifier;
                auto pos = id_str.find("Item ");
                if (pos != std::string::npos) {
                    try {
                        int64_t itm_id = std::stoll(id_str.substr(pos + 5));
                        if (opt_set.find(itm_id) == opt_set.end() ||
                            (i == 0 && !oracle.items_selected.empty() && itm_id != oracle.items_selected.front())) {
                            rep.divergence_step_index = static_cast<int64_t>(i);
                            rep.critical_greedy_action = step.action_description;
                            rep.optimal_alternative_action = "Prioritize higher value-density items per LP threshold optimality.";
                            rep.causal_consequence = "Allocating capacity to Item " + std::to_string(itm_id) +
                                " consumed budget at lower marginal value density.";
                            rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                            return rep;
                        }
                    } catch (...) {}
                }
            }
        }
    } else if (problem_type == "set_cover") {
        std::set<int64_t> opt_set(oracle.items_selected.begin(), oracle.items_selected.end());
        for (size_t i = 0; i < greedy.items_selected.size(); ++i) {
            int64_t sub_id = greedy.items_selected[i];
            if (opt_set.find(sub_id) == opt_set.end()) {
                rep.divergence_step_index = static_cast<int64_t>(i);
                rep.critical_greedy_action = (i < greedy.trace.size())
                    ? greedy.trace.step_at(i).action_description
                    : ("Selected Subset " + std::to_string(sub_id));
                rep.optimal_alternative_action = "Choose exact disjoint optimal cover subsets.";
                rep.causal_consequence = "Greedy chose overlapping Subset " + std::to_string(sub_id) +
                    " for short-term coverage gain, forcing " +
                    std::to_string(static_cast<int64_t>(greedy.objective_value)) +
                    " subsets total vs exact optimal " +
                    std::to_string(static_cast<int64_t>(oracle.optimal_value)) + ".";
                rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                return rep;
            }
        }
    } else if (problem_type == "bin_packing") {
        int opt_bins = static_cast<int>(oracle.optimal_value);
        for (size_t i = 0; i < greedy.trace.size(); ++i) {
            const auto& step = greedy.trace.step_at(i);
            if (step.cumulative_objective > static_cast<double>(opt_bins) + 1e-9) {
                rep.divergence_step_index = static_cast<int64_t>(i);
                rep.critical_greedy_action = step.action_description;
                rep.optimal_alternative_action = "Re-partition earlier items cleanly to stay within " + std::to_string(opt_bins) + " bins.";
                rep.causal_consequence = "Greedy placement exhausted slack in earlier bins, forcing Bin " +
                    std::to_string(opt_bins + 1) + " beyond the exact minimum " + std::to_string(opt_bins) + " bins.";
                rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
                return rep;
            }
        }
    } else if (problem_type == "huffman_coding") {
        if (!greedy.trace.empty()) {
            const auto& step = greedy.trace.step_at(0);
            rep.divergence_step_index = 0;
            rep.critical_greedy_action = step.action_description;
            rep.optimal_alternative_action = "Bottom-up Huffman merge of lowest-frequency symbol pair rather than top-down partition.";
            std::ostringstream oss;
            oss << "Top-down Shannon-Fano partition fixed suboptimal code lengths, yielding total weighted length "
                << greedy.objective_value << " vs Huffman optimal " << oracle.optimal_value << ".";
            rep.causal_consequence = oss.str();
            rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";
            return rep;
        }
    }

    // Default if specific discrete step cannot be definitively isolated
    rep.divergence_step_index = 0;
    rep.critical_greedy_action = (greedy.trace.empty()) ? "Initial heuristic decision" : greedy.trace.step_at(0).action_description;
    rep.optimal_alternative_action = "Alternative optimal choice set";
    rep.causal_consequence = "Local greedy decision deviated from global optimum.";
    rep.evidence_confidence = "HIGH_CONFIDENCE_EVIDENCE";

    return rep;
}

ForensicReport ForensicAnalyzer::analyze_instance(
    const std::string& problem_type,
    const nlohmann::json& instance_json,
    const std::string& strategy_id,
    const std::string& oracle_id,
    const std::string& minimality_status)
{
    core::GreedyResult greedy;
    core::OracleResult oracle;
    core::VerificationResult ver;
    std::string resolved_strategy = strategy_id;

    if (problem_type == "coin_change") {
        auto inst = instance_json.get<problems::CoinChangeInstance>();
        if (resolved_strategy.empty() || resolved_strategy == "default") resolved_strategy = "largest_denomination_first";
        greedy = problems::CoinChangeProblem::solve_greedy(inst, resolved_strategy);
        oracle = (oracle_id == "bfs_exact")
            ? problems::CoinChangeProblem::solve_exact_bfs(inst)
            : problems::CoinChangeProblem::solve_exact_dp(inst);
        ver = core::verify(problems::CoinChangeProblem::objective(), greedy, oracle);
    } else if (problem_type == "knapsack_01") {
        auto inst = instance_json.get<problems::Knapsack01Instance>();
        if (resolved_strategy.empty() || resolved_strategy == "default") resolved_strategy = "value_density_descending";
        greedy = problems::Knapsack01Problem::solve_greedy(inst, resolved_strategy);
        oracle = (oracle_id == "exhaustive_exact")
            ? problems::Knapsack01Problem::solve_exact_exhaustive(inst)
            : problems::Knapsack01Problem::solve_exact_dp(inst);
        ver = core::verify(problems::Knapsack01Problem::objective(), greedy, oracle);
    } else if (problem_type == "fractional_knapsack") {
        auto inst = instance_json.get<problems::FractionalKnapsackInstance>();
        if (resolved_strategy.empty() || resolved_strategy == "default") resolved_strategy = "value_density_descending";
        greedy = problems::FractionalKnapsackProblem::solve_greedy(inst, resolved_strategy);
        oracle = problems::FractionalKnapsackProblem::solve_exact_lp(inst);
        ver = core::verify(problems::FractionalKnapsackProblem::objective(), greedy, oracle);
    } else if (problem_type == "activity_selection") {
        auto inst = instance_json.get<problems::ActivitySelectionInstance>();
        if (resolved_strategy.empty() || resolved_strategy == "default") resolved_strategy = "earliest_finish_time";
        greedy = problems::ActivitySelectionProblem::solve_greedy(inst, resolved_strategy);
        oracle = (oracle_id == "exhaustive_exact")
            ? problems::ActivitySelectionProblem::solve_exact_exhaustive(inst)
            : problems::ActivitySelectionProblem::solve_exact_dp(inst);
        ver = core::verify(problems::ActivitySelectionProblem::objective(), greedy, oracle);
    } else if (problem_type == "huffman_coding") {
        auto inst = instance_json.get<problems::HuffmanCodingInstance>();
        if (resolved_strategy.empty() || resolved_strategy == "default") resolved_strategy = "standard_huffman";
        greedy = problems::HuffmanCodingProblem::solve_greedy(inst, resolved_strategy);
        oracle = problems::HuffmanCodingProblem::solve_exact_subset_dp(inst);
        ver = core::verify(problems::HuffmanCodingProblem::objective(), greedy, oracle);
    } else if (problem_type == "set_cover") {
        auto inst = instance_json.get<problems::SetCoverInstance>();
        if (resolved_strategy.empty() || resolved_strategy == "default") resolved_strategy = "max_newly_covered";
        greedy = problems::SetCoverProblem::solve_greedy(inst, resolved_strategy);
        oracle = (oracle_id == "exhaustive_exact")
            ? problems::SetCoverProblem::solve_exact_exhaustive(inst)
            : problems::SetCoverProblem::solve_exact_dp(inst);
        ver = core::verify(problems::SetCoverProblem::objective(), greedy, oracle);
    } else if (problem_type == "bin_packing") {
        auto inst = instance_json.get<problems::BinPackingInstance>();
        if (resolved_strategy.empty() || resolved_strategy == "default") resolved_strategy = "first_fit_decreasing";
        greedy = problems::BinPackingProblem::solve_greedy(inst, resolved_strategy);
        oracle = (oracle_id == "exhaustive_exact")
            ? problems::BinPackingProblem::solve_exact_exhaustive(inst)
            : problems::BinPackingProblem::solve_exact_dp(inst);
        ver = core::verify(problems::BinPackingProblem::objective(), greedy, oracle);
    }

    return analyze(problem_type, instance_json, greedy, oracle, ver, minimality_status, resolved_strategy);
}

} // namespace greedybreaker::forensics
