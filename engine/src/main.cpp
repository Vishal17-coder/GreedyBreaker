#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>
#include <nlohmann/json.hpp>

#include "greedybreaker/core/error.hpp"
#include "greedybreaker/cli/command_router.hpp"

using namespace greedybreaker;

namespace {

constexpr size_t kMaxInputBytes = 16U * 1024U * 1024U; // 16 MiB hard input cap
constexpr size_t kMaxJsonNestingDepth = 128U;

bool read_bounded_stream(std::istream& in, size_t max_bytes, std::string& out) {
    out.clear();
    char chunk[8192];
    while (in.good()) {
        in.read(chunk, static_cast<std::streamsize>(sizeof(chunk)));
        std::streamsize got = in.gcount();
        if (got <= 0) break;
        if (out.size() + static_cast<size_t>(got) > max_bytes) {
            return false;
        }
        out.append(chunk, static_cast<size_t>(got));
    }
    return true;
}

bool check_json_depth(const std::string& json_text, size_t max_depth) noexcept {
    size_t depth = 0;
    bool in_string = false;
    bool escaped = false;
    for (unsigned char ch : json_text) {
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
            continue;
        }
        if (ch == '"') {
            in_string = true;
        } else if (ch == '{' || ch == '[') {
            ++depth;
            if (depth > max_depth) return false;
        } else if (ch == '}' || ch == ']') {
            if (depth > 0) --depth;
        }
    }
    return true;
}

int emit_config_error(const std::string& msg) {
    nlohmann::json err{
        {"schema_version", "2.0"},
        {"status", "ERROR"},
        {"error_code", "INVALID_CONFIGURATION"},
        {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
        {"error", msg}
    };
    std::cerr << err.dump(2) << std::endl;
    return 1;
}

} // namespace

int main(int argc, char* argv[]) {
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(nullptr);

    if (argc >= 2 && (std::string(argv[1]) == "--version" || std::string(argv[1]) == "-v")) {
        nlohmann::json v_info{
            {"schema_version", "2.0"},
            {"engine", "GreedyBreaker Core"},
            {"version", "2.0.0"},
            {"standard", "C++20"},
            {"commands", {"search", "certify_coin", "coin_audit", "repair_coin", "atm_audit", "certify_matroid", "ratio_hunt", "complexity_lab"}},
            {"problems", {"coin_change", "knapsack_01", "activity_selection", "fractional_knapsack", "huffman_coding", "set_cover", "bin_packing"}},
            {"modes", {"ANY", "SMALLEST", "WORST", "PROFILE"}},
            {"strategies", {"EXHAUSTIVE", "RANDOMIZED", "GUIDED", "HYBRID"}}
        };
        std::cout << v_info.dump(2) << std::endl;
        return 0;
    }

    std::string input_content;
    if (argc >= 2 && std::string(argv[1]) == "--config") {
        if (argc < 3 || std::string(argv[2]).empty()) {
            return emit_config_error("Missing path argument after --config");
        }
        std::error_code ec;
        std::filesystem::path cfg_path(argv[2]);
        if (!std::filesystem::is_regular_file(cfg_path, ec) || ec) {
            return emit_config_error("Config path is missing or not a regular file");
        }
        std::uintmax_t sz = std::filesystem::file_size(cfg_path, ec);
        if (!ec && sz > kMaxInputBytes) {
            return emit_config_error("Config file exceeds 16 MiB input size limit");
        }
        std::ifstream file(cfg_path, std::ios::binary);
        if (!file.is_open()) {
            return emit_config_error("Failed to open config file");
        }
        if (!read_bounded_stream(file, kMaxInputBytes, input_content)) {
            return emit_config_error("Config file exceeds 16 MiB input size limit");
        }
    } else {
        if (!read_bounded_stream(std::cin, kMaxInputBytes, input_content)) {
            return emit_config_error("Input JSON exceeds 16 MiB size limit");
        }
    }

    if (input_content.empty()) {
        std::cout << "GreedyBreaker Engine v2.0.0 (Usage: greedybreaker_cli --config <path.json> or pass JSON via stdin)\n";
        return 0;
    }

    if (!check_json_depth(input_content, kMaxJsonNestingDepth)) {
        return emit_config_error("JSON nesting depth exceeds maximum allowed limit (128)");
    }

    try {
        nlohmann::json req_json = nlohmann::json::parse(input_content);
        auto response = cli::dispatch_command(req_json);
        if (response.exit_code != 0) {
            std::cerr << response.payload.dump(2) << std::endl;
            return response.exit_code;
        }
        std::cout << response.payload.dump(2) << std::endl;
        return 0;
    } catch (const nlohmann::json::exception& e) {
        return emit_config_error(std::string("Malformed or invalid JSON input: ") + e.what());
    } catch (const std::exception& e) {
        nlohmann::json err{
            {"schema_version", "2.0"},
            {"status", "ERROR"},
            {"error_code", "INTERNAL_ERROR"},
            {"status_code", static_cast<int>(core::ErrorCode::INTERNAL_ERROR)},
            {"error", std::string("Engine exception: ") + e.what()}
        };
        std::cerr << err.dump(2) << std::endl;
        return 1;
    }
}
