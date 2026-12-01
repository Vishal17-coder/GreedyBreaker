#pragma once

#include "greedybreaker/core/solution.hpp"
#include "greedybreaker/core/types.hpp"
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace greedybreaker::problems {

struct SetCoverSubset {
    int64_t id{0};
    std::vector<int64_t> elements;

    [[nodiscard]] bool operator==(const SetCoverSubset& other) const noexcept {
        return id == other.id && elements == other.elements;
    }
};

void to_json(nlohmann::json& j, const SetCoverSubset& s);
void from_json(const nlohmann::json& j, SetCoverSubset& s);

struct SetCoverInstance {
    int64_t universe_size{0};
    std::vector<SetCoverSubset> subsets;

    [[nodiscard]] bool operator==(const SetCoverInstance& other) const noexcept {
        return universe_size == other.universe_size && subsets == other.subsets;
    }
};

void to_json(nlohmann::json& j, const SetCoverInstance& inst);
void from_json(const nlohmann::json& j, SetCoverInstance& inst);

class SetCoverProblem {
public:
    [[nodiscard]] static std::string problem_id() noexcept { return "set_cover"; }
    [[nodiscard]] static std::string display_name() noexcept { return "Set Cover"; }
    [[nodiscard]] static core::ObjectiveDirection objective() noexcept { return core::ObjectiveDirection::MINIMIZE; }

    [[nodiscard]] static bool is_valid_instance(const SetCoverInstance& inst, std::string* error_msg = nullptr) noexcept;

    // Greedy solver supporting "max_newly_covered"
    [[nodiscard]] static core::GreedyResult solve_greedy(
        const SetCoverInstance& inst,
        const std::string& strategy = "max_newly_covered"
    );

    // Independent exact BFS / bitmask shortest-path oracle over universe bitmasks (U <= 20)
    [[nodiscard]] static core::OracleResult solve_exact_dp(
        const SetCoverInstance& inst
    );

    // Exhaustive 2^M subset enumeration brute-force reference for small M <= 22 (used in unit cross-checks)
    [[nodiscard]] static core::OracleResult solve_exact_exhaustive(
        const SetCoverInstance& inst
    );
};

} // namespace greedybreaker::problems
