#include "greedybreaker/search/search_space.hpp"
#include <algorithm>
#include <cmath>

namespace greedybreaker::search {

static uint64_t nCr(uint64_t n, uint64_t r) {
    constexpr uint64_t kCap = 1'000'000'000'000ULL;
    if (r > n) return 0;
    if (r == 0 || r == n) return 1;
    if (r > n / 2) r = n - r;
    uint64_t res = 1;
    for (uint64_t i = 1; i <= r; ++i) {
        // Safe long double step check (avoids integer division truncation bug from (kCap / (n-i+1)) * i)
        long double next = (static_cast<long double>(res) * static_cast<long double>(n - i + 1)) / static_cast<long double>(i);
        if (next >= static_cast<long double>(kCap)) return kCap;
        res = static_cast<uint64_t>(next + 0.5L);
    }
    return res;
}

uint64_t CoinChangeSearchSpace::estimate_cardinality() const noexcept {
    constexpr uint64_t kCap = 1'000'000'000'000ULL;
    uint64_t span_d = static_cast<uint64_t>(std::max(int64_t{0}, denomination_range.span()));
    uint64_t span_t = static_cast<uint64_t>(std::max(int64_t{0}, target_range.span()));
    uint64_t total_coin_combos = 0;

    for (int64_t k = denomination_count.min; k <= denomination_count.max; ++k) {
        if (k > 0 && span_d >= static_cast<uint64_t>(k)) {
            uint64_t c = nCr(span_d, static_cast<uint64_t>(k));
            if (total_coin_combos + c >= kCap) {
                total_coin_combos = kCap;
                break;
            }
            total_coin_combos += c;
        }
    }
    if (span_t == 0 || total_coin_combos == 0) return 0;
    if (total_coin_combos > kCap / span_t) return kCap;
    return total_coin_combos * span_t;
}

constexpr uint64_t kCardinalityCap = 1'000'000'000'000ULL;

static uint64_t safe_mul_cap(uint64_t a, uint64_t b) noexcept {
    if (a == 0 || b == 0) return 0;
    if (a >= kCardinalityCap || b >= kCardinalityCap || a > kCardinalityCap / b) {
        return kCardinalityCap;
    }
    return a * b;
}

static uint64_t safe_add_cap(uint64_t a, uint64_t b) noexcept {
    if (a >= kCardinalityCap || b >= kCardinalityCap || a > kCardinalityCap - b) {
        return kCardinalityCap;
    }
    return a + b;
}

static uint64_t safe_pow_cap(uint64_t base, int64_t exp) noexcept {
    if (exp <= 0) return 1;
    if (base == 0) return 0;
    uint64_t result = 1;
    for (int64_t i = 0; i < exp; ++i) {
        result = safe_mul_cap(result, base);
        if (result >= kCardinalityCap) return kCardinalityCap;
    }
    return result;
}

uint64_t KnapsackSearchSpace::estimate_cardinality() const noexcept {
    uint64_t span_w = static_cast<uint64_t>(std::max(int64_t{0}, weight_range.span()));
    uint64_t span_v = static_cast<uint64_t>(std::max(int64_t{0}, value_range.span()));
    uint64_t span_c = static_cast<uint64_t>(std::max(int64_t{0}, capacity_range.span()));
    uint64_t item_pairs = safe_mul_cap(span_w, span_v);

    uint64_t total_configs = 0;
    for (int64_t n = item_count.min; n <= item_count.max; ++n) {
        total_configs = safe_add_cap(total_configs, safe_pow_cap(item_pairs, n));
    }
    return safe_mul_cap(total_configs, span_c);
}

uint64_t ActivitySelectionSearchSpace::estimate_cardinality() const noexcept {
    uint64_t span_t = static_cast<uint64_t>(std::max(int64_t{0}, time_range.span()));
    uint64_t span_d = static_cast<uint64_t>(std::max(int64_t{0}, duration_range.span()));
    uint64_t act_options = safe_mul_cap(span_t, span_d);

    uint64_t total = 0;
    for (int64_t n = activity_count.min; n <= activity_count.max; ++n) {
        total = safe_add_cap(total, safe_pow_cap(act_options, n));
    }
    return total;
}

uint64_t HuffmanCodingSearchSpace::estimate_cardinality() const noexcept {
    uint64_t span_f = static_cast<uint64_t>(std::max(int64_t{0}, frequency_range.span()));
    uint64_t total = 0;
    for (int64_t n = symbol_count.min; n <= symbol_count.max; ++n) {
        total = safe_add_cap(total, safe_pow_cap(span_f, n));
    }
    return total;
}

void to_json(nlohmann::json& j, const CoinChangeSearchSpace& s) {
    j = nlohmann::json{
        {"denomination_count", s.denomination_count},
        {"denomination_range", s.denomination_range},
        {"target_range", s.target_range}
    };
}

void from_json(const nlohmann::json& j, CoinChangeSearchSpace& s) {
    if (j.contains("denomination_count")) s.denomination_count = j.at("denomination_count").get<IntRange>();
    if (j.contains("denomination_range")) s.denomination_range = j.at("denomination_range").get<IntRange>();
    if (j.contains("target_range")) s.target_range = j.at("target_range").get<IntRange>();
}

void to_json(nlohmann::json& j, const KnapsackSearchSpace& s) {
    j = nlohmann::json{
        {"item_count", s.item_count},
        {"weight_range", s.weight_range},
        {"value_range", s.value_range},
        {"capacity_range", s.capacity_range}
    };
}

void from_json(const nlohmann::json& j, KnapsackSearchSpace& s) {
    if (j.contains("item_count")) s.item_count = j.at("item_count").get<IntRange>();
    if (j.contains("weight_range")) s.weight_range = j.at("weight_range").get<IntRange>();
    if (j.contains("value_range")) s.value_range = j.at("value_range").get<IntRange>();
    if (j.contains("capacity_range")) s.capacity_range = j.at("capacity_range").get<IntRange>();
}

void to_json(nlohmann::json& j, const ActivitySelectionSearchSpace& s) {
    j = nlohmann::json{
        {"activity_count", s.activity_count},
        {"time_range", s.time_range},
        {"duration_range", s.duration_range}
    };
}

void from_json(const nlohmann::json& j, ActivitySelectionSearchSpace& s) {
    if (j.contains("activity_count")) s.activity_count = j.at("activity_count").get<IntRange>();
    if (j.contains("time_range")) s.time_range = j.at("time_range").get<IntRange>();
    if (j.contains("duration_range")) s.duration_range = j.at("duration_range").get<IntRange>();
}

void to_json(nlohmann::json& j, const HuffmanCodingSearchSpace& s) {
    j = nlohmann::json{
        {"symbol_count", s.symbol_count},
        {"frequency_range", s.frequency_range}
    };
}

void from_json(const nlohmann::json& j, HuffmanCodingSearchSpace& s) {
    if (j.contains("symbol_count")) s.symbol_count = j.at("symbol_count").get<IntRange>();
    if (j.contains("frequency_range")) s.frequency_range = j.at("frequency_range").get<IntRange>();
}

uint64_t SetCoverSearchSpace::estimate_cardinality() const noexcept {
    uint64_t total = 0;
    for (int64_t u = universe_size.min; u <= universe_size.max; ++u) {
        if (u <= 0) continue;
        uint64_t per_subset = 0;
        for (int64_t k = subset_size_range.min; k <= subset_size_range.max; ++k) {
            if (k >= 1 && k <= u) {
                per_subset = safe_add_cap(per_subset, nCr(static_cast<uint64_t>(u), static_cast<uint64_t>(k)));
            }
        }
        if (per_subset == 0) continue;
        for (int64_t m = subset_count.min; m <= subset_count.max; ++m) {
            if (m <= 0) continue;
            // Matches stream_set_cover_tuples unordered multiset-with-replacement C(|pool| + m - 1, m)
            uint64_t ways = (per_subset >= kCardinalityCap)
                ? kCardinalityCap
                : nCr(per_subset + static_cast<uint64_t>(m) - 1ULL, static_cast<uint64_t>(m));
            total = safe_add_cap(total, ways);
        }
    }
    return total;
}

void to_json(nlohmann::json& j, const SetCoverSearchSpace& s) {
    j = nlohmann::json{
        {"universe_size", s.universe_size},
        {"subset_count", s.subset_count},
        {"subset_size_range", s.subset_size_range}
    };
}

void from_json(const nlohmann::json& j, SetCoverSearchSpace& s) {
    if (j.contains("universe_size")) s.universe_size = j.at("universe_size").get<IntRange>();
    if (j.contains("subset_count")) s.subset_count = j.at("subset_count").get<IntRange>();
    if (j.contains("subset_size_range")) s.subset_size_range = j.at("subset_size_range").get<IntRange>();
}

uint64_t BinPackingSearchSpace::estimate_cardinality() const noexcept {
    uint64_t total = 0;
    for (int64_t cap = capacity_range.min; cap <= capacity_range.max; ++cap) {
        int64_t eff_max = std::min(size_range.max, cap);
        if (eff_max < size_range.min) continue;
        uint64_t span_s = static_cast<uint64_t>(eff_max - size_range.min) + 1ULL;
        for (int64_t n = item_count.min; n <= item_count.max; ++n) {
            total = safe_add_cap(total, safe_pow_cap(span_s, n));
        }
        if (total >= kCardinalityCap) return kCardinalityCap;
    }
    return total;
}

void to_json(nlohmann::json& j, const BinPackingSearchSpace& s) {
    j = nlohmann::json{
        {"item_count", s.item_count},
        {"size_range", s.size_range},
        {"capacity_range", s.capacity_range}
    };
}

void from_json(const nlohmann::json& j, BinPackingSearchSpace& s) {
    if (j.contains("item_count")) s.item_count = j.at("item_count").get<IntRange>();
    if (j.contains("size_range")) s.size_range = j.at("size_range").get<IntRange>();
    if (j.contains("capacity_range")) s.capacity_range = j.at("capacity_range").get<IntRange>();
}

} // namespace greedybreaker::search
