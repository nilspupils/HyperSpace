#pragma once
// Minimal RIFF/WAVE reader/writer (no external codec library).
// Read: PCM 16/24/32-bit integer and IEEE float32/float64, mono or stereo (more channels
// are rejected). WAVE_FORMAT_EXTENSIBLE with PCM/float sub-format is accepted.
// Write: float32 or PCM24 stereo/mono.

#include <string>
#include <vector>

namespace hyperspace::wav {

struct Audio {
    double sampleRate = 48000.0;
    std::vector<std::vector<float>> channels; // channels[c][n]
    std::size_t frames() const { return channels.empty() ? 0 : channels[0].size(); }
};

enum class SampleFormat { float32, pcm24, pcm16 };

/// Returns false and sets `error` on failure.
bool read(const std::string& path, Audio& out, std::string& error);
bool write(const std::string& path, const Audio& audio, SampleFormat fmt, std::string& error);

} // namespace hyperspace::wav
