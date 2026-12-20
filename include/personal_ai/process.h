#pragma once

#include "personal_ai/result.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace personal_ai {

struct ProcessResult {
    int exit_code = -1;
    std::string output;
    std::string error;
};

class ProcessRunner {
public:
    static Result<ProcessResult> run(
        const std::filesystem::path& executable,
        const std::vector<std::string>& arguments,
        const std::string& input = {},
        int timeout_ms = 30000,
        const std::function<bool()>& cancelled = {});

    static Result<std::filesystem::path> find_executable(const std::string& name);
};

}
