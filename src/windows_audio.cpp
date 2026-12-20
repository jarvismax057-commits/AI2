#include "personal_ai/windows_audio.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <mutex>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

namespace personal_ai {

struct NativeAudioSession::Impl {
#ifdef _WIN32
    std::mutex mutex;
    HWAVEIN input = nullptr;
    HWAVEOUT output = nullptr;
#endif
};

NativeAudioSession::NativeAudioSession()
    : impl_(std::make_unique<Impl>()) {}

NativeAudioSession::~NativeAudioSession() = default;

#ifdef _WIN32
namespace {

std::uint16_t read16(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(bytes[offset + 1]) << 8);
}

std::uint32_t read32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
        (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
        (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

void append16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value & 0xff));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
}

void append32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value & 0xff));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
    bytes.push_back(static_cast<std::uint8_t>((value >> 16) & 0xff));
    bytes.push_back(static_cast<std::uint8_t>((value >> 24) & 0xff));
}

std::vector<std::uint8_t> wav_header(std::uint32_t data_size, std::uint32_t sample_rate, std::uint16_t channels, std::uint16_t bits) {
    std::vector<std::uint8_t> header;
    const auto byte_rate = sample_rate * channels * (bits / 8);
    const auto block_align = static_cast<std::uint16_t>(channels * (bits / 8));
    header.insert(header.end(), {'R', 'I', 'F', 'F'});
    append32(header, 36 + data_size);
    header.insert(header.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    append32(header, 16);
    append16(header, 1);
    append16(header, channels);
    append32(header, sample_rate);
    append32(header, byte_rate);
    append16(header, block_align);
    append16(header, bits);
    header.insert(header.end(), {'d', 'a', 't', 'a'});
    append32(header, data_size);
    return header;
}

struct WavContent {
    WAVEFORMATEX format{};
    std::vector<std::uint8_t> pcm;
};

Result<WavContent> parse_wav(const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) {
        return Result<WavContent>::from_error("Speech output is not a RIFF/WAVE file");
    }
    WavContent content;
    bool have_format = false;
    bool have_data = false;
    std::size_t offset = 12;
    while (offset + 8 <= bytes.size()) {
        const auto chunk_size = read32(bytes, offset + 4);
        const auto data_offset = offset + 8;
        if (data_offset > bytes.size() || chunk_size > bytes.size() - data_offset) {
            return Result<WavContent>::from_error("WAVE chunk is truncated");
        }
        if (std::memcmp(bytes.data() + offset, "fmt ", 4) == 0 && chunk_size >= 16) {
            content.format.wFormatTag = read16(bytes, data_offset);
            content.format.nChannels = read16(bytes, data_offset + 2);
            content.format.nSamplesPerSec = read32(bytes, data_offset + 4);
            content.format.nAvgBytesPerSec = read32(bytes, data_offset + 8);
            content.format.nBlockAlign = read16(bytes, data_offset + 12);
            content.format.wBitsPerSample = read16(bytes, data_offset + 14);
            content.format.cbSize = chunk_size >= 18 ? read16(bytes, data_offset + 16) : 0;
            have_format = true;
        } else if (std::memcmp(bytes.data() + offset, "data", 4) == 0) {
            content.pcm.assign(bytes.begin() + static_cast<std::ptrdiff_t>(data_offset),
                bytes.begin() + static_cast<std::ptrdiff_t>(data_offset + chunk_size));
            have_data = true;
        }
        offset = data_offset + chunk_size + (chunk_size % 2);
    }
    if (!have_format || !have_data || content.pcm.empty()) {
        return Result<WavContent>::from_error("WAVE file has no usable format or audio data");
    }
    if (content.format.wFormatTag != WAVE_FORMAT_PCM) {
        return Result<WavContent>::from_error("Only PCM WAVE playback is supported");
    }
    return Result<WavContent>::from_value(std::move(content));
}

bool parse_device(const std::string& id, const std::string& prefix, int& index) {
    if (id.rfind(prefix, 0) != 0) return false;
    try {
        std::size_t used = 0;
        const auto value = std::stoi(id.substr(prefix.size()), &used);
        if (used != id.size() - prefix.size() || value < -1) return false;
        index = value;
        return true;
    } catch (...) {
        return false;
    }
}

std::string device_name(const char* name) {
    return name && *name ? name : "Windows audio device";
}

}
#endif

Result<std::vector<AudioDevice>> NativeAudioSession::discover_devices() {
#ifdef _WIN32
    std::vector<AudioDevice> devices;
    const auto input_count = waveInGetNumDevs();
    const auto output_count = waveOutGetNumDevs();
    if (input_count > 0) devices.push_back(AudioDevice{"winmm:in:-1", "Windows default input", true, false});
    for (UINT index = 0; index < input_count; ++index) {
        WAVEINCAPSA capabilities{};
        if (waveInGetDevCapsA(index, &capabilities, sizeof(capabilities)) == MMSYSERR_NOERROR) {
            devices.push_back(AudioDevice{"winmm:in:" + std::to_string(index), device_name(capabilities.szPname), true, false});
        }
    }
    if (output_count > 0) devices.push_back(AudioDevice{"winmm:out:-1", "Windows default output", false, true});
    for (UINT index = 0; index < output_count; ++index) {
        WAVEOUTCAPSA capabilities{};
        if (waveOutGetDevCapsA(index, &capabilities, sizeof(capabilities)) == MMSYSERR_NOERROR) {
            devices.push_back(AudioDevice{"winmm:out:" + std::to_string(index), device_name(capabilities.szPname), false, true});
        }
    }
    return Result<std::vector<AudioDevice>>::from_value(std::move(devices));
#else
    return Result<std::vector<AudioDevice>>::from_error("Native Windows audio is unavailable on this platform");
#endif
}

Result<std::vector<std::uint8_t>> NativeAudioSession::capture(
    const AudioDevice& device,
    int seconds,
    const std::function<bool()>& cancelled) {
#ifdef _WIN32
    int index = -1;
    if (!parse_device(device.id, "winmm:in:", index) || seconds <= 0 || seconds > 60 || index >= static_cast<int>(waveInGetNumDevs())) {
        return Result<std::vector<std::uint8_t>>::from_error("Invalid Windows capture device or duration");
    }
    auto event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (!event) return Result<std::vector<std::uint8_t>>::from_error("Could not create Windows audio event");
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = 16000;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = 32000;
    HWAVEIN handle = nullptr;
    const auto opened = waveInOpen(&handle, static_cast<UINT>(index), &format, reinterpret_cast<DWORD_PTR>(event), 0, CALLBACK_EVENT);
    if (opened != MMSYSERR_NOERROR) {
        CloseHandle(event);
        return Result<std::vector<std::uint8_t>>::from_error("Could not open Windows capture device: " + std::to_string(opened));
    }
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->input = handle;
    }
    std::vector<std::uint8_t> pcm(static_cast<std::size_t>(seconds) * 32000);
    WAVEHDR header{};
    header.lpData = reinterpret_cast<LPSTR>(pcm.data());
    header.dwBufferLength = static_cast<DWORD>(pcm.size());
    bool prepared = false;
    const auto cleanup = [&] {
        waveInReset(handle);
        if (prepared) waveInUnprepareHeader(handle, &header, sizeof(header));
        waveInClose(handle);
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->input = nullptr;
        }
        CloseHandle(event);
    };
    auto result = waveInPrepareHeader(handle, &header, sizeof(header));
    if (result == MMSYSERR_NOERROR) {
        prepared = true;
        result = waveInAddBuffer(handle, &header, sizeof(header));
    }
    if (result == MMSYSERR_NOERROR) result = waveInStart(handle);
    if (result != MMSYSERR_NOERROR) {
        cleanup();
        return Result<std::vector<std::uint8_t>>::from_error("Could not start Windows capture: " + std::to_string(result));
    }
    const auto start = std::chrono::steady_clock::now();
    while ((header.dwFlags & WHDR_DONE) == 0) {
        if ((cancelled && cancelled()) || std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count() > seconds + 5) {
            const auto was_cancelled = cancelled && cancelled();
            cleanup();
            return Result<std::vector<std::uint8_t>>::from_error(was_cancelled ? "Windows capture cancelled" : "Windows capture timed out");
        }
        WaitForSingleObject(event, 100);
    }
    const auto recorded = std::min<std::size_t>(header.dwBytesRecorded, pcm.size());
    cleanup();
    if (recorded == 0) return Result<std::vector<std::uint8_t>>::from_error("Windows capture produced no audio");
    pcm.resize(recorded);
    auto wav = wav_header(static_cast<std::uint32_t>(pcm.size()), 16000, 1, 16);
    wav.insert(wav.end(), pcm.begin(), pcm.end());
    return Result<std::vector<std::uint8_t>>::from_value(std::move(wav));
#else
    (void)device;
    (void)seconds;
    (void)cancelled;
    return Result<std::vector<std::uint8_t>>::from_error("Native Windows audio is unavailable on this platform");
#endif
}

Result<void> NativeAudioSession::play(
    const AudioDevice& device,
    const std::vector<std::uint8_t>& wav,
    const std::function<bool()>& cancelled) {
#ifdef _WIN32
    int index = -1;
    if (!parse_device(device.id, "winmm:out:", index) || index >= static_cast<int>(waveOutGetNumDevs())) {
        return Result<void>::from_error("Invalid Windows playback device");
    }
    auto content = parse_wav(wav);
    if (!content.ok()) return Result<void>::from_error(content.error());
    auto event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (!event) return Result<void>::from_error("Could not create Windows audio event");
    HWAVEOUT handle = nullptr;
    const auto opened = waveOutOpen(&handle, static_cast<UINT>(index), &content.get().format, reinterpret_cast<DWORD_PTR>(event), 0, CALLBACK_EVENT);
    if (opened != MMSYSERR_NOERROR) {
        CloseHandle(event);
        return Result<void>::from_error("Could not open Windows playback device: " + std::to_string(opened));
    }
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->output = handle;
    }
    auto pcm = content.get().pcm;
    WAVEHDR header{};
    header.lpData = reinterpret_cast<LPSTR>(pcm.data());
    header.dwBufferLength = static_cast<DWORD>(pcm.size());
    bool prepared = false;
    const auto cleanup = [&] {
        waveOutReset(handle);
        if (prepared) waveOutUnprepareHeader(handle, &header, sizeof(header));
        waveOutClose(handle);
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->output = nullptr;
        }
        CloseHandle(event);
    };
    auto result = waveOutPrepareHeader(handle, &header, sizeof(header));
    if (result == MMSYSERR_NOERROR) {
        prepared = true;
        result = waveOutWrite(handle, &header, sizeof(header));
    }
    if (result != MMSYSERR_NOERROR) {
        cleanup();
        return Result<void>::from_error("Could not start Windows playback: " + std::to_string(result));
    }
    const auto bytes_per_second = content.get().format.nAvgBytesPerSec == 0 ? 1 : content.get().format.nAvgBytesPerSec;
    const auto expected_ms = static_cast<std::uint64_t>(pcm.size()) * 1000 / bytes_per_second;
    const auto timeout_ms = expected_ms + 10000;
    const auto start = std::chrono::steady_clock::now();
    while ((header.dwFlags & WHDR_DONE) == 0) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        if ((cancelled && cancelled()) || elapsed < 0 || static_cast<std::uint64_t>(elapsed) > timeout_ms) {
            const auto was_cancelled = cancelled && cancelled();
            cleanup();
            return Result<void>::from_error(was_cancelled ? "Windows playback cancelled" : "Windows playback timed out");
        }
        WaitForSingleObject(event, 100);
    }
    cleanup();
    return Result<void>::success();
#else
    (void)device;
    (void)wav;
    (void)cancelled;
    return Result<void>::from_error("Native Windows audio is unavailable on this platform");
#endif
}

void NativeAudioSession::cancel() {
#ifdef _WIN32
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->input) waveInReset(impl_->input);
    if (impl_->output) waveOutReset(impl_->output);
#endif
}

void NativeAudioSession::reset() {
}

} 
