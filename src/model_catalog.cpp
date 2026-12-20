#include "personal_ai/model_catalog.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <system_error>

namespace personal_ai {

Result<ModelInfo> ModelCatalog::validate_gguf(const std::filesystem::path& path) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error) || error) {
        return Result<ModelInfo>::from_error("Model path is not a regular file");
    }
    const auto size = std::filesystem::file_size(path, error);
    if (error || size < 24) {
        return Result<ModelInfo>::from_error("GGUF file is too small or unreadable");
    }
    std::ifstream input(path, std::ios::binary);
    std::array<unsigned char, 24> header{};
    input.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
    if (input.gcount() != static_cast<std::streamsize>(header.size())) {
        return Result<ModelInfo>::from_error("Could not read GGUF header");
    }
    const std::array<unsigned char, 4> magic = {0x47, 0x47, 0x55, 0x46};
    if (!std::equal(magic.begin(), magic.end(), header.begin())) {
        return Result<ModelInfo>::from_error("File does not have a GGUF header");
    }
    const std::uint32_t version =
        static_cast<std::uint32_t>(header[4]) |
        (static_cast<std::uint32_t>(header[5]) << 8) |
        (static_cast<std::uint32_t>(header[6]) << 16) |
        (static_cast<std::uint32_t>(header[7]) << 24);
    if (version == 0) {
        return Result<ModelInfo>::from_error("GGUF header has an invalid format version");
    }
    ModelInfo info;
    info.path = path;
    info.size_bytes = size;
    info.format_version = version;
    return Result<ModelInfo>::from_value(std::move(info));
}

Result<std::vector<ModelInfo>> ModelCatalog::discover(const std::filesystem::path& directory) {
    std::error_code error;
    if (!std::filesystem::is_directory(directory, error) || error) {
        return Result<std::vector<ModelInfo>>::from_error("Model directory does not exist or is not a directory");
    }
    std::vector<ModelInfo> models;
    std::filesystem::directory_iterator iterator(directory, error);
    if (error) {
        return Result<std::vector<ModelInfo>>::from_error("Could not open model directory: " + error.message());
    }
    const std::filesystem::directory_iterator end;
    while (iterator != end) {
        const auto entry = *iterator;
        std::error_code entry_error;
        if (entry.is_regular_file(entry_error) && !entry_error) {
            auto extension = entry.path().extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char character) {
                return static_cast<char>(std::tolower(character));
            });
            if (extension == ".gguf") {
                auto valid = validate_gguf(entry.path());
                if (valid.ok()) {
                    models.push_back(valid.get());
                }
            }
        }
        iterator.increment(error);
        if (error) {
            return Result<std::vector<ModelInfo>>::from_error("Could not enumerate model directory: " + error.message());
        }
    }
    std::sort(models.begin(), models.end(), [](const ModelInfo& left, const ModelInfo& right) {
        return left.path.string() < right.path.string();
    });
    return Result<std::vector<ModelInfo>>::from_value(std::move(models));
}

}
