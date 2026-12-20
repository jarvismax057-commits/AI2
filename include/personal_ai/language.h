#pragma once

#include "personal_ai/result.h"
#include "personal_ai/voice.h"

#include <string>
#include <vector>

namespace personal_ai {

struct LanguageCapability {
    std::string code;
    bool generation = false;
    bool recognition = false;
    bool synthesis = false;
};

class LanguageService {
public:
    static Result<std::string> detect(const std::string& text);
    static std::vector<LanguageCapability> capabilities(
        const std::vector<std::string>& model_languages,
        const VoiceCapabilities& voice,
        const std::string& preferred_language);
};

}
