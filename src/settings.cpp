#include "personal_ai/settings.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <vector>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#endif

namespace personal_ai {
namespace {

std::string encode(const std::string& value) {
    std::ostringstream output;
    output << std::quoted(value);
    return output.str();
}

bool decode(const std::string& text, std::string& value) {
    std::istringstream input(text);
    input >> std::quoted(value);
    if (input.fail()) {
        return false;
    }
    input >> std::ws;
    return input.eof();
}

std::string number(double value) {
    std::ostringstream output;
    output << std::setprecision(17) << value;
    return output.str();
}

bool parse_double(const std::string& text, double& value) {
    try {
        std::size_t used = 0;
        value = std::stod(text, &used);
        return used == text.size() && std::isfinite(value);
    } catch (...) {
        return false;
    }
}

bool parse_uint(const std::string& text, std::uint32_t& value) {
    try {
        std::size_t used = 0;
        const auto parsed = std::stoul(text, &used);
        if (used != text.size() || parsed > 0xffffffffUL) {
            return false;
        }
        value = static_cast<std::uint32_t>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

std::string boolean(bool value) {
    return value ? "true" : "false";
}

bool parse_boolean(const std::string& text, bool& value) {
    if (text == "true") {
        value = true;
        return true;
    }
    if (text == "false") {
        value = false;
        return true;
    }
    return false;
}

std::string response_length_name(ResponseLength value) {
    switch (value) {
    case ResponseLength::brief:
        return "brief";
    case ResponseLength::balanced:
        return "balanced";
    case ResponseLength::detailed:
        return "detailed";
    }
    return "balanced";
}

bool parse_response_length(const std::string& value, ResponseLength& result) {
    if (value == "brief") {
        result = ResponseLength::brief;
        return true;
    }
    if (value == "balanced") {
        result = ResponseLength::balanced;
        return true;
    }
    if (value == "detailed") {
        result = ResponseLength::detailed;
        return true;
    }
    return false;
}

bool has_control_characters(const std::string& value) {
    for (const unsigned char character : value) {
        if (character < 32 || character == 127) {
            return true;
        }
    }
    return false;
}

Result<void> replace_file(const std::filesystem::path& temporary, const std::filesystem::path& destination) {
#ifdef _WIN32
    if (MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0) {
        return Result<void>::success();
    }
    const auto error = std::error_code(static_cast<int>(GetLastError()), std::system_category());
    return Result<void>::from_error("Could not replace settings file: " + error.message());
#else
    std::error_code error;
    std::filesystem::rename(temporary, destination, error);
    if (!error) {
        return Result<void>::success();
    }
    return Result<void>::from_error("Could not replace settings file: " + error.message());
#endif
}

}

std::filesystem::path default_data_directory() {
#ifdef _WIN32
    if (const char* value = std::getenv("APPDATA")) {
        return std::filesystem::path(value) / "PersonalAI";
    }
#elif defined(__APPLE__)
    if (const char* value = std::getenv("HOME")) {
        return std::filesystem::path(value) / "Library" / "Application Support" / "PersonalAI";
    }
#else
    if (const char* value = std::getenv("XDG_DATA_HOME")) {
        return std::filesystem::path(value) / "PersonalAI";
    }
    if (const char* value = std::getenv("HOME")) {
        return std::filesystem::path(value) / ".local" / "share" / "PersonalAI";
    }
#endif
    return std::filesystem::current_path() / ".personal_ai_data";
}

Result<void> validate_settings(const AppSettings& settings) {
    if (settings.identity.name.size() > 200 || has_control_characters(settings.identity.name)) {
        return Result<void>::from_error("Identity name must be at most 200 characters and contain no control characters");
    }
    const double personality_values[] = {
        settings.personality.formality,
        settings.personality.friendliness,
        settings.personality.directness,
        settings.personality.humor,
        settings.personality.conversational_energy,
    };
    for (const double value : personality_values) {
        if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
            return Result<void>::from_error("Personality values must be finite numbers between 0 and 1");
        }
    }
    if (settings.personality.preferred_language.empty() ||
        settings.personality.preferred_language.size() > 35 ||
        has_control_characters(settings.personality.preferred_language)) {
        return Result<void>::from_error("Preferred language is invalid");
    }
    if (settings.personality.communication_style.size() > 100 ||
        has_control_characters(settings.personality.communication_style)) {
        return Result<void>::from_error("Communication style is invalid");
    }
    if (settings.model.context_size < 512 || settings.model.context_size > 131072) {
        return Result<void>::from_error("Model context size must be between 512 and 131072");
    }
    if (settings.model.threads > 64) {
        return Result<void>::from_error("Model thread count cannot exceed 64");
    }
    if (!std::isfinite(settings.model.temperature) || settings.model.temperature < 0.0 || settings.model.temperature > 2.0) {
        return Result<void>::from_error("Model temperature must be between 0 and 2");
    }
    if (!std::isfinite(settings.model.top_p) || settings.model.top_p <= 0.0 || settings.model.top_p > 1.0) {
        return Result<void>::from_error("Model top_p must be greater than 0 and at most 1");
    }
    if (settings.model.top_k > 10000) {
        return Result<void>::from_error("Model top_k cannot exceed 10000");
    }
    if (!std::isfinite(settings.voice.speed) || settings.voice.speed < 0.5 || settings.voice.speed > 2.0) {
        return Result<void>::from_error("Voice speed must be between 0.5 and 2.0");
    }
    if (has_control_characters(settings.voice.voice_name) ||
        has_control_characters(settings.voice.recognition_model) ||
        has_control_characters(settings.voice.synthesis_model) ||
        has_control_characters(settings.voice.microphone_device) ||
        has_control_characters(settings.voice.playback_device)) {
        return Result<void>::from_error("Voice settings contain invalid control characters");
    }
    return Result<void>::success();
}

SettingsStore::SettingsStore(std::filesystem::path file)
    : file_(std::move(file)) {}

Result<AppSettings> SettingsStore::load() const {
    AppSettings settings;
    std::error_code error;
    if (!std::filesystem::exists(file_, error)) {
        if (error) {
            return Result<AppSettings>::from_error("Could not inspect settings file: " + error.message());
        }
        return Result<AppSettings>::from_value(settings);
    }

    std::ifstream input(file_);
    if (!input) {
        return Result<AppSettings>::from_error("Could not open settings file");
    }

    std::map<std::string, std::string> values;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            return Result<AppSettings>::from_error("Invalid settings line " + std::to_string(line_number));
        }
        std::string value;
        if (!decode(line.substr(separator + 1), value)) {
            return Result<AppSettings>::from_error("Invalid settings value on line " + std::to_string(line_number));
        }
        values[line.substr(0, separator)] = value;
    }

    if (const auto found = values.find("version"); found != values.end() && found->second != "1") {
        return Result<AppSettings>::from_error("Unsupported settings version");
    }

    auto assign_double = [&](const char* key, double& target) -> Result<void> {
        const auto found = values.find(key);
        if (found == values.end()) {
            return Result<void>::success();
        }
        if (!parse_double(found->second, target)) {
            return Result<void>::from_error(std::string("Invalid numeric setting: ") + key);
        }
        return Result<void>::success();
    };
    auto assign_uint = [&](const char* key, std::uint32_t& target) -> Result<void> {
        const auto found = values.find(key);
        if (found == values.end()) {
            return Result<void>::success();
        }
        if (!parse_uint(found->second, target)) {
            return Result<void>::from_error(std::string("Invalid integer setting: ") + key);
        }
        return Result<void>::success();
    };
    auto assign_bool = [&](const char* key, bool& target) -> Result<void> {
        const auto found = values.find(key);
        if (found == values.end()) {
            return Result<void>::success();
        }
        if (!parse_boolean(found->second, target)) {
            return Result<void>::from_error(std::string("Invalid boolean setting: ") + key);
        }
        return Result<void>::success();
    };
    auto assign_string = [&](const char* key, std::string& target) {
        if (const auto found = values.find(key); found != values.end()) {
            target = found->second;
        }
    };

    assign_string("identity.name", settings.identity.name);
    if (auto result = assign_double("personality.formality", settings.personality.formality); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_double("personality.friendliness", settings.personality.friendliness); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_double("personality.directness", settings.personality.directness); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_double("personality.humor", settings.personality.humor); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_double("personality.conversational_energy", settings.personality.conversational_energy); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (const auto found = values.find("personality.response_length"); found != values.end() &&
        !parse_response_length(found->second, settings.personality.response_length)) {
        return Result<AppSettings>::from_error("Invalid personality.response_length setting");
    }
    assign_string("personality.preferred_language", settings.personality.preferred_language);
    assign_string("personality.communication_style", settings.personality.communication_style);
    assign_string("model.model_path", settings.model.model_path);
    if (auto result = assign_uint("model.context_size", settings.model.context_size); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_uint("model.threads", settings.model.threads); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("model.use_gpu", settings.model.use_gpu); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_double("model.temperature", settings.model.temperature); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_double("model.top_p", settings.model.top_p); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_uint("model.top_k", settings.model.top_k); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("voice.enabled", settings.voice.enabled); !result.ok()) return Result<AppSettings>::from_error(result.error());
    assign_string("voice.microphone_device", settings.voice.microphone_device);
    assign_string("voice.playback_device", settings.voice.playback_device);
    assign_string("voice.voice_name", settings.voice.voice_name);
    assign_string("voice.recognition_model", settings.voice.recognition_model);
    assign_string("voice.synthesis_model", settings.voice.synthesis_model);
    if (auto result = assign_double("voice.speed", settings.voice.speed); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("voice.push_to_talk", settings.voice.push_to_talk); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("privacy.background_enabled", settings.privacy.background_enabled); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("privacy.start_on_login", settings.privacy.start_on_login); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("privacy.microphone_enabled", settings.privacy.microphone_enabled); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("privacy.external_services_enabled", settings.privacy.external_services_enabled); !result.ok()) return Result<AppSettings>::from_error(result.error());
    if (auto result = assign_bool("privacy.model_downloads_enabled", settings.privacy.model_downloads_enabled); !result.ok()) return Result<AppSettings>::from_error(result.error());

    if (auto result = validate_settings(settings); !result.ok()) {
        return Result<AppSettings>::from_error(result.error());
    }
    return Result<AppSettings>::from_value(std::move(settings));
}

Result<void> SettingsStore::save(const AppSettings& settings) const {
    if (auto result = validate_settings(settings); !result.ok()) {
        return result;
    }

    const std::vector<std::pair<std::string, std::string>> entries = {
        {"version", "1"},
        {"identity.name", settings.identity.name},
        {"personality.formality", number(settings.personality.formality)},
        {"personality.friendliness", number(settings.personality.friendliness)},
        {"personality.directness", number(settings.personality.directness)},
        {"personality.humor", number(settings.personality.humor)},
        {"personality.conversational_energy", number(settings.personality.conversational_energy)},
        {"personality.response_length", response_length_name(settings.personality.response_length)},
        {"personality.preferred_language", settings.personality.preferred_language},
        {"personality.communication_style", settings.personality.communication_style},
        {"model.model_path", settings.model.model_path},
        {"model.context_size", std::to_string(settings.model.context_size)},
        {"model.threads", std::to_string(settings.model.threads)},
        {"model.use_gpu", boolean(settings.model.use_gpu)},
        {"model.temperature", number(settings.model.temperature)},
        {"model.top_p", number(settings.model.top_p)},
        {"model.top_k", std::to_string(settings.model.top_k)},
        {"voice.enabled", boolean(settings.voice.enabled)},
        {"voice.microphone_device", settings.voice.microphone_device},
        {"voice.playback_device", settings.voice.playback_device},
        {"voice.voice_name", settings.voice.voice_name},
        {"voice.recognition_model", settings.voice.recognition_model},
        {"voice.synthesis_model", settings.voice.synthesis_model},
        {"voice.speed", number(settings.voice.speed)},
        {"voice.push_to_talk", boolean(settings.voice.push_to_talk)},
        {"privacy.background_enabled", boolean(settings.privacy.background_enabled)},
        {"privacy.start_on_login", boolean(settings.privacy.start_on_login)},
        {"privacy.microphone_enabled", boolean(settings.privacy.microphone_enabled)},
        {"privacy.external_services_enabled", boolean(settings.privacy.external_services_enabled)},
        {"privacy.model_downloads_enabled", boolean(settings.privacy.model_downloads_enabled)},
    };

    std::error_code error;
    const auto parent = file_.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) {
            return Result<void>::from_error("Could not create settings directory: " + error.message());
        }
    }
    auto temporary = file_;
    temporary += ".tmp";
    std::ofstream output(temporary, std::ios::trunc);
    if (!output) {
        return Result<void>::from_error("Could not write temporary settings file");
    }
    for (const auto& entry : entries) {
        output << entry.first << '=' << encode(entry.second) << '\n';
    }
    output.flush();
    if (!output) {
        return Result<void>::from_error("Could not flush settings file");
    }
    output.close();
    return replace_file(temporary, file_);
}

}
