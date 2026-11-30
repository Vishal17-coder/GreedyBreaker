#pragma once

#include "greedybreaker/core/solution.hpp"
#include "greedybreaker/core/types.hpp"
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace greedybreaker::problems {

struct BinItem {
    int64_t id{0};
    int64_t size{0};

    [[nodiscard]] bool operator==(const BinItem& other) const noexcept {
        return id == other.id && size == other.size;
    }
};

void to_json(nlohmann::json& j, const BinItem& item);
void from_json(const nlohmann::json& j, BinItem& item);

struct BinPackingInstance {
    int64_t bin_capacity{0};
    std::vector<BinItem> items;

    [[nodiscard]] bool operator==(const BinPackingInstance& other) const noexcept {
        return bin_capacity == other.bin_capacity && items == other.items;
    }
};

void to_json(nlohmann::json& j, const BinPackingInstance& inst);
void from_json(const nlohmann::json& j, BinPackingInstance& inst);

class BinPackingProblem {
public:
    [[nodiscard]] static std::string problem_id() noexcept { return "bin_packing"; }
    [[nodiscard]] static std::string display_name() noexcept { return "Bin Packing"; }
    [[nodiscard]] static core::ObjectiveDirection objective() noexcept { return core::ObjectiveDirection::MINIMIZE; }

    [[nodiscard]] static bool is_valid_instance(const BinPackingInstance& inst, std::string* error_msg = nullptr) noexcept;

    // Greedy strategies: "next_fit", "first_fit", "first_fit_decreasing", "best_fit_decreasing"
    [[nodiscard]] static core::GreedyResult solve_greedy(
        const BinPackingInstance& inst,
        const std::string& strategy = "first_fit_decreasing"
    );

    // Independent exact subset DP over item subsets O(N * 2^N), N <= 16
    [[nodiscard]] static core::OracleResult solve_exact_dp(
        const BinPackingInstance& inst
    );

    // Exhaustive recursive exact bin-partition oracle for N <= 10 (cross-check in unit tests)
    [[nodiscard]] static core::OracleResult solve_exact_exhaustive(
        const BinPackingInstance& inst
    );
};

} // namespace greedybreaker::problems
