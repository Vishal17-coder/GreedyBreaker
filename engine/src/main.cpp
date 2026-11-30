#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <nlohmann/json.hpp>

#include "greedybreaker/core/error.hpp"
#include "greedybreaker/cli/command_router.hpp"

using namespace greedybreaker;

int main(int argc, char* argv[]) {
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(nullptr);

    if (argc >= 2 && (std::string(argv[1]) == "--version" || std::string(argv[1]) == "-v")) {
        nlohmann::json v_info{
            {"schema_version", "2.0"},
            {"engine", "GreedyBreaker Core"},
            {"version", "2.0.0"},
            {"standard", "C++20"},
            {"commands", {"search", "certify_coin", "certify_matroid"}},
            {"problems", {"coin_change", "knapsack_01", "activity_selection", "fractional_knapsack", "huffman_coding"}},
            {"modes", {"ANY", "SMALLEST", "WORST", "PROFILE"}},
            {"strategies", {"EXHAUSTIVE", "RANDOMIZED", "GUIDED", "HYBRID"}}
        };
        std::cout << v_info.dump(2) << std::endl;
        return 0;
    }

    std::string input_content;
    if (argc >= 3 && std::string(argv[1]) == "--config") {
        std::ifstream file(argv[2]);
        if (!file.is_open()) {
            nlohmann::json err{
                {"schema_version", "2.0"},
                {"status", "ERROR"},
                {"error_code", "INVALID_CONFIGURATION"},
                {"status_code", static_cast<int>(core::ErrorCode::INVALID_CONFIGURATION)},
                {"error", "Failed to open config file: " + std::string(argv[2])}
            };
            std::cerr << err.dump(2) << std::endl;
            return 1;
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        input_content = buffer.str();
    } else {
        std::stringstream buffer;
        buffer << std::cin.rdbuf();
        input_content = buffer.str();
    }

    if (input_content.empty()) {
        std::cout << "GreedyBreaker Engine v2.0.0 (Usage: greedybreaker_cli --config <path.json> or pass JSON via stdin)\n";
        return 0;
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
