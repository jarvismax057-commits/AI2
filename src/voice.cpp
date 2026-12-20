#include "personal_ai/voice.h"
#include "personal_ai/windows_audio.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <regex>
#include <sstream>
#include <system_error>

namespace personal_ai {
namespace {

class TemporaryPath {
public:
    TemporaryPath() {
        static std::atomic<std::uint64_t> counter{0};
        const auto tick = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
            ("personal_ai_voice_" + std::to_string(tick) + "_" + std::to_string(counter.fetch_add(1)));
    }

    ~TemporaryPath() {
        std::error_code error;
        std::filesystem::remove(path_, error);
        std::filesystem::remove(path_.string() + ".txt", error);
    }

    const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

Result<void> write_bytes(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) return Result<void>::from_error("Could not create temporary audio file");
    if (!bytes.empty()) output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    output.close();
    if (!output) return Result<void>::from_error("Could not write temporary audio file");
    return Result<void>::success();
}

Result<std::vector<std::uint8_t>> read_bytes(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return Result<std::vector<std::uint8_t>>::from_error("Could not read generated audio file");
    return Result<std::vector<std::uint8_t>>::from_value(std::vector<std::uint8_t>(
        std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()));
}

std::uint32_t little_endian(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
        (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
        (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

void parse_devices(const std::string& text, bool input, bool output, std::vector<AudioDevice>& devices) {
    const std::regex pattern(R"(card\s+([0-9]+).*device\s+([0-9]+))");
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        std::smatch match;
        if (!std::regex_search(line, match, pattern)) continue;
        AudioDevice device;
        device.id = "hw:" + match[1].str() + "," + match[2].str();
        device.name = line;
        device.input = input;
        device.output = output;
        const auto existing = std::find_if(devices.begin(), devices.end(), [&](const AudioDevice& candidate) {
            return candidate.id == device.id;
        });
        if (existing == devices.end()) devices.push_back(std::move(device));
        else {
            existing->input = existing->input || input;
            existing->output = existing->output || output;
        }
    }
}

}

ExternalVoiceBackend::ExternalVoiceBackend()
    : native_audio_(std::make_unique<NativeAudioSession>()) {}

ExternalVoiceBackend::ExternalVoiceBackend(Config config)
    : config_(std::move(config)), native_audio_(std::make_unique<NativeAudioSession>()) {}

ExternalVoiceBackend::~ExternalVoiceBackend() = default;

Result<std::filesystem::path> ExternalVoiceBackend::executable(const std::filesystem::path& configured) const {
    return ProcessRunner::find_executable(configured.string());
}

Result<ProcessResult> ExternalVoiceBackend::run_checked(
    const std::filesystem::path& configured,
    const std::vector<std::string>& arguments,
    const std::string& input,
    int timeout_ms) {
    if (cancelled_.load()) return Result<ProcessResult>::from_error("Voice operation cancelled");
    auto resolved = executable(configured);
    if (!resolved.ok()) return Result<ProcessResult>::from_error(resolved.error());
    auto result = ProcessRunner::run(resolved.get(), arguments, input, timeout_ms, [this] { return cancelled_.load(); });
    if (!result.ok()) return Result<ProcessResult>::from_error(result.error());
    if (result.get().exit_code != 0) {
        const auto& error = result.get().error.empty() ? result.get().output : result.get().error;
        return Result<ProcessResult>::from_error("Voice command failed: " + error);
    }
    return result;
}

Result<std::vector<AudioDevice>> ExternalVoiceBackend::discover_devices() {
#ifdef _WIN32
    cancelled_.store(false);
    return native_audio_->discover_devices();
#else
    cancelled_.store(false);
    std::vector<AudioDevice> devices;
    auto capture = run_checked(config_.capture_executable, {"-l"});
    if (!capture.ok()) return Result<std::vector<AudioDevice>>::from_error(capture.error());
    parse_devices(capture.get().output, true, false, devices);
    auto playback = run_checked(config_.playback_executable, {"-l"});
    if (!playback.ok()) return Result<std::vector<AudioDevice>>::from_error(playback.error());
    parse_devices(playback.get().output, false, true, devices);
    return Result<std::vector<AudioDevice>>::from_value(std::move(devices));
#endif
}

Result<std::vector<std::uint8_t>> ExternalVoiceBackend::capture(const AudioDevice& device, int seconds) {
    if (device.id.empty() || seconds <= 0 || seconds > 60) {
        return Result<std::vector<std::uint8_t>>::from_error("Invalid capture device or duration");
    }
#ifdef _WIN32
    cancelled_.store(false);
    return native_audio_->capture(device, seconds, [this] { return cancelled_.load(); });
#else
    cancelled_.store(false);
    TemporaryPath output;
    const auto result = run_checked(config_.capture_executable, {
        "-q", "-D", device.id, "-f", "S16_LE", "-r", "16000", "-c", "1", "-t", "wav",
        "-d", std::to_string(seconds), output.path().string()
    }, {}, seconds * 1000 + 10000);
    if (!result.ok()) return Result<std::vector<std::uint8_t>>::from_error(result.error());
    auto audio = read_bytes(output.path());
    if (!audio.ok()) return audio;
    if (audio.get().empty()) return Result<std::vector<std::uint8_t>>::from_error("Capture produced no audio");
    return audio;
#endif
}

Result<void> ExternalVoiceBackend::play(const AudioDevice& device, const std::vector<std::uint8_t>& wav) {
    if (device.id.empty() || wav.empty()) return Result<void>::from_error("Invalid playback device or audio");
    if (cancelled_.load()) return Result<void>::from_error("Voice operation cancelled");
#ifdef _WIN32
    return native_audio_->play(device, wav, [this] { return cancelled_.load(); });
#else
    TemporaryPath input;
    if (auto result = write_bytes(input.path(), wav); !result.ok()) return result;
    auto result = run_checked(config_.playback_executable, {"-q", "-D", device.id, input.path().string()}, {}, 30000);
    if (!result.ok()) return Result<void>::from_error(result.error());
    return Result<void>::success();
#endif
}

Result<std::string> ExternalVoiceBackend::transcribe(const std::vector<std::uint8_t>& wav, const std::string& language) {
    if (wav.empty() || config_.recognition_model.empty() || language.empty()) {
        return Result<std::string>::from_error("Recognition audio, model, or language is not configured");
    }
    std::error_code model_error;
    if (!std::filesystem::is_regular_file(config_.recognition_model, model_error) || model_error) {
        return Result<std::string>::from_error("Recognition model is not a readable file: " + config_.recognition_model.string());
    }
    if (cancelled_.load()) return Result<std::string>::from_error("Voice operation cancelled");
    TemporaryPath input;
    TemporaryPath prefix;
    if (auto result = write_bytes(input.path(), wav); !result.ok()) return Result<std::string>::from_error(result.error());
    std::error_code error;
    std::filesystem::remove(prefix.path(), error);
    auto result = run_checked(config_.recognizer_executable, {
        "-m", config_.recognition_model.string(), "-f", input.path().string(),
        "-l", language, "-of", prefix.path().string(), "-nt"
    }, {}, 120000);
    if (!result.ok()) return Result<std::string>::from_error(result.error());
    std::ifstream transcript(prefix.path().string() + ".txt");
    if (!transcript) return Result<std::string>::from_error("Recognizer did not produce a transcript file");
    const std::string text((std::istreambuf_iterator<char>(transcript)), std::istreambuf_iterator<char>());
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) {
        return Result<std::string>::from_error("Recognizer produced an empty transcript");
    }
    return Result<std::string>::from_value(text);
}

Result<std::vector<std::uint8_t>> ExternalVoiceBackend::synthesize(const std::string& text, const std::string& voice, double speed) {
    std::filesystem::path model = config_.synthesis_model;
    if (!voice.empty()) {
        std::error_code voice_error;
        if (std::filesystem::is_regular_file(voice, voice_error) && !voice_error) model = voice;
        else if (model.empty()) model = voice;
    }
    if (text.empty() || model.empty() || !std::isfinite(speed) || speed < 0.5 || speed > 2.0) {
        return Result<std::vector<std::uint8_t>>::from_error("Synthesis text, model, or speed is invalid");
    }
    std::error_code model_error;
    if (!std::filesystem::is_regular_file(model, model_error) || model_error) {
        return Result<std::vector<std::uint8_t>>::from_error("Synthesis model is not a readable file: " + model.string());
    }
    if (cancelled_.load()) return Result<std::vector<std::uint8_t>>::from_error("Voice operation cancelled");
    TemporaryPath output;
    const auto length_scale = 1.0 / speed;
    auto result = run_checked(config_.synthesizer_executable, {
        "-m", model.string(), "-f", output.path().string(),
        "--length-scale", std::to_string(length_scale)
    }, text, 30000);
    if (!result.ok()) return Result<std::vector<std::uint8_t>>::from_error(result.error());
    auto audio = read_bytes(output.path());
    if (!audio.ok()) return audio;
    if (audio.get().empty()) return Result<std::vector<std::uint8_t>>::from_error("Synthesis produced no audio");
    if (audio.get().size() < 12 || !std::equal(audio.get().begin(), audio.get().begin() + 4, "RIFF") ||
        !std::equal(audio.get().begin() + 8, audio.get().begin() + 12, "WAVE")) {
        return Result<std::vector<std::uint8_t>>::from_error("Synthesis produced invalid WAVE audio");
    }
    return audio;
}

VoiceCapabilities ExternalVoiceBackend::capabilities() const {
    VoiceCapabilities result;
    const auto available = [this](const std::filesystem::path& path) {
        return executable(path).ok();
    };
    const auto model_available = [](const std::filesystem::path& path) {
        std::error_code error;
        return !path.empty() && std::filesystem::is_regular_file(path, error) && !error;
    };
#ifdef _WIN32
    result.capture = true;
    result.playback = true;
#else
    result.capture = available(config_.capture_executable);
    result.playback = available(config_.playback_executable);
#endif
    result.recognition = available(config_.recognizer_executable) && model_available(config_.recognition_model);
    result.synthesis = available(config_.synthesizer_executable) && model_available(config_.synthesis_model);
    return result;
}

void ExternalVoiceBackend::cancel() {
    cancelled_.store(true);
    native_audio_->cancel();
}

void ExternalVoiceBackend::reset() {
    cancelled_.store(false);
    native_audio_->reset();
}

bool VoiceActivityDetector::detect(const std::vector<std::uint8_t>& audio, double threshold) {
    if (audio.size() < 2 || threshold < 0.0) return false;
    std::size_t offset = 0;
    std::size_t size = audio.size();
    if (audio.size() >= 44 && std::equal(audio.begin(), audio.begin() + 4, "RIFF") &&
        std::equal(audio.begin() + 8, audio.begin() + 12, "WAVE")) {
        offset = 12;
        size = 0;
        while (offset + 8 <= audio.size()) {
            const auto chunk_size = little_endian(audio, offset + 4);
            const bool data = std::equal(audio.begin() + offset, audio.begin() + offset + 4, "data");
            if (data) {
                offset += 8;
                size = std::min<std::size_t>(chunk_size, audio.size() - offset);
                break;
            }
            offset += 8 + chunk_size + (chunk_size % 2);
        }
    }
    if (offset + 1 >= audio.size() || size < 2) return false;
    double sum = 0.0;
    std::size_t count = 0;
    const std::size_t end = std::min(audio.size(), offset + size);
    for (std::size_t index = offset; index + 1 < end; index += 2) {
        const auto sample = static_cast<std::int16_t>(static_cast<std::uint16_t>(audio[index]) |
            (static_cast<std::uint16_t>(audio[index + 1]) << 8));
        sum += static_cast<double>(sample) * static_cast<double>(sample);
        ++count;
    }
    if (count == 0) return false;
    return std::sqrt(sum / static_cast<double>(count)) > threshold;
}

VoiceService::VoiceService(std::shared_ptr<VoiceBackend> backend, VoiceSettings settings, std::string language)
    : backend_(std::move(backend)), settings_(std::move(settings)), language_(std::move(language)) {}

Result<std::vector<AudioDevice>> VoiceService::discover_devices() {
    return backend_->discover_devices();
}

Result<std::string> VoiceService::listen(const AudioDevice& device, int seconds) {
    if (!settings_.enabled || seconds <= 0 || seconds > 60) {
        return Result<std::string>::from_error("Voice input is disabled or duration is invalid");
    }
    const auto capabilities = backend_->capabilities();
    if (!capabilities.capture) return Result<std::string>::from_error("Audio capture is unavailable");
    if (!capabilities.recognition) return Result<std::string>::from_error("Speech recognition is unavailable; configure whisper.cpp and a recognition model");
    backend_->reset();
    auto audio = backend_->capture(device, seconds);
    if (!audio.ok()) return Result<std::string>::from_error(audio.error());
    if (!VoiceActivityDetector::detect(audio.get())) return Result<std::string>::from_value(std::string{});
    return backend_->transcribe(audio.get(), language_);
}

Result<void> VoiceService::speak(const std::string& text, const AudioDevice& device) {
    if (!settings_.enabled || text.empty()) return Result<void>::from_error("Voice output is disabled or text is empty");
    const auto capabilities = backend_->capabilities();
    if (!capabilities.synthesis) return Result<void>::from_error("Speech synthesis is unavailable; configure Piper and a synthesis model");
    if (!capabilities.playback) return Result<void>::from_error("Audio playback is unavailable");
    backend_->reset();
    auto audio = backend_->synthesize(text, settings_.voice_name, settings_.speed);
    if (!audio.ok()) return Result<void>::from_error(audio.error());
    return backend_->play(device, audio.get());
}

Result<void> VoiceService::configure(const VoiceSettings& settings, const std::string& language) {
    if (auto result = validate_settings([&] {
        AppSettings value;
        value.voice = settings;
        value.personality.preferred_language = language;
        return value;
    }()); !result.ok()) return result;
    settings_ = settings;
    language_ = language;
    return Result<void>::success();
}

VoiceCapabilities VoiceService::capabilities() const {
    return backend_->capabilities();
}

void VoiceService::cancel() {
    backend_->cancel();
}

std::shared_ptr<VoiceBackend> create_external_voice_backend(
    const std::filesystem::path& recognition_model,
    const std::filesystem::path& synthesis_model) {
    ExternalVoiceBackend::Config config;
    config.recognition_model = recognition_model;
    config.synthesis_model = synthesis_model;
    return std::make_shared<ExternalVoiceBackend>(config);
}

}
