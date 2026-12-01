#include "greedybreaker/core/sha256.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <sstream>
#include <vector>

namespace greedybreaker::core {

namespace {

constexpr std::array<uint32_t, 64> kSha256Constants = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

[[nodiscard]] constexpr uint32_t rotr(uint32_t x, uint32_t n) noexcept {
    return (x >> n) | (x << (32U - n));
}

// Match Jackson ObjectMapper::writeValueAsString control-char escaping (uppercase \u00XX)
void write_canonical_string(const std::string& s, std::ostringstream& out) {
    static constexpr char kUpperHex[] = "0123456789ABCDEF";
    out << '"';
    for (unsigned char ch : s) {
        switch (ch) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (ch < 0x20U) {
                    out << "\\u00" << kUpperHex[(ch >> 4U) & 0x0FU] << kUpperHex[ch & 0x0FU];
                } else {
                    out << static_cast<char>(ch);
                }
                break;
        }
    }
    out << '"';
}

void write_canonical_json(const nlohmann::json& j, std::ostringstream& out) {
    if (j.is_null() || j.is_discarded() || j.is_binary()) {
        out << "null";
    } else if (j.is_boolean()) {
        out << (j.get<bool>() ? "true" : "false");
    } else if (j.is_number_integer()) {
        out << j.get<int64_t>();
    } else if (j.is_number_unsigned()) {
        out << j.get<uint64_t>();
    } else if (j.is_number_float()) {
        out << format_canonical_double(j.get<double>());
    } else if (j.is_string()) {
        write_canonical_string(j.get<std::string>(), out);
    } else if (j.is_array()) {
        out << '[';
        for (size_t i = 0; i < j.size(); ++i) {
            if (i > 0) out << ',';
            write_canonical_json(j[i], out);
        }
        out << ']';
    } else if (j.is_object()) {
        std::vector<std::string> keys;
        keys.reserve(j.size());
        for (auto it = j.begin(); it != j.end(); ++it) {
            keys.push_back(it.key());
        }
        std::sort(keys.begin(), keys.end());
        out << '{';
        for (size_t i = 0; i < keys.size(); ++i) {
            if (i > 0) out << ',';
            write_canonical_string(keys[i], out);
            out << ':';
            write_canonical_json(j.at(keys[i]), out);
        }
        out << '}';
    }
}

} // namespace

std::string sha256_hex(std::string_view input) {
    std::array<uint32_t, 8> state = {
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
    };

    const uint64_t bit_len = static_cast<uint64_t>(input.size()) * 8ULL;
    std::vector<uint8_t> padded(input.begin(), input.end());
    padded.push_back(0x80U);
    while ((padded.size() % 64U) != 56U) {
        padded.push_back(0x00U);
    }
    for (int shift = 56; shift >= 0; shift -= 8) {
        padded.push_back(static_cast<uint8_t>((bit_len >> shift) & 0xffULL));
    }

    std::array<uint32_t, 64> w{};
    for (size_t offset = 0; offset < padded.size(); offset += 64U) {
        for (size_t i = 0; i < 16; ++i) {
            size_t idx = offset + i * 4U;
            w[i] = (static_cast<uint32_t>(padded[idx]) << 24U) |
                   (static_cast<uint32_t>(padded[idx + 1]) << 16U) |
                   (static_cast<uint32_t>(padded[idx + 2]) << 8U) |
                   static_cast<uint32_t>(padded[idx + 3]);
        }
        for (size_t i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7U) ^ rotr(w[i - 15], 18U) ^ (w[i - 15] >> 3U);
            uint32_t s1 = rotr(w[i - 2], 17U) ^ rotr(w[i - 2], 19U) ^ (w[i - 2] >> 10U);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

        for (size_t i = 0; i < 64; ++i) {
            uint32_t s1 = rotr(e, 6U) ^ rotr(e, 11U) ^ rotr(e, 25U);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + s1 + ch + kSha256Constants[i] + w[i];
            uint32_t s0 = rotr(a, 2U) ^ rotr(a, 13U) ^ rotr(a, 22U);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = s0 + maj;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }

    static constexpr char kHex[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(64);
    for (uint32_t word : state) {
        for (int shift = 28; shift >= 0; shift -= 4) {
            hex.push_back(kHex[(word >> shift) & 0x0fU]);
        }
    }
    return hex;
}

std::string format_canonical_double(double value) {
    if (!std::isfinite(value)) {
        return "null";
    }
    if (std::abs(value) < 1e-12) {
        return "0";
    }
    if (std::abs(value) <= 9007199254740992.0 && std::floor(value) == value) {
        return std::to_string(static_cast<int64_t>(value));
    }
    double abs_v = std::abs(value);
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    if (abs_v >= 1e-5 && abs_v < 1e9) {
        oss << std::fixed << std::setprecision(9) << value;
        std::string s = oss.str();
        if (s.find('.') != std::string::npos) {
            while (!s.empty() && s.back() == '0') s.pop_back();
            if (!s.empty() && s.back() == '.') s.pop_back();
        }
        if (s == "-0") return "0";
        return s;
    }
    oss << std::scientific << std::setprecision(9) << value;
    std::string s = oss.str();
    auto e_pos = s.find('e');
    if (e_pos != std::string::npos) {
        std::string mant = s.substr(0, e_pos);
        if (mant.find('.') != std::string::npos) {
            while (!mant.empty() && mant.back() == '0') mant.pop_back();
            if (!mant.empty() && mant.back() == '.') mant.pop_back();
        }
        int exp_val = std::stoi(s.substr(e_pos + 1));
        return mant + "e" + std::to_string(exp_val);
    }
    return s;
}

std::string canonical_json(const nlohmann::json& j) {
    std::ostringstream out;
    write_canonical_json(j, out);
    return out.str();
}

} // namespace greedybreaker::core
