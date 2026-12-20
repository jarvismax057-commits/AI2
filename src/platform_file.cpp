#include "platform_file.h"

#ifdef _WIN32
#include <windows.h>
#include <system_error>
#endif

namespace personal_ai {

bool replace_file_windows(
    const std::filesystem::path& temporary,
    const std::filesystem::path& destination,
    std::string& error) {
#ifdef _WIN32
    if (MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0) {
        return true;
    }
    const auto code = std::error_code(static_cast<int>(GetLastError()), std::system_category());
    error = code.message();
    return false;
#else
    (void)temporary;
    (void)destination;
    error = "Windows file replacement is unavailable on this platform";
    return false;
#endif
}

}
