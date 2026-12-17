// hyperspace_render — offline renderer and IR measurement CLI (BUILD_AND_WORKFLOW.md "CLI contract").
// Exit codes: 0 success, 1 runtime/I-O failure, 2 invalid arguments.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "Metrics.h"
#include "Wav.h"
#include "hyperspace/HyperSpaceReverb.h"
#include "hyperspace/Presets.h"

#ifndef HYPERSPACE_BUILD_ID
#define HYPERSPACE_BUILD_ID "unknown"
#endif

using namespace hyperspace;

namespace {

constexpr float kImpulseAmplitude = 0.25f;

void printHelp()
{
    std::cout <<
R"(hyperspace_render — HyperSpace Reverb offline renderer and IR metrics

Excitation (exactly one):
  --impulse               single impulse of amplitude 0.25 at t=0
  --noise-burst           seeded white-noise burst (0.25 peak, 50 ms)
  --drone                 synthesized sawtooth chord (A2/E3/A3), 4 s, 0.25 peak
  --input FILE.wav        mono/stereo WAV (PCM16/24/32, float32/64)

Options:
  --channel left|right|mono   excitation channel for generated signals (default mono)
  --rate HZ               sample rate for generated signals (default 48000; must match --input)
  --duration S            total length for generated signals (default 10)
  --tail S                seconds appended after --input (default 10)
  --seed N                noise seed (default 1)
  --preset NAME           factory preset (name or id); explicit parameters override it
  --dimension --size --decay --dispersion --diffusion --damping --wsize --wmotion
  --predelay --width --mix --output   parameters in physical units (see README)
  --block N               processing block size (default 512)
  --out FILE.wav          output (stereo); required
  --format float32|pcm24|pcm16   output sample format (default float32)
  --normalize             normalise the written file to -1 dBFS peak (audition only;
                          metrics are always computed from the unnormalised render)
  --metrics FILE.json     write metrics of the exact rendered output
  --list-presets          list factory presets and exit
  --help                  this text
)";
}

[[noreturn]] void fail(const std::string& msg, int code = 2)
{
    std::cerr << "hyperspace_render: " << msg << "\n";
    std::exit(code);
}

double parseNumber(const std::string& opt, const std::string& v)
{
    char* end = nullptr;
    const double d = std::strtod(v.c_str(), &end);
    if (end == v.c_str() || *end != '\0' || !std::isfinite(d)) fail("invalid number for " + opt + ": '" + v + "'");
    return d;
}

std::string jsonEscape(const std::string& s)
{
    std::string r;
    for (char c : s) {
        if (c == '"' || c == '\\') r += '\\';
        r += c;
    }
    return r;
}

} // namespace

int main(int argc, char** argv)
{
    std::map<std::string, std::string> opts;
    std::vector<std::string> flags;
    const std::map<std::string, ParamId> paramOpts = {
        {"--dimension", ParamId::dimension}, {"--size", ParamId::size}, {"--decay", ParamId::decay},
        {"--dispersion", ParamId::dispersion}, {"--diffusion", ParamId::diffusion}, {"--damping", ParamId::damping},
        {"--wsize", ParamId::wSize}, {"--wmotion", ParamId::wMotion}, {"--predelay", ParamId::preDelay},
        {"--width", ParamId::width}, {"--mix", ParamId::mix}, {"--output", ParamId::output}};
    const std::vector<std::string> valueOpts = {"--input", "--channel", "--rate", "--duration", "--tail", "--seed",
                                                "--preset", "--block", "--out", "--format", "--metrics"};
    const std::vector<std::string> flagOpts = {"--impulse", "--noise-burst", "--drone", "--normalize", "--list-presets", "--help", "-h"};

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        const bool isValue = paramOpts.count(a) || std::find(valueOpts.begin(), valueOpts.end(), a) != valueOpts.end();
        const bool isFlag = std::find(flagOpts.begin(), flagOpts.end(), a) != flagOpts.end();
        if (isValue) {
            if (i + 1 >= argc) fail("missing value for " + a);
            if (opts.count(a)) fail("option given twice: " + a);
            opts[a] = argv[++i];
        } else if (isFlag) {
            flags.push_back(a);
        } else {
            fail("unknown argument '" + a + "' (see --help)");
        }
    }
    auto has = [&](const std::string& f) { return std::find(flags.begin(), flags.end(), f) != flags.end(); };
    if (has("--help") || has("-h") || argc == 1) { printHelp(); return argc == 1 ? 2 : 0; }
    if (has("--list-presets")) {
        for (int i = 0; i < numFactoryPresets(); ++i) {
            const auto& p = factoryPreset(i);
            std::cout << p.id << "\t" << p.name << "\n";
        }
        return 0;
    }

    const int sources = (has("--impulse") ? 1 : 0) + (has("--noise-burst") ? 1 : 0) + (has("--drone") ? 1 : 0) + (opts.count("--input") ? 1 : 0);
    if (sources != 1) fail("specify exactly one of --impulse, --noise-burst, --drone, --input");
    if (!opts.count("--out")) fail("--out is required");

    // ---- parameters: defaults -> preset -> explicit overrides ----
    Parameters params;
    std::string presetName = "";
    if (opts.count("--preset")) {
        const int idx = findFactoryPreset(opts["--preset"].c_str());
        if (idx < 0) fail("unknown preset '" + opts["--preset"] + "' (see --list-presets)");
        params = factoryPreset(idx).params;
        presetName = factoryPreset(idx).name;
    }
    for (const auto& [opt, id] : paramOpts) {
        if (!opts.count(opt)) continue;
        const double v = parseNumber(opt, opts[opt]);
        const ParamInfo& info = paramInfo(id);
        if (v < info.minValue || v > info.maxValue) {
            std::ostringstream ss;
            ss << opt << " out of range [" << info.minValue << ", " << info.maxValue << "]: " << v;
            fail(ss.str());
        }
        params.set(id, static_cast<float>(v));
    }

    double rate = opts.count("--rate") ? parseNumber("--rate", opts["--rate"]) : 48000.0;
    const int block = opts.count("--block") ? static_cast<int>(parseNumber("--block", opts["--block"])) : 512;
    if (block < 1 || block > 65536) fail("--block must be in [1, 65536]");
    std::string channel = opts.count("--channel") ? opts["--channel"] : "mono";
    if (channel != "left" && channel != "right" && channel != "mono") fail("--channel must be left, right or mono");
    wav::SampleFormat fmt = wav::SampleFormat::float32;
    if (opts.count("--format")) {
        const auto& f = opts["--format"];
        if (f == "float32") fmt = wav::SampleFormat::float32;
        else if (f == "pcm24") fmt = wav::SampleFormat::pcm24;
        else if (f == "pcm16") fmt = wav::SampleFormat::pcm16;
        else fail("--format must be float32, pcm24 or pcm16");
    }

    // ---- excitation ----
    std::vector<float> inL, inR;
    std::string excitation;
    bool monoInput = false;
    if (opts.count("--input")) {
        wav::Audio in;
        std::string err;
        if (!wav::read(opts["--input"], in, err)) fail("input: " + err, 1);
        if (opts.count("--rate") && std::fabs(in.sampleRate - rate) > 0.5)
            fail("input sample rate " + std::to_string(in.sampleRate) + " Hz differs from --rate; resampling is not implemented");
        rate = in.sampleRate;
        const double tail = opts.count("--tail") ? parseNumber("--tail", opts["--tail"]) : 10.0;
        if (tail < 0 || tail > 600) fail("--tail must be in [0, 600] s");
        const std::size_t extra = static_cast<std::size_t>(std::llround(tail * rate));
        inL = in.channels[0];
        monoInput = in.channels.size() == 1;
        inR = monoInput ? std::vector<float>() : in.channels[1];
        inL.resize(inL.size() + extra, 0.0f);
        if (!monoInput) inR.resize(inR.size() + extra, 0.0f);
        excitation = "file:" + opts["--input"];
    } else {
        const double dur = opts.count("--duration") ? parseNumber("--duration", opts["--duration"]) : 10.0;
        if (dur <= 0 || dur > 600) fail("--duration must be in (0, 600] s");
        const std::size_t n = static_cast<std::size_t>(std::llround(dur * rate));
        std::vector<float> sig(n, 0.0f);
        if (has("--impulse")) {
            sig[0] = kImpulseAmplitude;
            excitation = "impulse";
        } else if (has("--noise-burst")) {
            const std::uint32_t seed = opts.count("--seed") ? static_cast<std::uint32_t>(parseNumber("--seed", opts["--seed"])) : 1u;
            std::uint32_t x = seed ? seed : 1u;
            const std::size_t len = std::min(n, static_cast<std::size_t>(0.05 * rate));
            for (std::size_t i = 0; i < len; ++i) { // xorshift32, uniform in [-0.25, 0.25]
                x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                sig[i] = kImpulseAmplitude * (static_cast<float>(x) / 4294967295.0f * 2.0f - 1.0f);
            }
            excitation = "noise_burst_50ms_seed" + std::to_string(seed);
        } else {
            const double freqs[3] = {110.0, 164.81, 220.0};
            const std::size_t len = std::min(n, static_cast<std::size_t>(4.0 * rate));
            for (std::size_t i = 0; i < len; ++i) {
                double v = 0;
                for (double f : freqs) {
                    const double ph = std::fmod(f * static_cast<double>(i) / rate, 1.0);
                    v += 2.0 * ph - 1.0;
                }
                const double t = static_cast<double>(i) / rate;
                const double env = std::min(1.0, t / 0.05) * std::min(1.0, (4.0 - t) / 0.3);
                sig[i] = static_cast<float>(kImpulseAmplitude / 3.0 * v * env);
            }
            excitation = "saw_drone_4s";
        }
        if (channel == "mono") { inL = sig; monoInput = true; }
        else if (channel == "left") { inL = sig; inR.assign(n, 0.0f); }
        else { inL.assign(n, 0.0f); inR = sig; }
        excitation += "_" + channel;
    }

    // ---- render ----
    HyperSpaceReverb reverb;
    reverb.setParameters(params);
    if (!reverb.prepare(PrepareSpec{rate, static_cast<unsigned>(block)}))
        fail("sample rate " + std::to_string(rate) + " Hz not supported (16 kHz .. 192 kHz)", 1);
    const std::size_t total = inL.size();
    wav::Audio out;
    out.sampleRate = rate;
    out.channels.assign(2, std::vector<float>(total));
    for (std::size_t pos = 0; pos < total; pos += static_cast<std::size_t>(block)) {
        const auto n = static_cast<unsigned>(std::min<std::size_t>(static_cast<std::size_t>(block), total - pos));
        reverb.setParameters(params);
        reverb.process(inL.data() + pos, monoInput ? nullptr : inR.data() + pos,
                       out.channels[0].data() + pos, out.channels[1].data() + pos, n);
    }
    const LineLengths lens = reverb.activeLineLengths();

    if (opts.count("--metrics")) {
        const auto m = metrics::analyze(out.channels[0], out.channels[1], rate);
        std::ofstream js(opts["--metrics"]);
        if (!js) fail("cannot write " + opts["--metrics"], 1);
        js << "{\n  \"tool\": \"hyperspace_render\",\n  \"build\": \"" << HYPERSPACE_BUILD_ID << "\",\n";
        js << "  \"excitation\": \"" << jsonEscape(excitation) << "\",\n  \"excitation_amplitude\": " << kImpulseAmplitude << ",\n";
        js << "  \"preset\": \"" << jsonEscape(presetName) << "\",\n  \"block_size\": " << block << ",\n";
        js << "  \"parameters\": {";
        const Parameters used = reverb.parameters();
        for (int i = 0; i < kNumParams; ++i)
            js << (i ? ", " : "") << "\"" << paramInfo(i).id << "\": " << used.get(static_cast<ParamId>(i));
        js << "},\n  \"line_lengths_samples\": [";
        for (int i = 0; i < kNumLines; ++i) js << (i ? ", " : "") << lens[static_cast<std::size_t>(i)];
        js << "],\n  \"allpass_stride\": " << reverb.allpassStride() << ",\n";
        js << "  \"diagnostics\": {\"faults\": " << reverb.diagnostics().faults << ", \"retunes\": " << reverb.diagnostics().retunes << "},\n";
        js << "  \"metrics\": ";
        metrics::writeJson(js, m, 2);
        js << "\n}\n";
    }

    if (has("--normalize")) {
        float pk = 0.0f;
        for (auto& c : out.channels) for (float v : c) pk = std::max(pk, std::fabs(v));
        if (pk > 0.0f) {
            const float g = std::pow(10.0f, -1.0f / 20.0f) / pk;
            for (auto& c : out.channels) for (float& v : c) v *= g;
        }
    }
    std::string err;
    if (!wav::write(opts["--out"], out, fmt, err)) fail(err, 1);
    std::cerr << "rendered " << total << " frames @ " << rate << " Hz -> " << opts["--out"] << "\n";
    return 0;
}
