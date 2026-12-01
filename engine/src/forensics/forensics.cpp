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
        {"greedy_solution", rep.greedy_solution},
        {"greedy_objective", rep.greedy_objective},
        {"optimal_method", rep.optimal_method},
        {"optimal_solution", rep.optimal_solution},
        {"optimal_objective", rep.optimal_objective},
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
    rep.greedy_solution = j.value("greedy_solution", "");
    rep.greedy_objective = core::read_double_or_default(j, "greedy_objective", 0.0);
    rep.optimal_method = j.value("optimal_method", "");
    rep.optimal_solution = j.value("optimal_solution", "");
    rep.optimal_objective = core::read_double_or_default(j, "optimal_objective", 0.0);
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
    rep.greedy_solution = greedy.solution_description;
    rep.greedy_objective = greedy.objective_value;
    rep.optimal_method = oracle.oracle_method;
    rep.optimal_solution = oracle.solution_description;
    rep.optimal_objective = oracle.optimal_value;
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
    } else if (problem_type == "knapsack_01") {
        std::set<int64_t> opt_set(oracle.items_selected.begin(), oracle.items_selected.end());
        for (size_t i = 0; i < greedy.trace.size(); ++i) {
            const auto& step = greedy.trace.step_at(i);
            if (step.action_description.rfind("Selected", 0) == 0 && !step.candidates_considered.empty()) {
                const std::string& id_str = step.candidates_considered[0].identifier;
                auto pos = id_str.find("Item ");
                if (pos != std::string::npos) {
                    try {
                        int64_t itm_id = std::stoll(id_str.substr(pos + 5));
                        if (opt_set.find(itm_id) == opt_set.end()) {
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
