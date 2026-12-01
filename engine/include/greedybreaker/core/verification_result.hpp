#pragma once

#include "greedybreaker/core/solution.hpp"
#include "greedybreaker/core/types.hpp"
#include <cmath>
#include <limits>
#include <string>

namespace greedybreaker::core {

struct VerificationResult {
    VerificationStatus status{VerificationStatus::OPTIMAL};
    bool is_counterexample{false};
    double greedy_value{0.0};
    double optimal_value{0.0};
    double absolute_gap{0.0};
    double relative_gap{1.0};
    double failure_percent{0.0}; // overhead % for MINIMIZE, deficit % for MAXIMIZE
    std::string summary;
};

[[nodiscard]] inline VerificationResult verify(
    ObjectiveDirection direction,
    const GreedyResult& greedy,
    const OracleResult& oracle,
    double epsilon = 1e-9) noexcept
{
    VerificationResult res;
    res.greedy_value = greedy.objective_value;
    res.optimal_value = oracle.optimal_value;

    // Guard non-finite greedy/oracle objective values before floating-point comparisons (NaN fails diff > epsilon silently).
    if (!greedy.feasible || !std::isfinite(greedy.objective_value)) {
        res.status = VerificationStatus::FEASIBILITY_FAILURE;
        const bool oracle_feasible = std::isfinite(oracle.optimal_value);
        res.is_counterexample = oracle.is_exact() && oracle_feasible;
        res.absolute_gap = oracle_feasible ? std::numeric_limits<double>::infinity() : 0.0;
        res.relative_gap = oracle_feasible ? std::numeric_limits<double>::infinity() : 1.0;
        res.failure_percent = oracle_feasible ? 100.0 : 0.0;
        res.summary = oracle_feasible
            ? "Greedy solver failed to produce a finite feasible solution."
            : "Instance has no feasible solution even for the exact oracle.";
        return res;
    }

    if (std::isnan(oracle.optimal_value)) {
        res.status = VerificationStatus::FEASIBILITY_FAILURE;
        res.is_counterexample = false;
        res.summary = "Oracle emitted an undefined (NaN) objective value.";
        return res;
    }

    if (direction == ObjectiveDirection::MINIMIZE) {
        // For MINIMIZATION: Greedy > Optimal => Failure
        double diff = greedy.objective_value - oracle.optimal_value;
        if (diff > epsilon) {
            res.status = VerificationStatus::OPTIMALITY_FAILURE;
            res.is_counterexample = oracle.is_exact();
            res.absolute_gap = diff;
            res.relative_gap = (std::abs(oracle.optimal_value) > epsilon)
                ? (greedy.objective_value / oracle.optimal_value)
                : std::numeric_limits<double>::infinity();
            res.failure_percent = (std::abs(oracle.optimal_value) > epsilon)
                ? (diff / std::abs(oracle.optimal_value)) * 100.0
                : 100.0;
            res.summary = "Greedy produced suboptimal solution (exceeded exact minimum).";
        } else {
            res.status = VerificationStatus::OPTIMAL;
            res.is_counterexample = false;
            res.absolute_gap = 0.0;
            res.relative_gap = 1.0;
            res.failure_percent = 0.0;
            res.summary = "Greedy matches optimal objective.";
        }
    } else {
        // For MAXIMIZATION: Greedy < Optimal => Failure
        double diff = oracle.optimal_value - greedy.objective_value;
        if (diff > epsilon) {
            res.status = VerificationStatus::OPTIMALITY_FAILURE;
            res.is_counterexample = oracle.is_exact();
            res.absolute_gap = diff;
            res.relative_gap = (std::abs(greedy.objective_value) > epsilon)
                ? (oracle.optimal_value / greedy.objective_value)
                : std::numeric_limits<double>::infinity();
            res.failure_percent = (std::isfinite(oracle.optimal_value) && std::abs(oracle.optimal_value) > epsilon)
                ? (diff / std::abs(oracle.optimal_value)) * 100.0
                : 100.0;
            res.summary = "Greedy produced suboptimal solution (fell short of exact maximum).";
        } else {
            res.status = VerificationStatus::OPTIMAL;
            res.is_counterexample = false;
            res.absolute_gap = 0.0;
            res.relative_gap = 1.0;
            res.failure_percent = 0.0;
            res.summary = "Greedy matches optimal objective.";
        }
    }

    return res;
}

} // namespace greedybreaker::core
