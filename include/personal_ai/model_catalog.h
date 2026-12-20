#pragma once

#include "personal_ai/result.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace personal_ai {

struct ModelInfo {
    std::filesystem::path path;
    std::uintmax_t size_bytes = 0;
    std::uint32_t format_version = 0;
};

class ModelCatalog {
public:
    static Result<ModelInfo> validate_gguf(const std::filesystem::path& path);
    static Result<std::vector<ModelInfo>> discover(const std::filesystem::path& directory);
};

}
