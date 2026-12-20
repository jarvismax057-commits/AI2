#pragma once

#include "personal_ai/result.h"

#include <cstdint>

namespace personal_ai {

struct ResourceSnapshot {
    std::uint64_t total_bytes = 0;
    std::uint64_t available_bytes = 0;
    std::uint64_t used_bytes = 0;
    std::uint64_t process_used_bytes = 0;
};

class ResourceMonitor {
public:
    static Result<ResourceSnapshot> snapshot();
};

}
