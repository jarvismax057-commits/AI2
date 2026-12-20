#pragma once

#include "personal_ai/process.h"
#include "personal_ai/result.h"
#include "personal_ai/settings.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace personal_ai {

class NativeAudioSession;

struct AudioDevice {
    std::string id;
    std::string name;
    bool input = false;
    bool output = false;
};

struct VoiceCapabilities {
    bool capture = false;
    bool playback = false;
    bool recognition = false;
    bool synthesis = false;
    bool voice_activity_detection = true;
    std::vector<std::string> languages;
};

class VoiceBackend {
public:
    virtual ~VoiceBackend() = default;

    virtual Result<std::vector<AudioDevice>> discover_devices() = 0;
    virtual Result<std::vector<std::uint8_t>> capture(const AudioDevice& device, int seconds) = 0;
    virtual Result<void> play(const AudioDevice& device, const std::vector<std::uint8_t>& wav) = 0;
    virtual Result<std::string> transcribe(const std::vector<std::uint8_t>& wav, const std::string& language) = 0;
    virtual Result<std::vector<std::uint8_t>> synthesize(const std::string& text, const std::string& voice, double speed) = 0;
    virtual VoiceCapabilities capabilities() const = 0;
    virtual void cancel() = 0;
    virtual void reset() = 0;
};

class ExternalVoiceBackend final : public VoiceBackend {
public:
    struct Config {
        Config() = default;

        std::filesystem::path capture_executable = "arecord";
        std::filesystem::path playback_executable = "aplay";
        std::filesystem::path recognizer_executable = "whisper-cli";
        std::filesystem::path synthesizer_executable = "piper";
        std::filesystem::path recognition_model;
        std::filesystem::path synthesis_model;
    };

    ExternalVoiceBackend();
    explicit ExternalVoiceBackend(Config config);
    ~ExternalVoiceBackend() override;

    Result<std::vector<AudioDevice>> discover_devices() override;
    Result<std::vector<std::uint8_t>> capture(const AudioDevice& device, int seconds) override;
    Result<void> play(const AudioDevice& device, const std::vector<std::uint8_t>& wav) override;
    Result<std::string> transcribe(const std::vector<std::uint8_t>& wav, const std::string& language) override;
    Result<std::vector<std::uint8_t>> synthesize(const std::string& text, const std::string& voice, double speed) override;
    VoiceCapabilities capabilities() const override;
    void cancel() override;
    void reset() override;

private:
    Result<ProcessResult> run_checked(
        const std::filesystem::path& executable,
        const std::vector<std::string>& arguments,
        const std::string& input = {},
        int timeout_ms = 30000);
    Result<std::filesystem::path> executable(const std::filesystem::path& configured) const;

    Config config_;
    std::unique_ptr<NativeAudioSession> native_audio_;
    std::atomic_bool cancelled_{false};
};

class VoiceActivityDetector {
public:
    static bool detect(const std::vector<std::uint8_t>& audio, double threshold = 500.0);
};

class VoiceService {
public:
    VoiceService(std::shared_ptr<VoiceBackend> backend, VoiceSettings settings, std::string language = "en");

    Result<std::vector<AudioDevice>> discover_devices();
    Result<std::string> listen(const AudioDevice& device, int seconds = 5);
    Result<void> speak(const std::string& text, const AudioDevice& device);
    Result<void> configure(const VoiceSettings& settings, const std::string& language);
    VoiceCapabilities capabilities() const;
    void cancel();

private:
    std::shared_ptr<VoiceBackend> backend_;
    VoiceSettings settings_;
    std::string language_;
};

std::shared_ptr<VoiceBackend> create_external_voice_backend(
    const std::filesystem::path& recognition_model = {},
    const std::filesystem::path& synthesis_model = {});

}
