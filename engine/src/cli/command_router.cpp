#include "greedybreaker/cli/command_router.hpp"
#include "greedybreaker/certifiers/certifiers.hpp"
#include "greedybreaker/labs/labs.hpp"
#include "greedybreaker/core/error.hpp"
#include "greedybreaker/forensics/forensics.hpp"
#include "greedybreaker/minimization/minimizer.hpp"
#include "greedybreaker/search/search_config.hpp"
#include "greedybreaker/search/search_engine.hpp"

#include <algorithm>
#include <limits>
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

CommandResponse make_timeout_error(const std::string& command, const std::string& message) {
    nlohmann::json err{
        {"schema_version", "2.0"},
        {"status", "ERROR"},
        {"error_code", "TIMED_OUT"},
        {"status_code", static_cast<int>(core::ErrorCode::TIMED_OUT)},
        {"timed_out", true},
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
    std::vector<int64_t>& out,
    size_t max_len = 256)
{
    if (!req_json.contains(field) || !req_json[field].is_array()) {
        return make_config_error(command, "Field '" + field + "' integer array is required");
    }
    if (req_json[field].size() > max_len) {
        return make_config_error(command, "Field '" + field + "' exceeds max length " + std::to_string(max_len));
    }
    for (const auto& item : req_json[field]) {
        if (!item.is_number_integer()) {
            return make_config_error(command, "All '" + field + "' values must be integers");
        }
        out.push_back(item.get<int64_t>());
    }
    return std::nullopt;
}

std::optional<CommandResponse> parse_int_field(
    const nlohmann::json& obj,
    const char* field,
    const std::string& command,
    int default_val,
    int min_allowed,
    int max_allowed,
    int& out)
{
    if (!obj.contains(field) || obj[field].is_null()) {
        out = default_val;
        return std::nullopt;
    }
    if (!obj[field].is_number_integer()) {
        return make_config_error(command, std::string("Field '") + field + "' must be an integer");
    }
    int64_t val = obj[field].get<int64_t>();
    if (val < min_allowed || val > max_allowed) {
        return make_config_error(
            command,
            std::string("Field '") + field + "' must be in [" + std::to_string(min_allowed) + ", " + std::to_string(max_allowed) + "]"
        );
    }
    out = static_cast<int>(val);
    return std::nullopt;
}

std::optional<CommandResponse> parse_uint64_field(
    const nlohmann::json& obj,
    const char* field,
    const std::string& command,
    uint64_t default_val,
    uint64_t& out)
{
    if (!obj.contains(field) || obj[field].is_null()) {
        out = default_val;
        return std::nullopt;
    }
    if (!obj[field].is_number_integer()) {
        return make_config_error(command, std::string("Field '") + field + "' must be a non-negative integer");
    }
    if (obj[field].is_number_unsigned()) {
        out = obj[field].get<uint64_t>();
        return std::nullopt;
    }
    int64_t signed_val = obj[field].get<int64_t>();
    if (signed_val < 0) {
        return make_config_error(command, std::string("Field '") + field + "' must be non-negative");
    }
    out = static_cast<uint64_t>(signed_val);
    return std::nullopt;
}

std::optional<CommandResponse> parse_int64_field(
    const nlohmann::json& obj,
    const char* field,
    const std::string& command,
    int64_t default_val,
    int64_t& out)
{
    if (!obj.contains(field) || obj[field].is_null()) {
        out = default_val;
        return std::nullopt;
    }
    if (!obj[field].is_number_integer()) {
        return make_config_error(command, std::string("Field '") + field + "' must be an integer");
    }
    out = obj[field].get<int64_t>();
    return std::nullopt;
}

std::optional<CommandResponse> parse_string_field(
    const nlohmann::json& obj,
    const char* field,
    const std::string& command,
    const std::string& default_val,
    size_t max_len,
    std::string& out)
{
    if (!obj.contains(field) || obj[field].is_null()) {
        out = default_val;
        return std::nullopt;
    }
    if (!obj[field].is_string()) {
        return make_config_error(command, std::string("Field '") + field + "' must be a string");
    }
    out = obj[field].get<std::string>();
    if (out.size() > max_len) {
        return make_config_error(command, std::string("Field '") + field + "' exceeds maximum length");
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
        if (!req_json["schema_version"].is_string()) {
            return make_config_error("", "Field 'schema_version' must be a string");
        }
        std::string sv = req_json["schema_version"].get<std::string>();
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

    try {
    if (command == "search") {
        uint64_t dummy = 0;
        if (auto err = parse_uint64_field(req_json, "random_seed", "search", 42ULL, dummy)) return *err;
        if (auto err = parse_uint64_field(req_json, "max_candidates", "search", 10'000ULL, dummy)) return *err;
        if (auto err = parse_uint64_field(req_json, "max_time_ms", "search", 5'000ULL, dummy)) return *err;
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
        if (auto err = parse_int64_array(req_json, "denominations", "certify_coin", creq.denominations, 64)) {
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
        if (auto err = parse_string_field(req_json, "preset", "certify_matroid", "", 64, mreq.preset)) return *err;
        if (auto err = parse_int_field(req_json, "ground_set_size", "certify_matroid", 0, 0, 100, mreq.ground_set_size)) return *err;
        if (auto err = parse_uint64_field(req_json, "seed", "certify_matroid", 42ULL, mreq.seed)) return *err;
        if (auto err = parse_int_field(req_json, "weight_trials", "certify_matroid", 25, 1, 1000, mreq.weight_trials)) return *err;
        if (req_json.contains("labels") && !req_json["labels"].is_null()) {
            if (!req_json["labels"].is_array() || req_json["labels"].size() > 16) {
                return make_config_error("certify_matroid", "Field 'labels' must be an array of at most 16 items");
            }
            for (const auto& lbl : req_json["labels"]) {
                std::string label_str = lbl.is_string() ? lbl.get<std::string>() : lbl.dump();
                if (label_str.size() > 128) {
                    return make_config_error("certify_matroid", "Label entries cannot exceed 128 characters");
                }
                mreq.labels.push_back(std::move(label_str));
            }
        }
        if (req_json.contains("independent_sets") && !req_json["independent_sets"].is_null()) {
            if (!req_json["independent_sets"].is_array() || req_json["independent_sets"].size() > 4096) {
                return make_config_error("certify_matroid", "Field 'independent_sets' must be an array of at most 4096 subsets");
            }
            for (const auto& subset : req_json["independent_sets"]) {
                if (!subset.is_array()) {
                    return make_config_error("certify_matroid", "Each entry in 'independent_sets' must be an integer array");
                }
                if (subset.size() > 16) {
                    return make_config_error("certify_matroid", "Subset size in 'independent_sets' exceeds limit");
                }
                std::vector<int> s;
                s.reserve(subset.size());
                for (const auto& el : subset) {
                    if (!el.is_number_integer()) {
                        return make_config_error("certify_matroid", "All independent_sets elements must be integer indices");
                    }
                    int64_t idx = el.get<int64_t>();
                    if (idx < -1 || idx > 100) {
                        return make_config_error("certify_matroid", "Subset element index out of valid range");
                    }
                    s.push_back(static_cast<int>(idx));
                }
                mreq.independent_sets.push_back(std::move(s));
            }
        }
        auto res = certifiers::certify_matroid_system(mreq);
        if (!res.valid) {
            return make_config_error("certify_matroid", res.error_message);
        }
        return {0, certifiers::to_json_result(res)};
    }

    if (command == "coin_audit") {
        std::vector<int64_t> denoms;
        if (auto err = parse_int64_array(req_json, "denominations", "coin_audit", denoms, 64)) {
            return *err;
        }
        auto cert = certifiers::certify_coin_system({denoms});
        if (!cert.valid) {
            return make_config_error("coin_audit", cert.error_message);
        }
        int64_t max_stats_n = 2000;
        if (auto err = parse_int64_field(req_json, "max_stats_n", "coin_audit", 2000, max_stats_n)) return *err;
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
        if (auto err = parse_int64_array(req_json, "denominations", "repair_coin", denoms, 64)) {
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
        if (auto err = parse_int64_array(req_json, "denominations", "atm_audit", areq.denominations, 32)) {
            return *err;
        }
        if (auto err = parse_int64_array(req_json, "counts", "atm_audit", areq.counts, 32)) {
            return *err;
        }
        if (auto err = parse_int64_field(req_json, "min_amount", "atm_audit", 100, areq.min_amount)) return *err;
        if (auto err = parse_int64_field(req_json, "max_amount", "atm_audit", 1500, areq.max_amount)) return *err;
        if (auto err = parse_int64_field(req_json, "step", "atm_audit", 100, areq.step)) return *err;
        if (auto err = parse_uint64_field(req_json, "seed", "atm_audit", 42ULL, areq.seed)) return *err;
        if (auto err = parse_int_field(req_json, "mc_trials", "atm_audit", 50, 0, 200, areq.mc_trials)) return *err;

        auto res = certifiers::audit_bounded_atm(areq);
        if (!res.valid) {
            return make_config_error("atm_audit", res.error_message);
        }
        return {0, certifiers::to_json_result(res)};
    }

    if (command == "ratio_hunt") {
        labs::RatioHuntRequest rreq;
        if (auto err = parse_string_field(req_json, "problem_type", "ratio_hunt", "knapsack_01", 64, rreq.problem_type)) return *err;
        if (auto err = parse_string_field(req_json, "strategy_id", "ratio_hunt", "default", 64, rreq.strategy_id)) return *err;
        if (auto err = parse_int_field(req_json, "n", "ratio_hunt", 5, 1, 100, rreq.n)) return *err;
        if (auto err = parse_int64_field(req_json, "scale_bound", "ratio_hunt", 100, rreq.scale_bound)) return *err;
        if (auto err = parse_int_field(req_json, "restarts", "ratio_hunt", 8, 1, 100, rreq.restarts)) return *err;
        if (auto err = parse_int_field(req_json, "steps_per_restart", "ratio_hunt", 80, 1, 1000, rreq.steps_per_restart)) return *err;
        if (auto err = parse_uint64_field(req_json, "seed", "ratio_hunt", 42ULL, rreq.seed)) return *err;

        auto res = labs::run_ratio_hunt(rreq);
        if (!res.valid) {
            return make_config_error("ratio_hunt", res.error_message);
        }
        return {0, labs::to_json_result(res)};
    }

    if (command == "complexity_lab") {
        labs::ComplexityLabRequest creq;
        if (auto err = parse_string_field(req_json, "problem_type", "complexity_lab", "knapsack_01", 64, creq.problem_type)) return *err;
        if (auto err = parse_string_field(req_json, "strategy_id", "complexity_lab", "default", 64, creq.strategy_id)) return *err;
        if (auto err = parse_int_field(req_json, "warmup_iterations", "complexity_lab", 3, 0, 20, creq.warmup_iterations)) return *err;
        if (auto err = parse_int_field(req_json, "repeats", "complexity_lab", 7, 3, 30, creq.repeats)) return *err;
        if (auto err = parse_uint64_field(req_json, "seed", "complexity_lab", 42ULL, creq.seed)) return *err;
        if (auto err = parse_int64_field(req_json, "timeout_ms", "complexity_lab", 15000, creq.timeout_ms)) return *err;
        if (req_json.contains("sizes") && !req_json["sizes"].is_null()) {
            std::vector<int64_t> sz64;
            if (auto err = parse_int64_array(req_json, "sizes", "complexity_lab", sz64, 16)) {
                return *err;
            }
            for (int64_t v : sz64) {
                if (v < 0 || v > 100000) {
                    return make_config_error("complexity_lab", "All 'sizes' entries must fit in [0, 100000]");
                }
                creq.sizes.push_back(static_cast<int>(v));
            }
        }
        auto res = labs::run_complexity_lab(creq);
        if (!res.valid) {
            if (res.timed_out) {
                return make_timeout_error("complexity_lab", res.error_message);
            }
            return make_config_error("complexity_lab", res.error_message);
        }
        return {0, labs::to_json_result(res)};
    }
    } catch (const nlohmann::json::exception& e) {
        return make_config_error(command, std::string("Invalid field type or schema: ") + e.what());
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
