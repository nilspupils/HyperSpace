// P01: loads the built HyperSpace Reverb VST3 through JUCE's VST3 hosting code (as a DAW
// would) and checks: identity, parameters, bus layouts, processing vs. the portable core,
// presets, bypass, state round-trip, malformed state, rapid re-initialisation, sample rates,
// and (only if an X display is available) editor open/close.
// Usage: hyperspace_plugin_hosttest "/path/to/HyperSpace Reverb.vst3"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "hyperspace/HyperSpaceReverb.h"
#include "hyperspace/Parameters.h"
#include "hyperspace/Presets.h"

namespace {

int g_failures = 0, g_checks = 0;

void check(bool ok, const juce::String& what)
{
    ++g_checks;
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (!ok) ++g_failures;
}

juce::AudioProcessorParameter* findParam(juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* prm : p.getParameters())
        if (prm->getName(64) == name) return prm;
    return nullptr;
}

float toNormalised(int index, float v)
{
    const auto& info = hyperspace::paramInfo(index);
    if (info.logarithmic) return std::log(v / info.minValue) / std::log(info.maxValue / info.minValue);
    return (v - info.minValue) / (info.maxValue - info.minValue);
}

float fromNormalised(int index, float x)
{
    const auto& info = hyperspace::paramInfo(index);
    if (info.logarithmic) return info.minValue * std::pow(info.maxValue / info.minValue, x);
    return juce::NormalisableRange<float>(info.minValue, info.maxValue).convertFrom0to1(x);
}

std::vector<float> noise(int n, unsigned seed, float amp)
{
    std::vector<float> v(static_cast<std::size_t>(n));
    unsigned s = seed;
    for (auto& x : v) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; x = amp * (static_cast<float>(s) / 4294967295.0f * 2.0f - 1.0f); }
    return v;
}

/// Renders `in` (mono if numIn == 1) through the plugin in blocks; returns stereo output.
juce::AudioBuffer<float> renderPlugin(juce::AudioPluginInstance& p, const std::vector<float>& inL,
                                      const std::vector<float>& inR, int numIn, int block)
{
    const int n = static_cast<int>(inL.size());
    juce::AudioBuffer<float> out(2, n);
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < n; pos += block) {
        const int m = std::min(block, n - pos);
        juce::AudioBuffer<float> view(buf.getArrayOfWritePointers(), 2, m);
        view.clear();
        view.copyFrom(0, 0, inL.data() + pos, m);
        if (numIn == 2) view.copyFrom(1, 0, inR.data() + pos, m);
        p.processBlock(view, midi);
        out.copyFrom(0, pos, view, 0, 0, m);
        out.copyFrom(1, pos, view, 1, 0, m);
    }
    return out;
}

double maxDiff(const juce::AudioBuffer<float>& a, const std::vector<float>& l, const std::vector<float>& r)
{
    double m = 0;
    for (int i = 0; i < a.getNumSamples(); ++i) {
        m = std::max(m, std::fabs(static_cast<double>(a.getSample(0, i)) - l[static_cast<std::size_t>(i)]));
        m = std::max(m, std::fabs(static_cast<double>(a.getSample(1, i)) - r[static_cast<std::size_t>(i)]));
    }
    return m;
}

bool setLayout(juce::AudioPluginInstance& p, const juce::AudioChannelSet& in)
{
    p.releaseResources(); // VST3: bus arrangements may only change while inactive
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add(in);
    layout.outputBuses.add(juce::AudioChannelSet::stereo());
    return p.setBusesLayout(layout);
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: %s plugin.vst3\n", argv[0]); return 2; }
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, juce::String::fromUTF8(argv[1]));
    std::printf("[P01] VST3 host test: %s\n", argv[1]);
    check(types.size() == 1, "scan finds exactly one plugin in the bundle");
    if (types.isEmpty()) return 1;
    const auto& desc = *types[0];
    check(desc.name == "HyperSpace Reverb", "name: " + desc.name);
    check(desc.manufacturerName == "HyperSpace Dev", "manufacturer: " + desc.manufacturerName);
    check(!desc.isInstrument, "is an effect (not instrument)");
    std::printf("  info uid=%s category=%s version=%s\n", desc.createIdentifierString().toRawUTF8(),
                desc.category.toRawUTF8(), desc.version.toRawUTF8());

    juce::String err;
    auto plugin = format.createInstanceFromDescription(desc, 48000.0, 512, err);
    check(plugin != nullptr, "instantiate (" + err + ")");
    if (!plugin) return 1;

    // Parameters: 12 core parameters + bypass, in the stable order, with defaults.
    for (int i = 0; i < hyperspace::kNumParams; ++i) {
        const auto& info = hyperspace::paramInfo(i);
        auto* prm = findParam(*plugin, info.name);
        check(prm != nullptr, juce::String("parameter present: ") + info.name);
        if (prm) {
            const float expect = toNormalised(i, info.defaultValue);
            check(std::fabs(prm->getDefaultValue() - expect) < 1e-5f && std::fabs(prm->getValue() - expect) < 1e-5f,
                  juce::String("default of ") + info.name + " = " + prm->getText(prm->getValue(), 32));
            check(prm->isAutomatable(), juce::String(info.name) + " automatable");
        }
    }
    check(plugin->getBypassParameter() != nullptr, "host bypass parameter exposed");
    check(plugin->getTailLengthSeconds() >= 120.0, "tail length >= 120 s: " + juce::String(plugin->getTailLengthSeconds()));
    check(plugin->getLatencySamples() == 0, "latency 0 samples");
    check(plugin->getNumPrograms() == hyperspace::numFactoryPresets(), "factory programs: " + juce::String(plugin->getNumPrograms()));

    // Layouts.
    check(setLayout(*plugin, juce::AudioChannelSet::stereo()), "stereo -> stereo layout accepted");
    check(setLayout(*plugin, juce::AudioChannelSet::mono()), "mono -> stereo layout accepted");
    check(!setLayout(*plugin, juce::AudioChannelSet::create5point1()), "5.1 input rejected");

    // Processing equals the portable core (default parameters, exact float values).
    const int n = 48000 * 3;
    auto inL = noise(n, 7, 0.25f), inR = noise(n, 8, 0.25f);
    for (int numIn : {2, 1}) {
        setLayout(*plugin, numIn == 2 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono());
        plugin->prepareToPlay(48000.0, 512);
        plugin->reset();
        std::printf("  info layout in=%d out=%d\n", plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
        const auto out = renderPlugin(*plugin, inL, inR, numIn, 512);
        // The host transports normalised floats; map them back exactly like the plugin does
        // (JUCE NormalisableRange) so the comparison isolates the processing path.
        hyperspace::Parameters hp;
        for (int k = 0; k < hyperspace::kNumParams; ++k)
            hp.set(static_cast<hyperspace::ParamId>(k), fromNormalised(k, findParam(*plugin, hyperspace::paramInfo(k).name)->getValue()));
        hyperspace::HyperSpaceReverb core;
        core.setParameters(hp);
        core.prepare({48000.0, 512});
        std::vector<float> l(static_cast<std::size_t>(n)), r(static_cast<std::size_t>(n));
        for (int pos = 0; pos < n; pos += 512) {
            const int m = std::min(512, n - pos);
            core.process(inL.data() + pos, numIn == 2 ? inR.data() + pos : nullptr, l.data() + pos, r.data() + pos, static_cast<unsigned>(m));
        }
        const double d = maxDiff(out, l, r);
        check(d == 0.0, juce::String(numIn == 2 ? "stereo" : "mono") + " plugin output == core output (max diff " + juce::String(d) + ")");
    }
    setLayout(*plugin, juce::AudioChannelSet::stereo());

    // mix = 0, output = 0 dB -> unity dry.
    plugin->prepareToPlay(48000.0, 256);
    findParam(*plugin, "Mix")->setValueNotifyingHost(0.0f);
    {
        const auto out = renderPlugin(*plugin, inL, inR, 2, 256);
        double tail = 0;
        for (int i = 4800; i < n; ++i) tail = std::max({tail, std::fabs(static_cast<double>(out.getSample(0, i)) - inL[static_cast<std::size_t>(i)]), std::fabs(static_cast<double>(out.getSample(1, i)) - inR[static_cast<std::size_t>(i)])});
        check(tail <= 1e-6, "mix 0 % == dry (max diff " + juce::String(tail) + ")");
    }
    // Bypass: after the 30 ms ramp the output equals the input.
    findParam(*plugin, "Mix")->setValueNotifyingHost(1.0f);
    plugin->getBypassParameter()->setValueNotifyingHost(1.0f);
    {
        const auto out = renderPlugin(*plugin, inL, inR, 2, 256);
        double tail = 0, step = 0;
        for (int i = 1; i < n; ++i) step = std::max(step, std::fabs(static_cast<double>(out.getSample(0, i) - out.getSample(0, i - 1))));
        for (int i = 4800; i < n; ++i) tail = std::max(tail, std::fabs(static_cast<double>(out.getSample(0, i)) - inL[static_cast<std::size_t>(i)]));
        check(tail == 0.0, "bypass == dry after ramp (max diff " + juce::String(tail) + ")");
        check(step < 1.0, "bypass ramp has no jump larger than the input range (max step " + juce::String(step) + ")");
    }
    plugin->getBypassParameter()->setValueNotifyingHost(0.0f);

    // Presets: every factory preset applies all its values.
    // Program 0 (Init) is selected last: re-selecting the currently active program is a
    // no-op in VST3 hosting, and Init is active after instantiation.
    for (int j = 1; j <= plugin->getNumPrograms(); ++j) {
        const int i = j % plugin->getNumPrograms();
        plugin->setCurrentProgram(i);
        const auto& pr = hyperspace::factoryPreset(i);
        bool ok = plugin->getProgramName(i) == pr.name;
        for (int k = 0; k < hyperspace::kNumParams; ++k) {
            auto* prm = findParam(*plugin, hyperspace::paramInfo(k).name);
            ok = ok && std::fabs(prm->getValue() - toNormalised(k, pr.params.get(static_cast<hyperspace::ParamId>(k)))) < 1e-4f;
        }
        check(ok, juce::String("preset applied: ") + pr.name);
    }

    // State round-trip into a fresh instance: parameters and rendered output identical.
    plugin->setCurrentProgram(hyperspace::findFactoryPreset("Event Horizon"));
    findParam(*plugin, "Dimension")->setValueNotifyingHost(0.83f);
    findParam(*plugin, "Width")->setValueNotifyingHost(0.4f);
    juce::MemoryBlock state;
    plugin->getStateInformation(state);
    auto second = format.createInstanceFromDescription(desc, 48000.0, 512, err);
    check(second != nullptr, "second instance");
    second->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    bool same = true;
    for (int k = 0; k < hyperspace::kNumParams; ++k) {
        const juce::String name = hyperspace::paramInfo(k).name;
        same = same && std::fabs(findParam(*plugin, name)->getValue() - findParam(*second, name)->getValue()) < 1e-6f;
    }
    check(same, "state round-trip restores all parameters");
    plugin->prepareToPlay(48000.0, 512);
    second->prepareToPlay(48000.0, 512);
    plugin->reset();
    second->reset();
    {
        const auto a = renderPlugin(*plugin, inL, inR, 2, 512);
        const auto b = renderPlugin(*second, inL, inR, 2, 512);
        std::vector<float> bl(b.getReadPointer(0), b.getReadPointer(0) + n), br(b.getReadPointer(1), b.getReadPointer(1) + n);
        check(maxDiff(a, bl, br) == 0.0, "restored instance renders identically after reset");
    }
    // Malformed state must not crash or change parameters.
    {
        const float before = findParam(*second, "Dimension")->getValue();
        std::vector<char> junk(300);
        for (std::size_t i = 0; i < junk.size(); ++i) junk[i] = static_cast<char>((i * 73) & 0xFF);
        second->setStateInformation(junk.data(), static_cast<int>(junk.size()));
        second->setStateInformation(nullptr, 0);
        check(findParam(*second, "Dimension")->getValue() == before, "malformed state ignored");
    }

    // Rapid re-initialisation and sample-rate matrix, including zero-size blocks.
    bool finite = true;
    for (int rep = 0; rep < 40; ++rep) {
        const double rates[] = {44100.0, 48000.0, 96000.0, 192000.0};
        const double sr = rates[rep % 4];
        plugin->releaseResources();
        plugin->prepareToPlay(sr, 64 << (rep % 6));
        juce::AudioBuffer<float> b(2, 1024);
        juce::MidiBuffer midi;
        for (int k = 0; k < 4; ++k) {
            b.copyFrom(0, 0, inL.data(), 1024);
            b.copyFrom(1, 0, inR.data(), 1024);
            plugin->processBlock(b, midi);
            juce::AudioBuffer<float> empty(2, 0);
            plugin->processBlock(empty, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 1024; ++i) finite = finite && std::isfinite(b.getSample(c, i));
        }
    }
    check(finite, "40 rapid prepare/release cycles at 44.1-192 kHz, block 64-2048, zero-size blocks: finite output");

    // Editor open/close needs a display: an X display on Linux, always present on Windows/macOS.
#if defined(_WIN32) || defined(__APPLE__)
    const bool hasDisplay = true;
#else
    const bool hasDisplay = std::getenv("DISPLAY") != nullptr;
#endif
    if (hasDisplay) {
        for (int rep = 0; rep < 3; ++rep) {
            std::unique_ptr<juce::AudioProcessorEditor> ed(plugin->createEditorAndMakeActive());
            check(ed != nullptr, "editor created");
            if (ed) {
                ed->setSize(720, 460);
                ed->setSize(1200, 700);
            }
        }
    } else {
        std::printf("  NOT RUN editor open/close (no DISPLAY)\n");
    }

    second.reset();
    plugin.reset();
    std::printf("[P01] %s (%d checks, %d failures)\n", g_failures ? "FAILED" : "PASSED", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
