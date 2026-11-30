#include "greedybreaker/cli/command_router.hpp"
#include "greedybreaker/certifiers/certifiers.hpp"
#include "greedybreaker/labs/labs.hpp"
#include "greedybreaker/core/error.hpp"
#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/minimization/minimizer.hpp"
#include "greedybreaker/search/search_config.hpp"
#include "greedybreaker/search/search_engine.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace greedybreaker::cli {

namespace {

CommandResponse make_config_error(const std::string& command, const std::string& message) {
    nlohmann::json err{
        {"schema_version", "2.0"},
        {"status", "ERROR"},
        {"error_code", "INVALID_CONFIGURATION"},
        {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
        {"error", message}
    };
    if (!command.empty()) {
        err["command"] = command;
    }
    return {1, err};
}

std::optional<CommandResponse> parse_int64_array(
    const nlohmann::json& req_json,
    const std::string& field,
    const std::string& command,
    std::vector<int64_t>& out)
{
    if (!req_json.contains(field) || !req_json[field].is_array()) {
        return make_config_error(command, "Field '" + field + "' integer array is required");
    }
    for (const auto& item : req_json[field]) {
        if (!item.is_number_integer()) {
            return make_config_error(command, "All '" + field + "' values must be integers");
        }
        out.push_back(item.get<int64_t>());
    }
    return std::nullopt;
}

} // namespace

CommandResponse dispatch_command(const nlohmann::json& req_json) {
    if (!req_json.is_object()) {
        return {
            1,
            {
                {"schema_version", "2.0"},
                {"status", "ERROR"},
                {"error_code", "INVALID_REQUEST"},
                {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                {"error", "Top-level JSON request must be an object"}
            }
        };
    }

    if (req_json.contains("schema_version") && !req_json["schema_version"].is_null()) {
        std::string sv = req_json["schema_version"].is_string()
            ? req_json["schema_version"].get<std::string>()
            : "";
        if (!sv.empty() && sv != "2.0" && sv != "1.0") {
            return {
                1,
                {
                    {"schema_version", "2.0"},
                    {"status", "ERROR"},
                    {"error_code", "UNSUPPORTED_SCHEMA_VERSION"},
                    {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                    {"error", "Unsupported schema_version: " + sv}
                }
            };
        }
    }

    std::string command = "search";
    if (req_json.contains("command") && !req_json["command"].is_null()) {
        if (!req_json["command"].is_string()) {
            return {
                1,
                {
                    {"schema_version", "2.0"},
                    {"status", "ERROR"},
                    {"error_code", "INVALID_COMMAND"},
                    {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                    {"error", "Field 'command' must be a string"}
                }
            };
        }
        command = req_json["command"].get<std::string>();
    }

    if (command == "search") {
        search::SearchConfig config = req_json.get<search::SearchConfig>();
        search::SearchResult search_res = search::SearchEngine::run(config);

        nlohmann::json final_output;
        final_output["schema_version"] = "2.0";
        final_output["command"] = "search";
        final_output["search_result"] = search_res;

        if (search_res.has_counterexample) {
            auto min_res = minimization::CounterexampleMinimizer::minimize(
                config.problem_type,
                search_res.best_instance,
                config.strategy_id
            );
            final_output["minimization_result"] = min_res;

            search_res.result_digest = search::compute_result_digest(search_res, min_res.minimal_instance);
            search_res.reproducibility_token["result_digest"] = search_res.result_digest;
            final_output["search_result"] = search_res;

            auto forensic_rep = forensics::ForensicAnalyzer::analyze_instance(
                config.problem_type,
                min_res.minimal_instance,
                config.strategy_id,
                config.oracle_id,
                min_res.minimality_status
            );
            final_output["forensic_report"] = forensic_rep;
        }
        return {0, final_output};
    }

    if (command == "certify_coin") {
        certifiers::CoinCertifyRequest creq;
        if (auto err = parse_int64_array(req_json, "denominations", "certify_coin", creq.denominations)) {
            return *err;
        }
        auto res = certifiers::certify_coin_system(creq);
        if (!res.valid) {
            return make_config_error("certify_coin", res.error_message);
        }
        return {0, certifiers::to_json_result(res)};
    }

    if (command == "certify_matroid") {
        certifiers::MatroidCertifyRequest mreq;
        mreq.preset = req_json.value("preset", std::string{});
        mreq.ground_set_size = req_json.value("ground_set_size", 0);
        mreq.seed = req_json.value("seed", uint64_t{42});
        mreq.weight_trials = req_json.value("weight_trials", 25);
        if (req_json.contains("labels") && req_json["labels"].is_array()) {
            for (const auto& lbl : req_json["labels"]) {
                mreq.labels.push_back(lbl.is_string() ? lbl.get<std::string>() : lbl.dump());
            }
        }
        if (req_json.contains("independent_sets") && req_json["independent_sets"].is_array()) {
            for (const auto& subset : req_json["independent_sets"]) {
                if (!subset.is_array()) continue;
                std::vector<int> s;
                for (const auto& el : subset) {
                    if (!el.is_number_integer()) {
                        return {
                            1,
                            {
                                {"schema_version", "2.0"},
                                {"command", "certify_matroid"},
                                {"status", "ERROR"},
                                {"error_code", "INVALID_CONFIGURATION"},
                                {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                                {"error", "All independent_sets elements must be integer indices"}
                            }
                        };
                    }
                    s.push_back(el.get<int>());
                }
                mreq.independent_sets.push_back(std::move(s));
            }
        }
        auto res = certifiers::certify_matroid_system(mreq);
        if (!res.valid) {
            return {
                1,
                {
                    {"schema_version", "2.0"},
                    {"command", "certify_matroid"},
                    {"status", "ERROR"},
                    {"error_code", "INVALID_CONFIGURATION"},
                    {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                    {"error", res.error_message}
                }
            };
        }
        return {0, certifiers::to_json_result(res)};
    }

    if (command == "coin_audit") {
        std::vector<int64_t> denoms;
        if (auto err = parse_int64_array(req_json, "denominations", "coin_audit", denoms)) {
            return *err;
        }
        auto cert = certifiers::certify_coin_system({denoms});
        if (!cert.valid) {
            return make_config_error("coin_audit", cert.error_message);
        }
        int64_t max_stats_n = req_json.value("max_stats_n", int64_t{2000});
        max_stats_n = std::clamp<int64_t>(max_stats_n, 1, 2000);
        auto stats = certifiers::measure_coin_extra_cost(cert.denominations, max_stats_n);
        nlohmann::json out = certifiers::to_json_result(cert);
        out["command"] = "coin_audit";
        out["average_extra_coins"] = stats.average_extra_coins;
        out["max_extra_coins"] = stats.max_extra_coins;
        out["failed_amounts_count"] = stats.failed_amounts_count;
        out["stats_checked_range"] = stats.checked_range;
        return {0, out};
    }

    if (command == "repair_coin") {
        std::vector<int64_t> denoms;
        if (auto err = parse_int64_array(req_json, "denominations", "repair_coin", denoms)) {
            return *err;
        }
        auto rep = certifiers::repair_coin_system(denoms);
        if (!rep.valid) {
            return make_config_error("repair_coin", rep.error_message);
        }
        return {0, certifiers::to_json_result(rep)};
    }

    if (command == "atm_audit") {
        certifiers::AtmAuditRequest areq;
        if (auto err = parse_int64_array(req_json, "denominations", "atm_audit", areq.denominations)) {
            return *err;
        }
        if (auto err = parse_int64_array(req_json, "counts", "atm_audit", areq.counts)) {
            return *err;
        }
        areq.min_amount = req_json.value("min_amount", int64_t{100});
        areq.max_amount = req_json.value("max_amount", int64_t{1500});
        areq.step = req_json.value("step", int64_t{100});
        areq.seed = req_json.value("seed", uint64_t{42});
        areq.mc_trials = req_json.value("mc_trials", 50);

        auto res = certifiers::audit_bounded_atm(areq);
        if (!res.valid) {
            return make_config_error("atm_audit", res.error_message);
        }
        return {0, certifiers::to_json_result(res)};
    }

    if (command == "ratio_hunt") {
        labs::RatioHuntRequest rreq;
        rreq.problem_type = req_json.value("problem_type", std::string{"knapsack_01"});
        rreq.strategy_id = req_json.value("strategy_id", std::string{"default"});
        rreq.n = req_json.value("n", 5);
        rreq.scale_bound = req_json.value("scale_bound", int64_t{100});
        rreq.restarts = req_json.value("restarts", 8);
        rreq.steps_per_restart = req_json.value("steps_per_restart", 80);
        rreq.seed = req_json.value("seed", uint64_t{42});

        auto res = labs::run_ratio_hunt(rreq);
        if (!res.valid) {
            return make_config_error("ratio_hunt", res.error_message);
        }
        return {0, labs::to_json_result(res)};
    }

    if (command == "complexity_lab") {
        labs::ComplexityLabRequest creq;
        creq.problem_type = req_json.value("problem_type", std::string{"knapsack_01"});
        creq.strategy_id = req_json.value("strategy_id", std::string{"default"});
        creq.repeats = req_json.value("repeats", 7);
        creq.seed = req_json.value("seed", uint64_t{42});
        if (req_json.contains("sizes") && !req_json["sizes"].is_null()) {
            std::vector<int64_t> sz64;
            if (auto err = parse_int64_array(req_json, "sizes", "complexity_lab", sz64)) {
                return *err;
            }
            for (int64_t v : sz64) {
                creq.sizes.push_back(static_cast<int>(v));
            }
        }
        auto res = labs::run_complexity_lab(creq);
        if (!res.valid) {
            return make_config_error("complexity_lab", res.error_message);
        }
        return {0, labs::to_json_result(res)};
    }

    return {
        1,
        {
            {"schema_version", "2.0"},
            {"status", "ERROR"},
            {"error_code", "UNKNOWN_COMMAND"},
            {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
            {"error", "Unknown engine command: " + command}
        }
    };
}

} // namespace greedybreaker::cli
