#pragma once

#include <nlohmann/json.hpp>

namespace greedybreaker::cli {

struct CommandResponse {
    int exit_code{0};
    nlohmann::json payload;
};

[[nodiscard]] CommandResponse dispatch_command(const nlohmann::json& req_json);

} // namespace greedybreaker::cli
