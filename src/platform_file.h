#pragma once

#include <filesystem>
#include <string>

namespace personal_ai {

bool replace_file_windows(
    const std::filesystem::path& temporary,
    const std::filesystem::path& destination,
    std::string& error);

}
