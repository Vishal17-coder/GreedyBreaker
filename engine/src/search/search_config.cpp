#include "greedybreaker/search/search_config.hpp"
#include "greedybreaker/search/search_result.hpp"
#include "greedybreaker/core/sha256.hpp"
#include "greedybreaker/serialization/json_adapters.hpp"

namespace greedybreaker::search {

namespace {

SearchMode parse_search_mode(const std::string& m) noexcept {
    if (m == "SMALLEST") return SearchMode::SMALLEST;
    if (m == "WORST") return SearchMode::WORST;
    if (m == "PROFILE") return SearchMode::PROFILE;
    return SearchMode::ANY;
}

SearchStrategy parse_search_strategy(const std::string& s) noexcept {
    if (s == "RANDOMIZED") return SearchStrategy::RANDOMIZED;
    if (s == "GUIDED") return SearchStrategy::GUIDED;
    if (s == "HYBRID") return SearchStrategy::HYBRID;
    return SearchStrategy::EXHAUSTIVE;
}

SearchCoverage parse_search_coverage(const std::string& cov) noexcept {
    if (cov == "EXHAUSTIVE") return SearchCoverage::EXHAUSTIVE;
    // RANDOMIZED_SAMPLE is preserved as a deprecated read alias for SAMPLED.
    if (cov == "SAMPLED" || cov == "RANDOMIZED_SAMPLE") return SearchCoverage::SAMPLED;
    return SearchCoverage::PARTIAL;
}

} // namespace

void to_json(nlohmann::json& j, const SearchConfig& cfg) {
    j = nlohmann::json{
        {"experiment_id", cfg.experiment_id},
        {"problem_type", cfg.problem_type},
        {"strategy_id", cfg.strategy_id},
        {"oracle_id", cfg.oracle_id},
        {"mode", std::string(to_string(cfg.mode))},
        {"strategy", std::string(to_string(cfg.strategy))},
        {"random_seed", cfg.random_seed},
        {"max_candidates", cfg.max_candidates},
        {"max_time_ms", cfg.max_time_ms},
        {"search_space", cfg.search_space}
    };
}

void from_json(const nlohmann::json& j, SearchConfig& cfg) {
    cfg.experiment_id = j.value("experiment_id", "exp_default");
    cfg.problem_type = j.value("problem_type", "coin_change");
    cfg.strategy_id = j.value("strategy_id", "default");
    cfg.oracle_id = j.value("oracle_id", "default");
    cfg.mode = parse_search_mode(j.value("mode", "ANY"));
    cfg.strategy = parse_search_strategy(j.value("strategy", "EXHAUSTIVE"));
    cfg.random_seed = j.value("random_seed", uint64_t{42});
    cfg.max_candidates = j.value("max_candidates", uint64_t{10'000});
    cfg.max_time_ms = j.value("max_time_ms", uint64_t{5'000});
    if (j.contains("search_space")) {
        cfg.search_space = j.at("search_space");
    }
}

void to_json(nlohmann::json& j, const SearchResult& r) {
    j = nlohmann::json{
        {"status_code", static_cast<int>(r.status.code())},
        {"status_message", r.status.message()},
        {"experiment_id", r.experiment_id},
        {"problem_type", r.problem_type},
        {"strategy_id", r.strategy_id},
        {"oracle_id", r.oracle_id},
        {"mode", std::string(to_string(r.mode))},
        {"strategy", std::string(to_string(r.strategy))},
        {"coverage", std::string(to_string(r.coverage))},
        {"estimated_space_size", r.estimated_space_size},
        {"space_size", r.estimated_space_size},
        {"instances_evaluated", r.instances_evaluated},
        {"evaluated", r.instances_evaluated},
        {"counterexamples_found", r.counterexamples_found},
        {"failure_rate", r.failure_rate},
        {"average_gap", r.average_gap},
        {"worst_gap", r.worst_gap},
        {"elapsed_time_ms", r.elapsed_time_ms},
        {"coverage_ratio", r.coverage_ratio},
        {"coverage_fraction", r.coverage_ratio},
        {"has_counterexample", r.has_counterexample},
        {"integrity_hash", r.integrity_hash},
        {"result_digest", r.result_digest},
        {"reproducibility_token", r.reproducibility_token}
    };
    if (r.has_counterexample) {
        j["best_instance"] = r.best_instance;
        j["best_greedy"] = r.best_greedy;
        j["best_oracle"] = r.best_oracle;
        j["best_verification"] = r.best_verification;
    }
}

std::string compute_integrity_hash(
    const SearchConfig& config,
    const std::string& resolved_strategy_id,
    const std::string& resolved_oracle_id)
{
    nlohmann::json bounds = config.search_space.is_null() ? nlohmann::json::object() : config.search_space;
    nlohmann::json payload{
        {"bounds", bounds},
        {"engine_version", "2.0.0"},
        {"limit", config.max_candidates},
        {"mode", std::string(to_string(config.mode))},
        {"oracle_id", resolved_oracle_id},
        {"problem", config.problem_type},
        {"schema_version", "2.0"},
        {"seed", config.random_seed},
        {"strategy", std::string(to_string(config.strategy))},
        {"strategy_id", resolved_strategy_id}
    };
    return core::sha256_hex(core::canonical_json(payload));
}

std::string compute_result_digest(
    const SearchResult& result,
    const nlohmann::json& minimal_instance)
{
    nlohmann::json min_inst = nullptr;
    if (result.has_counterexample) {
        min_inst = minimal_instance.is_null() ? result.best_instance : minimal_instance;
    }
    nlohmann::json payload{
        {"average_gap", result.average_gap},
        {"counterexample_count", result.counterexamples_found},
        {"instances_evaluated", result.instances_evaluated},
        {"minimal_instance", min_inst},
        {"worst_gap", result.worst_gap}
    };
    return core::sha256_hex(core::canonical_json(payload));
}

void from_json(const nlohmann::json& j, SearchResult& r) {
    r.experiment_id = j.value("experiment_id", "");
    r.problem_type = j.value("problem_type", "");
    r.strategy_id = j.value("strategy_id", "");
    r.oracle_id = j.value("oracle_id", "");
    r.mode = parse_search_mode(j.value("mode", "ANY"));
    r.strategy = parse_search_strategy(j.value("strategy", "EXHAUSTIVE"));
    r.coverage = parse_search_coverage(j.value("coverage", "PARTIAL"));
    r.estimated_space_size = j.contains("estimated_space_size")
        ? j.value("estimated_space_size", uint64_t{0})
        : j.value("space_size", uint64_t{0});
    r.instances_evaluated = j.contains("instances_evaluated")
        ? j.value("instances_evaluated", uint64_t{0})
        : j.value("evaluated", uint64_t{0});
    r.counterexamples_found = j.value("counterexamples_found", uint64_t{0});
    r.failure_rate = j.value("failure_rate", 0.0);
    r.average_gap = core::read_double_or_default(j, "average_gap", 0.0);
    r.worst_gap = core::read_double_or_default(j, "worst_gap", 0.0);
    r.elapsed_time_ms = j.value("elapsed_time_ms", 0.0);
    r.coverage_ratio = j.contains("coverage_ratio")
        ? j.value("coverage_ratio", 0.0)
        : j.value("coverage_fraction", 0.0);
    r.has_counterexample = j.value("has_counterexample", false);
    r.integrity_hash = j.value("integrity_hash", "");
    r.result_digest = j.value("result_digest", "");
    if (r.has_counterexample) {
        if (j.contains("best_instance")) r.best_instance = j.at("best_instance");
        if (j.contains("best_greedy")) r.best_greedy = j.at("best_greedy").get<core::GreedyResult>();
        if (j.contains("best_oracle")) r.best_oracle = j.at("best_oracle").get<core::OracleResult>();
        if (j.contains("best_verification")) r.best_verification = j.at("best_verification").get<core::VerificationResult>();
    }
    if (j.contains("reproducibility_token")) {
        r.reproducibility_token = j.at("reproducibility_token");
    }
}

} // namespace greedybreaker::search
