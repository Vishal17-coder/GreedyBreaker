#include "greedybreaker/certifiers/certifiers.hpp"

#include <algorithm>
#include <bit>
#include <numeric>
#include <random>

namespace greedybreaker::certifiers {

namespace {
constexpr int kMaxGroundSet = 12;
constexpr int kMaxWeightTrials = 200;

std::vector<int> mask_to_elements(uint32_t mask, int n) {
    std::vector<int> elems;
    for (int i = 0; i < n; ++i) {
        if ((mask & (1U << i)) != 0U) {
            elems.push_back(i);
        }
    }
    return elems;
}

std::pair<std::vector<int>, int64_t> run_greedy_max_weight(
    int n,
    const std::vector<uint8_t>& is_indep,
    const std::vector<int64_t>& weights)
{
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return weights[a] > weights[b];
    });

    uint32_t cur_mask = 0;
    std::vector<int> picked;
    int64_t total = 0;
    for (int idx : order) {
        uint32_t next_mask = cur_mask | (1U << idx);
        if (is_indep[next_mask] != 0) {
            cur_mask = next_mask;
            picked.push_back(idx);
            total += weights[idx];
        }
    }
    std::sort(picked.begin(), picked.end());
    return {picked, total};
}

std::pair<std::vector<int>, int64_t> run_brute_force_max_weight(
    int n,
    const std::vector<uint8_t>& is_indep,
    const std::vector<int64_t>& weights)
{
    uint32_t best_mask = 0;
    int64_t best_val = std::numeric_limits<int64_t>::min();
    const uint32_t limit = 1U << n;
    for (uint32_t mask = 0; mask < limit; ++mask) {
        if (is_indep[mask] == 0) continue;
        int64_t sum = 0;
        for (int i = 0; i < n; ++i) {
            if ((mask & (1U << i)) != 0U) {
                sum += weights[i];
            }
        }
        if (sum > best_val) {
            best_val = sum;
            best_mask = mask;
        }
    }
    return {mask_to_elements(best_mask, n), best_val == std::numeric_limits<int64_t>::min() ? 0 : best_val};
}

bool build_preset(
    const std::string& preset,
    int& n_out,
    std::vector<std::string>& labels_out,
    std::vector<std::vector<int>>& indep_out)
{
    indep_out.clear();
    labels_out.clear();
    if (preset == "uniform") {
        // Uniform Matroid U_{2,4}
        n_out = 4;
        labels_out = {"e0", "e1", "e2", "e3"};
        for (uint32_t m = 0; m < (1U << 4); ++m) {
            if (std::popcount(m) <= 2) indep_out.push_back(mask_to_elements(m, 4));
        }
        return true;
    }
    if (preset == "partition") {
        // Partition matroid: {e0, e1} <= 1 and {e2, e3} <= 1
        n_out = 4;
        labels_out = {"A1", "A2", "B1", "B2"};
        for (uint32_t m = 0; m < (1U << 4); ++m) {
            int p1 = std::popcount(m & 0b0011U);
            int p2 = std::popcount(m & 0b1100U);
            if (p1 <= 1 && p2 <= 1) indep_out.push_back(mask_to_elements(m, 4));
        }
        return true;
    }
    if (preset == "graphic_k4") {
        // Graphic matroid of K4 (vertices 0..3, 6 edges)
        n_out = 6;
        labels_out = {"(0,1)", "(0,2)", "(0,3)", "(1,2)", "(1,3)", "(2,3)"};
        const int u[6] = {0, 0, 0, 1, 1, 2};
        const int v[6] = {1, 2, 3, 2, 3, 3};
        for (uint32_t m = 0; m < (1U << 6); ++m) {
            int parent[4] = {0, 1, 2, 3};
            auto find_p = [&](int x) {
                while (parent[x] != x) x = parent[x];
                return x;
            };
            bool acyclic = true;
            for (int e = 0; e < 6; ++e) {
                if ((m & (1U << e)) == 0U) continue;
                int ru = find_p(u[e]);
                int rv = find_p(v[e]);
                if (ru == rv) {
                    acyclic = false;
                    break;
                }
                parent[ru] = rv;
            }
            if (acyclic) indep_out.push_back(mask_to_elements(m, 6));
        }
        return true;
    }
    if (preset == "path3_matchings") {
        // Matchings on 3-edge path e1(0)-e2(1)-e3(2)
        n_out = 3;
        labels_out = {"e1", "e2", "e3"};
        indep_out = {{}, {0}, {1}, {2}, {0, 2}};
        return true;
    }
    return false;
}

} // namespace

MatroidCertifyResult certify_matroid_system(const MatroidCertifyRequest& req) {
    MatroidCertifyResult res;
    int n = req.ground_set_size;
    std::vector<std::vector<int>> sets = req.independent_sets;
    std::vector<std::string> labels = req.labels;

    if (!req.preset.empty()) {
        if (!build_preset(req.preset, n, labels, sets)) {
            res.valid = false;
            res.error_message = "Unknown matroid preset: " + req.preset;
            return res;
        }
        res.preset = req.preset;
    } else {
        if (n <= 0 || n > kMaxGroundSet) {
            res.valid = false;
            res.error_message = "ground_set_size must be in [1, 12]";
            return res;
        }
        if (labels.empty()) {
            for (int i = 0; i < n; ++i) {
                labels.push_back("e" + std::to_string(i));
            }
        } else if (static_cast<int>(labels.size()) != n) {
            res.valid = false;
            res.error_message = "labels length must match ground_set_size";
            return res;
        }
    }

    const uint32_t mask_limit = 1U << n;
    std::vector<uint8_t> is_indep(mask_limit, 0);
    int distinct_count = 0;
    for (const auto& s : sets) {
        uint32_t m = 0;
        for (int idx : s) {
            if (idx < 0 || idx >= n) {
                res.valid = false;
                res.error_message = "Independent set element index out of bounds [0, n-1]";
                return res;
            }
            m |= (1U << idx);
        }
        if (is_indep[m] == 0) {
            is_indep[m] = 1;
            ++distinct_count;
        }
    }

    res.ground_set_size = n;
    res.labels = std::move(labels);
    res.independent_set_count = distinct_count;

    // 1. Non-empty axiom ({} in I)
    res.axiom_non_empty = (is_indep[0] != 0);

    // 2. Hereditary axiom (B in I, A subset B => A in I)
    res.axiom_hereditary = true;
    uint32_t hered_missing_a = 0;
    uint32_t hered_b = 0;
    for (uint32_t m = 1; m < mask_limit; ++m) {
        if (is_indep[m] == 0) continue;
        for (int i = 0; i < n; ++i) {
            if ((m & (1U << i)) != 0U) {
                uint32_t sub = m & ~(1U << i);
                if (is_indep[sub] == 0) {
                    res.axiom_hereditary = false;
                    hered_missing_a = sub;
                    hered_b = m;
                    break;
                }
            }
        }
        if (!res.axiom_hereditary) break;
    }

    // 3. Exchange axiom (A, B in I, |A| < |B| => exists x in B\A s.t. A U {x} in I)
    res.axiom_exchange = true;
    uint32_t ex_a = 0;
    uint32_t ex_b = 0;
    int best_pair_size = std::numeric_limits<int>::max();
    for (uint32_t a = 0; a < mask_limit; ++a) {
        if (is_indep[a] == 0) continue;
        int pop_a = std::popcount(a);
        for (uint32_t b = 1; b < mask_limit; ++b) {
            if (is_indep[b] == 0) continue;
            int pop_b = std::popcount(b);
            if (pop_a >= pop_b) continue;
            uint32_t diff = b & ~a;
            bool ok = false;
            for (int x = 0; x < n; ++x) {
                if ((diff & (1U << x)) != 0U && is_indep[a | (1U << x)] != 0) {
                    ok = true;
                    break;
                }
            }
            if (!ok) {
                res.axiom_exchange = false;
                if (pop_a + pop_b < best_pair_size) {
                    best_pair_size = pop_a + pop_b;
                    ex_a = a;
                    ex_b = b;
                }
            }
        }
    }

    if (res.axiom_non_empty && res.axiom_hereditary && res.axiom_exchange) {
        res.verdict = "MATROID";
        res.axiom_violated = "NONE";
        int trials = std::clamp(req.weight_trials, 1, kMaxWeightTrials);
        std::mt19937_64 rng(req.seed);
        std::uniform_int_distribution<int64_t> dist(1, 1000);
        res.all_trials_matched = true;
        for (int t = 0; t < trials; ++t) {
            std::vector<int64_t> w(n);
            for (int i = 0; i < n; ++i) w[i] = dist(rng);
            auto [g_set, g_val] = run_greedy_max_weight(n, is_indep, w);
            auto [o_set, o_val] = run_brute_force_max_weight(n, is_indep, w);
            bool eq = (g_val == o_val);
            if (!eq) res.all_trials_matched = false;
            res.random_weight_trials.push_back(MatroidTrialSummary{t, w, g_set, o_set, g_val, o_val, eq});
        }
        return res;
    }

    res.verdict = "NOT_MATROID";
    if (!res.axiom_non_empty) {
        res.axiom_violated = "NON_EMPTY";
        res.witness_a = {};
        res.witness_b = {};
        res.witness_weights.assign(n, 1);
        auto [g_set, g_val] = run_greedy_max_weight(n, is_indep, res.witness_weights);
        auto [o_set, o_val] = run_brute_force_max_weight(n, is_indep, res.witness_weights);
        res.witness_greedy_set = g_set;
        res.witness_greedy_value = g_val;
        res.witness_optimal_set = o_set;
        res.witness_optimal_value = o_val;
    } else if (!res.axiom_hereditary) {
        res.axiom_violated = "HEREDITARY";
        res.witness_a = mask_to_elements(hered_missing_a, n);
        res.witness_b = mask_to_elements(hered_b, n);
        res.witness_weights.assign(n, 0);
        for (int i = 0; i < n; ++i) {
            if ((hered_b & (1U << i)) != 0U) res.witness_weights[i] = 1;
        }
        auto [g_set, g_val] = run_greedy_max_weight(n, is_indep, res.witness_weights);
        auto [o_set, o_val] = run_brute_force_max_weight(n, is_indep, res.witness_weights);
        res.witness_greedy_set = g_set;
        res.witness_greedy_value = g_val;
        res.witness_optimal_set = o_set;
        res.witness_optimal_value = o_val;
    } else {
        // Constructive exchange-violation witness weighting: k+2 on A, k+1 on B\A, 0 elsewhere
        res.axiom_violated = "EXCHANGE";
        res.witness_a = mask_to_elements(ex_a, n);
        res.witness_b = mask_to_elements(ex_b, n);
        int64_t k = static_cast<int64_t>(res.witness_a.size());
        res.witness_weights.assign(n, 0);
        for (int i = 0; i < n; ++i) {
            bool in_a = (ex_a & (1U << i)) != 0U;
            bool in_b = (ex_b & (1U << i)) != 0U;
            if (in_a) {
                res.witness_weights[i] = k + 2;
            } else if (in_b) {
                res.witness_weights[i] = k + 1;
            }
        }
        auto [g_set, g_val] = run_greedy_max_weight(n, is_indep, res.witness_weights);
        auto [o_set, o_val] = run_brute_force_max_weight(n, is_indep, res.witness_weights);
        res.witness_greedy_set = g_set;
        res.witness_greedy_value = g_val;
        res.witness_optimal_set = o_set;
        res.witness_optimal_value = o_val;
    }
    return res;
}

nlohmann::json to_json_result(const MatroidCertifyResult& r) {
    nlohmann::json trials_json = nlohmann::json::array();
    // Cap returned trial details at 25 to keep payloads concise
    size_t limit = std::min<size_t>(r.random_weight_trials.size(), 25);
    for (size_t i = 0; i < limit; ++i) {
        const auto& t = r.random_weight_trials[i];
        trials_json.push_back({
            {"trial_index", t.trial_index},
            {"weights", t.weights},
            {"greedy_set", t.greedy_set},
            {"optimal_set", t.optimal_set},
            {"greedy_value", t.greedy_value},
            {"optimal_value", t.optimal_value},
            {"matched", t.matched}
        });
    }

    return nlohmann::json{
        {"schema_version", "2.0"},
        {"command", "certify_matroid"},
        {"preset", r.preset},
        {"ground_set_size", r.ground_set_size},
        {"labels", r.labels},
        {"independent_set_count", r.independent_set_count},
        {"verdict", r.verdict},
        {"axiom_non_empty", r.axiom_non_empty},
        {"axiom_hereditary", r.axiom_hereditary},
        {"axiom_exchange", r.axiom_exchange},
        {"axiom_violated", r.axiom_violated},
        {"violating_pair", {
            {"a", r.witness_a},
            {"b", r.witness_b},
            {"k", static_cast<int>(r.witness_a.size())}
        }},
        {"witness_weights", r.witness_weights},
        {"greedy_result", {
            {"selected", r.witness_greedy_set},
            {"value", r.witness_greedy_value}
        }},
        {"optimal_result", {
            {"selected", r.witness_optimal_set},
            {"value", r.witness_optimal_value}
        }},
        {"random_weight_trials_count", static_cast<int>(r.random_weight_trials.size())},
        {"all_trials_matched", r.all_trials_matched},
        {"random_weight_trials", trials_json},
        {"theorem", r.theorem}
    };
}

} // namespace greedybreaker::certifiers
