#include "greedybreaker/cli/command_router.hpp"
#include "greedybreaker/certifiers/certifiers.hpp"
#include "greedybreaker/core/error.hpp"
#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/minimization/minimizer.hpp"
#include "greedybreaker/search/search_config.hpp"
#include "greedybreaker/search/search_engine.hpp"

#include <string>

namespace greedybreaker::cli {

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
        if (!req_json.contains("denominations") || !req_json["denominations"].is_array()) {
            return {
                1,
                {
                    {"schema_version", "2.0"},
                    {"command", "certify_coin"},
                    {"status", "ERROR"},
                    {"error_code", "INVALID_CONFIGURATION"},
                    {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                    {"error", "Field 'denominations' integer array is required"}
                }
            };
        }
        for (const auto& item : req_json["denominations"]) {
            if (!item.is_number_integer()) {
                return {
                    1,
                    {
                        {"schema_version", "2.0"},
                        {"command", "certify_coin"},
                        {"status", "ERROR"},
                        {"error_code", "INVALID_CONFIGURATION"},
                        {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                        {"error", "All coin denominations must be integers"}
                    }
                };
            }
            creq.denominations.push_back(item.get<int64_t>());
        }
        auto res = certifiers::certify_coin_system(creq);
        if (!res.valid) {
            return {
                1,
                {
                    {"schema_version", "2.0"},
                    {"command", "certify_coin"},
                    {"status", "ERROR"},
                    {"error_code", "INVALID_CONFIGURATION"},
                    {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                    {"error", res.error_message}
                }
            };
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
