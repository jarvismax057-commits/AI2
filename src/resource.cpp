#include "personal_ai/resource.h"

#include <fstream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace personal_ai {

Result<ResourceSnapshot> ResourceMonitor::snapshot() {
    ResourceSnapshot result;
#ifdef _WIN32
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (!GlobalMemoryStatusEx(&status)) return Result<ResourceSnapshot>::from_error("Could not query Windows memory status");
    result.total_bytes = status.ullTotalPhys;
    result.available_bytes = status.ullAvailPhys;
#else
    std::ifstream input("/proc/meminfo");
    if (!input) return Result<ResourceSnapshot>::from_error("Could not read /proc/meminfo");
    std::uint64_t total_kib = 0;
    std::uint64_t available_kib = 0;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream parser(line);
        std::string key;
        std::uint64_t value = 0;
        std::string unit;
        parser >> key >> value >> unit;
        if (key == "MemTotal:") total_kib = value;
        else if (key == "MemAvailable:") available_kib = value;
    }
    if (total_kib == 0 || available_kib == 0) return Result<ResourceSnapshot>::from_error("Memory information is incomplete");
    result.total_bytes = total_kib * 1024;
    result.available_bytes = available_kib * 1024;
#endif
    result.used_bytes = result.total_bytes - result.available_bytes;
    return Result<ResourceSnapshot>::from_value(result);
}

}
