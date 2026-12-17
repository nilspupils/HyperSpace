#include "Wav.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>

namespace hyperspace::wav {
namespace {

std::uint32_t le32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<std::uint32_t>(p[3]) << 24); }
std::uint16_t le16(const unsigned char* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }

void put32(std::vector<unsigned char>& b, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<unsigned char>((v >> (8 * i)) & 0xFF));
}
void put16(std::vector<unsigned char>& b, std::uint16_t v)
{
    b.push_back(static_cast<unsigned char>(v & 0xFF));
    b.push_back(static_cast<unsigned char>(v >> 8));
}

} // namespace

bool read(const std::string& path, Audio& out, std::string& error)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) { error = "cannot open '" + path + "'"; return false; }
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0) {
        error = "not a RIFF/WAVE file";
        return false;
    }
    std::uint16_t format = 0, channels = 0, bits = 0;
    std::uint32_t rate = 0;
    const unsigned char* data = nullptr;
    std::size_t dataSize = 0;
    std::size_t pos = 12;
    while (pos + 8 <= d.size()) {
        const unsigned char* ck = d.data() + pos;
        std::size_t size = le32(ck + 4);
        const std::size_t body = pos + 8;
        if (body + size > d.size()) size = d.size() - body; // tolerate truncated data chunk
        if (std::memcmp(ck, "fmt ", 4) == 0 && size >= 16) {
            format = le16(ck + 8);
            channels = le16(ck + 10);
            rate = le32(ck + 12);
            bits = le16(ck + 22);
            if (format == 0xFFFE && size >= 40) format = le16(ck + 8 + 24); // extensible sub-format
        } else if (std::memcmp(ck, "data", 4) == 0) {
            data = ck + 8;
            dataSize = size;
        }
        pos = body + size + (size & 1);
    }
    if (format == 0 || data == nullptr) { error = "missing fmt or data chunk"; return false; }
    if (channels < 1 || channels > 2) { error = "only mono/stereo WAV supported (file has " + std::to_string(channels) + " channels)"; return false; }
    const bool isFloat = format == 3;
    if (!(format == 1 || isFloat)) { error = "unsupported WAV format tag " + std::to_string(format); return false; }
    if (isFloat ? !(bits == 32 || bits == 64) : !(bits == 16 || bits == 24 || bits == 32)) {
        error = "unsupported bit depth " + std::to_string(bits);
        return false;
    }
    if (rate == 0) { error = "invalid sample rate"; return false; }
    const std::size_t bps = bits / 8u;
    const std::size_t frames = dataSize / (bps * channels);
    out.sampleRate = rate;
    out.channels.assign(channels, std::vector<float>(frames));
    for (std::size_t n = 0; n < frames; ++n)
        for (std::size_t c = 0; c < channels; ++c) {
            const unsigned char* p = data + (n * channels + c) * bps;
            float v = 0.0f;
            if (isFloat && bits == 32) { std::memcpy(&v, p, 4); }
            else if (isFloat) { double dv; std::memcpy(&dv, p, 8); v = static_cast<float>(dv); }
            else if (bits == 16) v = static_cast<float>(static_cast<std::int16_t>(le16(p))) / 32768.0f;
            else if (bits == 24) {
                std::int32_t s = p[0] | (p[1] << 8) | (p[2] << 16);
                if (s & 0x800000) s -= 0x1000000;
                v = static_cast<float>(s) / 8388608.0f;
            } else v = static_cast<float>(static_cast<std::int32_t>(le32(p)) / 2147483648.0);
            out.channels[c][n] = v;
        }
    return true;
}

bool write(const std::string& path, const Audio& audio, SampleFormat fmt, std::string& error)
{
    const std::uint16_t channels = static_cast<std::uint16_t>(audio.channels.size());
    if (channels < 1 || channels > 2) { error = "write: need 1 or 2 channels"; return false; }
    const std::uint16_t bits = fmt == SampleFormat::float32 ? 32 : (fmt == SampleFormat::pcm24 ? 24 : 16);
    const std::uint16_t tag = fmt == SampleFormat::float32 ? 3 : 1;
    const std::size_t frames = audio.frames();
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(frames * channels * (bits / 8u));
    std::vector<unsigned char> b;
    b.reserve(44 + dataBytes);
    b.insert(b.end(), {'R', 'I', 'F', 'F'});
    put32(b, 36 + dataBytes);
    b.insert(b.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    put32(b, 16);
    put16(b, tag);
    put16(b, channels);
    const auto rate = static_cast<std::uint32_t>(std::lround(audio.sampleRate));
    put32(b, rate);
    put32(b, rate * channels * (bits / 8u));
    put16(b, static_cast<std::uint16_t>(channels * (bits / 8u)));
    put16(b, bits);
    b.insert(b.end(), {'d', 'a', 't', 'a'});
    put32(b, dataBytes);
    for (std::size_t n = 0; n < frames; ++n)
        for (std::size_t c = 0; c < channels; ++c) {
            float v = audio.channels[c][n];
            if (fmt == SampleFormat::float32) {
                std::uint32_t u;
                std::memcpy(&u, &v, 4);
                put32(b, u);
            } else {
                // integer formats clip at full scale (documented; measurement files use float32)
                if (!(v > -1.0f)) v = -1.0f;
                if (v > 1.0f) v = 1.0f;
                if (fmt == SampleFormat::pcm24) {
                    auto s = static_cast<std::int32_t>(std::lround(static_cast<double>(v) * 8388607.0));
                    b.push_back(static_cast<unsigned char>(s & 0xFF));
                    b.push_back(static_cast<unsigned char>((s >> 8) & 0xFF));
                    b.push_back(static_cast<unsigned char>((s >> 16) & 0xFF));
                } else {
                    auto s = static_cast<std::int16_t>(std::lround(static_cast<double>(v) * 32767.0));
                    put16(b, static_cast<std::uint16_t>(s));
                }
            }
        }
    std::ofstream f(path, std::ios::binary);
    if (!f) { error = "cannot write '" + path + "'"; return false; }
    f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
    if (!f) { error = "write failed for '" + path + "'"; return false; }
    return true;
}

} // namespace hyperspace::wav
