#pragma once

#include "personal_ai/voice.h"

#include <functional>
#include <memory>
#include <vector>

namespace personal_ai {

class NativeAudioSession {
public:
    NativeAudioSession();
    ~NativeAudioSession();

    Result<std::vector<AudioDevice>> discover_devices();
    Result<std::vector<std::uint8_t>> capture(
        const AudioDevice& device,
        int seconds,
        const std::function<bool()>& cancelled);
    Result<void> play(
        const AudioDevice& device,
        const std::vector<std::uint8_t>& wav,
        const std::function<bool()>& cancelled);
    void cancel();
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} 
