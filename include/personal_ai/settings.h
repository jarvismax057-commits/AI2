#pragma once

#include "personal_ai/result.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace personal_ai {

enum class ResponseLength {
    brief,
    balanced,
    detailed,
};

struct IdentitySettings {
    std::string name;
};

struct PersonalitySettings {
    double formality = 0.5;
    double friendliness = 0.7;
    double directness = 0.5;
    double humor = 0.3;
    double conversational_energy = 0.6;
    ResponseLength response_length = ResponseLength::balanced;
    std::string preferred_language = "en";
    std::string communication_style = "conversational";
};

struct ModelSettings {
    std::string model_path;
    std::uint32_t context_size = 2048;
    std::uint32_t threads = 0;
    bool use_gpu = false;
    double temperature = 0.8;
    double top_p = 0.95;
    std::uint32_t top_k = 40;
};

struct VoiceSettings {
    bool enabled = false;
    std::string microphone_device;
    std::string playback_device;
    std::string voice_name;
    std::string recognition_model;
    std::string synthesis_model;
    double speed = 1.0;
    bool push_to_talk = true;
};

struct PrivacySettings {
    bool background_enabled = false;
    bool start_on_login = false;
    bool microphone_enabled = false;
    bool external_services_enabled = false;
    bool model_downloads_enabled = false;
};

struct AppSettings {
    IdentitySettings identity;
    PersonalitySettings personality;
    ModelSettings model;
    VoiceSettings voice;
    PrivacySettings privacy;
};

std::filesystem::path default_data_directory();
Result<void> validate_settings(const AppSettings& settings);

class SettingsStore {
public:
    explicit SettingsStore(std::filesystem::path file);

    Result<AppSettings> load() const;
    Result<void> save(const AppSettings& settings) const;

private:
    std::filesystem::path file_;
};

}
