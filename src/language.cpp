#include "personal_ai/language.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace personal_ai {

Result<std::string> LanguageService::detect(const std::string& text) {
    if (text.empty()) return Result<std::string>::from_error("Text is empty");
    bool cyrillic = false;
    bool han = false;
    bool kana = false;
    for (const unsigned char character : text) {
        if (character >= 0xD0) cyrillic = true;
        if (character >= 0xE4 && character <= 0xE9) han = true;
        if (character >= 0xE3 && character <= 0xE3) kana = true;
    }
    if (han) return Result<std::string>::from_value("zh");
    if (kana) return Result<std::string>::from_value("ja");
    if (cyrillic) return Result<std::string>::from_value("ru");

    std::istringstream input(text);
    std::string word;
    std::map<std::string, int> scores;
    const std::map<std::string, std::vector<std::string>> stop_words = {
        {"en", {"the", "and", "is", "you", "your", "hello", "what", "how"}},
        {"es", {"el", "la", "de", "y", "como", "hola", "que"}},
        {"fr", {"le", "la", "de", "et", "comment", "bonjour", "que"}},
        {"de", {"der", "die", "und", "wie", "hallo", "was"}},
        {"it", {"il", "lo", "di", "e", "come", "ciao", "che"}},
        {"pt", {"o", "a", "de", "e", "como", "ola", "que"}},
        {"nl", {"de", "het", "en", "hoe", "hallo", "wat"}},
    };
    while (input >> word) {
        std::string normalized;
        for (const unsigned char character : word) {
            if (std::isalpha(character)) normalized.push_back(static_cast<char>(std::tolower(character)));
        }
        for (const auto& entry : stop_words) {
            if (std::find(entry.second.begin(), entry.second.end(), normalized) != entry.second.end()) {
                scores[entry.first] += 1;
            }
        }
    }
    std::string best = "und";
    int best_score = 0;
    for (const auto& entry : scores) {
        if (entry.second > best_score) {
            best = entry.first;
            best_score = entry.second;
        }
    }
    return Result<std::string>::from_value(best);
}

std::vector<LanguageCapability> LanguageService::capabilities(
    const std::vector<std::string>& model_languages,
    const VoiceCapabilities& voice,
    const std::string& preferred_language) {
    std::vector<LanguageCapability> result;
    for (const auto& language : model_languages) {
        LanguageCapability capability;
        capability.code = language;
        capability.generation = true;
        const bool voice_matches = std::find(voice.languages.begin(), voice.languages.end(), language) != voice.languages.end() || language == preferred_language;
        capability.recognition = voice.recognition && voice_matches;
        capability.synthesis = voice.synthesis && voice_matches;
        result.push_back(std::move(capability));
    }
    return result;
}

}
