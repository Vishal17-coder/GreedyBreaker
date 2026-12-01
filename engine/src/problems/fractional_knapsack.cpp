#include "greedybreaker/problems/fractional_knapsack.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <sstream>

namespace greedybreaker::problems {

namespace {

// Portable 128-bit unsigned integer for exact cross-multiplication without float epsilon.
struct U128 {
    uint64_t hi{0};
    uint64_t lo{0};

    static constexpr U128 mul64(uint64_t a, uint64_t b) noexcept {
        uint64_t a_lo = a & 0xFFFFFFFFULL;
        uint64_t a_hi = a >> 32;
        uint64_t b_lo = b & 0xFFFFFFFFULL;
        uint64_t b_hi = b >> 32;

        uint64_t p0 = a_lo * b_lo;
        uint64_t p1 = a_lo * b_hi;
        uint64_t p2 = a_hi * b_lo;
        uint64_t p3 = a_hi * b_hi;

        uint64_t mid = (p0 >> 32) + (p1 & 0xFFFFFFFFULL) + (p2 & 0xFFFFFFFFULL);
        uint64_t res_lo = (p0 & 0xFFFFFFFFULL) | ((mid & 0xFFFFFFFFULL) << 32);
        uint64_t res_hi = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
        return {res_hi, res_lo};
    }

    constexpr U128 shl(unsigned shift) const noexcept {
        if (shift == 0) return *this;
        if (shift >= 128) return {0, 0};
        if (shift >= 64) return {lo << (shift - 64), 0};
        return {(hi << shift) | (lo >> (64 - shift)), lo << shift};
    }

    static constexpr U128 add(U128 a, U128 b) noexcept {
        uint64_t res_lo = a.lo + b.lo;
        uint64_t carry = (res_lo < a.lo) ? 1ULL : 0ULL;
        return {a.hi + b.hi + carry, res_lo};
    }

    constexpr bool operator<(const U128& o) const noexcept {
        return (hi < o.hi) || (hi == o.hi && lo < o.lo);
    }

    constexpr bool operator==(const U128& o) const noexcept {
        return hi == o.hi && lo == o.lo;
    }
};

// Exact comparison of (a1 * b1) vs (a2 * b2) for finite non-negative doubles, zero float epsilon.
// Returns -1 if a1*b1 < a2*b2, 0 if equal, +1 if a1*b1 > a2*b2.
int compare_product_exact(double a1, double b1, double a2, double b2) noexcept {
    const bool zero1 = (a1 == 0.0 || b1 == 0.0);
    const bool zero2 = (a2 == 0.0 || b2 == 0.0);
    if (zero1 && zero2) return 0;
    if (zero1) return -1;
    if (zero2) return 1;

    int ea1 = 0, eb1 = 0, ea2 = 0, eb2 = 0;
    uint64_t ma1 = static_cast<uint64_t>(std::ldexp(std::frexp(a1, &ea1), 53));
    uint64_t mb1 = static_cast<uint64_t>(std::ldexp(std::frexp(b1, &eb1), 53));
    uint64_t ma2 = static_cast<uint64_t>(std::ldexp(std::frexp(a2, &ea2), 53));
    uint64_t mb2 = static_cast<uint64_t>(std::ldexp(std::frexp(b2, &eb2), 53));

    int exp1 = ea1 + eb1;
    int exp2 = ea2 + eb2;

    // Each mantissa is in [2^52, 2^53), so product is in [2^104, 2^106).
    // Difference of >= 3 in binary exponent strictly orders the products.
    if (exp1 - exp2 >= 3) return 1;
    if (exp2 - exp1 >= 3) return -1;

    U128 p1 = U128::mul64(ma1, mb1);
    U128 p2 = U128::mul64(ma2, mb2);
    if (exp1 > exp2) p1 = p1.shl(static_cast<unsigned>(exp1 - exp2));
    else if (exp2 > exp1) p2 = p2.shl(static_cast<unsigned>(exp2 - exp1));

    if (p1 < p2) return -1;
    if (p2 < p1) return 1;
    return 0;
}

int compare_ratio_exact(const KnapsackItem& a, const KnapsackItem& b) noexcept {
    // Compare v_a / w_a vs v_b / w_b via exact cross-multiplication v_a * w_b vs v_b * w_a
    return compare_product_exact(a.value, b.weight, b.value, a.weight);
}

bool is_exact_uint48(double x) noexcept {
    return std::isfinite(x) && x >= 0.0 && std::trunc(x) == x && x <= 281474976710655.0;
}

// Deterministic O(m) median-of-medians selection by ratio ascending on index vector.
size_t select_kth_by_ratio(
    const std::vector<KnapsackItem>& items,
    std::vector<size_t>& vec,
    size_t k)
{
    while (vec.size() > 5) {
        std::vector<size_t> medians;
        medians.reserve((vec.size() + 4) / 5);
        for (size_t i = 0; i < vec.size(); i += 5) {
            size_t end = std::min(i + 5, vec.size());
            std::sort(vec.begin() + static_cast<ptrdiff_t>(i),
                      vec.begin() + static_cast<ptrdiff_t>(end),
                      [&](size_t ia, size_t ib) {
                          int c = compare_ratio_exact(items[ia], items[ib]);
                          return (c != 0) ? (c < 0) : (items[ia].id < items[ib].id);
                      });
            medians.push_back(vec[i + (end - i) / 2]);
        }
        size_t pivot_idx = select_kth_by_ratio(items, medians, medians.size() / 2);
        const KnapsackItem& pivot = items[pivot_idx];

        std::vector<size_t> less, eq, greater;
        for (size_t idx : vec) {
            int c = compare_ratio_exact(items[idx], pivot);
            if (c < 0) less.push_back(idx);
            else if (c == 0) eq.push_back(idx);
            else greater.push_back(idx);
        }

        if (k < less.size()) {
            vec = std::move(less);
        } else if (k < less.size() + eq.size()) {
            return eq[0];
        } else {
            k -= (less.size() + eq.size());
            vec = std::move(greater);
        }
    }

    std::sort(vec.begin(), vec.end(), [&](size_t ia, size_t ib) {
        int c = compare_ratio_exact(items[ia], items[ib]);
        return (c != 0) ? (c < 0) : (items[ia].id < items[ib].id);
    });
    return vec[k];
}

} // namespace

void to_json(nlohmann::json& j, const FractionalKnapsackInstance& inst) {
    j = nlohmann::json{
        {"capacity", inst.capacity},
        {"items", inst.items}
    };
}

void from_json(const nlohmann::json& j, FractionalKnapsackInstance& inst) {
    inst.capacity = j.value("capacity", 0.0);
    if (j.contains("items")) {
        inst.items = j.at("items").get<std::vector<KnapsackItem>>();
    }
}

bool FractionalKnapsackProblem::is_valid_instance(const FractionalKnapsackInstance& inst, std::string* error_msg) noexcept {
    if (!std::isfinite(inst.capacity) || inst.capacity <= 0.0) {
        if (error_msg) *error_msg = "Capacity must be finite and strictly positive.";
        return false;
    }
    if (inst.items.empty()) {
        if (error_msg) *error_msg = "Knapsack items list cannot be empty.";
        return false;
    }
    for (const auto& itm : inst.items) {
        if (!std::isfinite(itm.value) || itm.value <= 0.0) {
            if (error_msg) *error_msg = "Item values must be finite and strictly positive.";
            return false;
        }
        if (!std::isfinite(itm.weight) || itm.weight <= 0.0) {
            if (error_msg) *error_msg = "Item weights must be finite and strictly positive.";
            return false;
        }
    }
    return true;
}

core::GreedyResult FractionalKnapsackProblem::solve_greedy(
    const FractionalKnapsackInstance& inst,
    const std::string& strategy)
{
    const auto start_time = std::chrono::steady_clock::now();
    core::GreedyResult result;

    if (!is_valid_instance(inst)) {
        result.feasible = false;
        result.objective_value = 0.0;
        result.solution_description = "Invalid Fractional Knapsack instance.";
        return result;
    }

    auto sorted_items = inst.items;
    std::string rule_name = "Value density descending";

    if (strategy == "max_value_first") {
        rule_name = "Max value first";
        std::sort(sorted_items.begin(), sorted_items.end(), [](const KnapsackItem& a, const KnapsackItem& b) {
            if (a.value != b.value) return a.value > b.value;
            return a.id < b.id;
        });
    } else if (strategy == "min_weight_first") {
        rule_name = "Min weight first";
        std::sort(sorted_items.begin(), sorted_items.end(), [](const KnapsackItem& a, const KnapsackItem& b) {
            if (a.weight != b.weight) return a.weight < b.weight;
            return a.id < b.id;
        });
    } else {
        // Default: exact density descending via cross-multiplication (no float epsilon)
        std::sort(sorted_items.begin(), sorted_items.end(), [](const KnapsackItem& a, const KnapsackItem& b) {
            int cmp = compare_ratio_exact(a, b);
            if (cmp != 0) return cmp > 0;
            return a.id < b.id;
        });
    }

    double rem_capacity = inst.capacity;
    double total_val = 0.0;
    std::vector<int64_t> selected_ids;

    for (size_t i = 0; i < sorted_items.size(); ++i) {
        if (rem_capacity <= 0.0) break;

        const auto& itm = sorted_items[i];
        core::DecisionStep step;
        step.step_index = i;
        step.state_before = "Remaining capacity: " + std::to_string(rem_capacity);
        step.heuristic_rule = rule_name;

        core::CandidateChoice choice;
        choice.identifier = "Item " + std::to_string(itm.id) + " (v=" + std::to_string(itm.value) + ", w=" + std::to_string(itm.weight) + ")";
        choice.heuristic_score = itm.density();
        choice.feasible = true;

        if (itm.weight <= rem_capacity) {
            rem_capacity -= itm.weight;
            total_val += itm.value;
            selected_ids.push_back(itm.id);
            choice.notes = "100% included";
            step.action_description = "Selected 100% of " + choice.identifier;
        } else {
            double fraction = rem_capacity / itm.weight;
            total_val += itm.value * fraction;
            selected_ids.push_back(itm.id);
            choice.notes = "Fractional tail included (" + std::to_string(fraction * 100.0) + "%)";
            step.action_description = "Selected " + std::to_string(fraction * 100.0) + "% of " + choice.identifier;
            rem_capacity = 0.0;
        }

        step.candidates_considered.push_back(choice);
        step.state_after = "Remaining capacity: " + std::to_string(rem_capacity);
        step.cumulative_objective = total_val;
        result.trace.add_step(step);
    }

    const auto end_time = std::chrono::steady_clock::now();
    result.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end_time - start_time).count();
    result.metrics.states_evaluated = result.trace.size();

    result.feasible = true;
    result.objective_value = total_val;
    result.items_selected = selected_ids;

    std::ostringstream oss;
    oss << "Total fractional value: " << total_val << ", used capacity: " << (inst.capacity - rem_capacity) << "/" << inst.capacity;
    result.solution_description = oss.str();

    return result;
}

core::OracleResult FractionalKnapsackProblem::solve_exact_lp(const FractionalKnapsackInstance& inst) {
    const auto start_time = std::chrono::steady_clock::now();
    core::OracleResult result;
    result.confidence = core::OracleConfidence::EXACT;
    result.oracle_method = "Linear-Time Weighted-Median Lagrangian + LP Duality Certificate O(N)";

    if (!is_valid_instance(inst)) {
        result.optimal_value = 0.0;
        result.solution_description = "Invalid Fractional Knapsack instance.";
        return result;
    }

    const size_t N = inst.items.size();
    double total_weight = 0.0;
    double total_value = 0.0;
    bool all_int = is_exact_uint48(inst.capacity);
    for (const auto& itm : inst.items) {
        total_weight += itm.weight;
        total_value += itm.value;
        if (!is_exact_uint48(itm.value) || !is_exact_uint48(itm.weight)) {
            all_int = false;
        }
    }

    double lambda_num = 0.0;
    double lambda_den = 1.0;
    double primal_value = 0.0;
    std::vector<int64_t> selected_ids;
    std::vector<bool> taken_whole(N, false);
    ptrdiff_t frac_idx = -1;
    double frac_weight_used = 0.0;
    uint64_t states_count = 0;

    if (total_weight <= inst.capacity) {
        // Capacity is non-binding: Lagrangian multiplier lambda* = 0
        states_count = N;
        primal_value = total_value;
        for (size_t i = 0; i < N; ++i) {
            taken_whole[i] = true;
            selected_ids.push_back(inst.items[i].id);
        }
    } else {
        // Linear-time weighted-median / Lagrangian-threshold search (no sorting)
        std::vector<size_t> active(N);
        for (size_t i = 0; i < N; ++i) active[i] = i;

        double rem_cap = inst.capacity;
        double acc_val = 0.0;

        while (!active.empty()) {
            std::vector<size_t> scratch = active;
            size_t pivot_idx = select_kth_by_ratio(inst.items, scratch, scratch.size() / 2);
            const KnapsackItem& pivot = inst.items[pivot_idx];

            std::vector<size_t> higher, equal, lower;
            double w_higher = 0.0, v_higher = 0.0;
            double w_equal = 0.0;

            for (size_t idx : active) {
                ++states_count;
                int cmp = compare_ratio_exact(inst.items[idx], pivot);
                if (cmp > 0) {
                    higher.push_back(idx);
                    w_higher += inst.items[idx].weight;
                    v_higher += inst.items[idx].value;
                } else if (cmp == 0) {
                    equal.push_back(idx);
                    w_equal += inst.items[idx].weight;
                } else {
                    lower.push_back(idx);
                }
            }

            if (w_higher > rem_cap) {
                active = std::move(higher);
            } else if (w_higher + w_equal >= rem_cap) {
                // Threshold multiplier lambda* = pivot.value / pivot.weight found
                lambda_num = pivot.value;
                lambda_den = pivot.weight;
                for (size_t idx : higher) {
                    taken_whole[idx] = true;
                    selected_ids.push_back(inst.items[idx].id);
                }
                acc_val += v_higher;
                double left = rem_cap - w_higher;
                for (size_t idx : equal) {
                    if (left <= 0.0) break;
                    if (inst.items[idx].weight <= left) {
                        taken_whole[idx] = true;
                        selected_ids.push_back(inst.items[idx].id);
                        acc_val += inst.items[idx].value;
                        left -= inst.items[idx].weight;
                    } else {
                        frac_idx = static_cast<ptrdiff_t>(idx);
                        frac_weight_used = left;
                        selected_ids.push_back(inst.items[idx].id);
                        acc_val += inst.items[idx].value * (left / inst.items[idx].weight);
                        left = 0.0;
                    }
                }
                primal_value = acc_val;
                break;
            } else {
                // All higher and equal items belong strictly above the optimal threshold
                for (size_t idx : higher) {
                    taken_whole[idx] = true;
                    selected_ids.push_back(inst.items[idx].id);
                }
                for (size_t idx : equal) {
                    taken_whole[idx] = true;
                    selected_ids.push_back(inst.items[idx].id);
                    acc_val += inst.items[idx].value;
                }
                acc_val += v_higher;
                rem_cap -= (w_higher + w_equal);
                active = std::move(lower);
            }
        }
    }

    // Independent LP-Duality Certificate: D(lambda*) = lambda* * C + sum_i max(0, v_i - lambda* * w_i)
    bool duality_certified = false;
    double dual_value = 0.0;

    if (all_int) {
        // Exact integer arithmetic scaled by p_den = lambda_den (> 0):
        // p_den * D(lambda*) = p_num * C + sum_i max(0, v_i * p_den - p_num * w_i)
        // p_den * P          = p_den * sum_{whole} v_i + (frac_idx >= 0 ? p_num * frac_weight_used : 0)
        // Note: on the fractional item (and any equal-ratio item), v_i * p_den == p_num * w_i.
        uint64_t p_num = static_cast<uint64_t>(lambda_num);
        uint64_t p_den = static_cast<uint64_t>(lambda_den);
        uint64_t cap_u = static_cast<uint64_t>(inst.capacity);

        U128 dual_scaled = U128::mul64(p_num, cap_u);
        for (size_t i = 0; i < N; ++i) {
            uint64_t vi = static_cast<uint64_t>(inst.items[i].value);
            uint64_t wi = static_cast<uint64_t>(inst.items[i].weight);
            U128 lhs = U128::mul64(vi, p_den);
            U128 rhs = U128::mul64(p_num, wi);
            if (rhs < lhs) {
                // lhs - rhs
                uint64_t borrow = (lhs.lo < rhs.lo) ? 1ULL : 0ULL;
                U128 diff{lhs.hi - rhs.hi - borrow, lhs.lo - rhs.lo};
                dual_scaled = U128::add(dual_scaled, diff);
            }
        }

        U128 primal_scaled{0, 0};
        uint64_t whole_val_sum = 0;
        for (size_t i = 0; i < N; ++i) {
            if (taken_whole[i]) {
                whole_val_sum += static_cast<uint64_t>(inst.items[i].value);
            }
        }
        primal_scaled = U128::mul64(whole_val_sum, p_den);
        if (frac_idx >= 0) {
            uint64_t fw = static_cast<uint64_t>(frac_weight_used);
            U128 f_num = U128::mul64(p_num, fw);
            primal_scaled = U128::add(primal_scaled, f_num);
            long double f_ld = (static_cast<long double>(f_num.hi) * 18446744073709551616.0L +
                                static_cast<long double>(f_num.lo)) /
                               static_cast<long double>(p_den);
            primal_value = static_cast<double>(static_cast<long double>(whole_val_sum) + f_ld);
        } else {
            primal_value = static_cast<double>(whole_val_sum);
        }

        duality_certified = (primal_scaled == dual_scaled);
        dual_value = primal_value; // equal when certified
        if (!duality_certified) {
            // Compute approximate double dual if mismatch ever occurred
            long double ld_dual = (static_cast<long double>(p_num) * cap_u) / p_den;
            for (const auto& itm : inst.items) {
                long double slack = itm.value - (static_cast<long double>(p_num) / p_den) * itm.weight;
                if (slack > 0) ld_dual += slack;
            }
            dual_value = static_cast<double>(ld_dual);
        }
    } else {
        long double lambda = static_cast<long double>(lambda_num) / static_cast<long double>(lambda_den);
        long double ld_dual = lambda * static_cast<long double>(inst.capacity);
        for (const auto& itm : inst.items) {
            long double slack = static_cast<long double>(itm.value) - lambda * static_cast<long double>(itm.weight);
            if (slack > 0.0L) ld_dual += slack;
        }
        dual_value = static_cast<double>(ld_dual);
        duality_certified = (compare_product_exact(primal_value, 1.0, dual_value, 1.0) == 0) ||
                            (std::abs(primal_value - dual_value) <= 1e-12 * std::max(1.0, std::abs(dual_value)));
    }

    if (!duality_certified) {
        result.confidence = core::OracleConfidence::APPROXIMATION;
    }

    const auto end_time = std::chrono::steady_clock::now();
    result.metrics.execution_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end_time - start_time).count();
    result.metrics.states_evaluated = states_count;

    result.optimal_value = primal_value;
    result.items_selected = selected_ids;

    std::ostringstream oss;
    oss << "Exact LP Primal=" << primal_value
        << ", Dual=" << dual_value
        << " (lambda*=" << lambda_num << "/" << lambda_den
        << ", duality_certified=" << (duality_certified ? "true" : "false") << ")";
    result.solution_description = oss.str();

    return result;
}

} // namespace greedybreaker::problems
