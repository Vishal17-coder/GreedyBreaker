#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace greedybreaker::core {

/// Compute lowercase hexadecimal FIPS 180-4 SHA-256 digest of raw input bytes.
[[nodiscard]] std::string sha256_hex(std::string_view input);

/// Format a floating-point value canonically across C++ and Java implementations.
[[nodiscard]] std::string format_canonical_double(double value);

/// Serialize any JSON value with sorted keys, zero whitespace, and normalized numbers.
[[nodiscard]] std::string canonical_json(const nlohmann::json& j);

} // namespace greedybreaker::core
