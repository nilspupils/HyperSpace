#include "PluginProcessor.h"

#include <cmath>

#include "PluginEditor.h"
#include "hyperspace/Presets.h"

using hyperspace::kNumParams;
using hyperspace::ParamId;
using hyperspace::paramInfo;

namespace {

juce::String formatValue(int index, float v)
{
    const auto& info = paramInfo(index);
    const juce::String unit(info.unit);
    if (index == static_cast<int>(ParamId::dimension)) return juce::String(v, 2) + "D";
    if (unit == "s") return v < 10.0f ? juce::String(v, 2) + " s" : juce::String(v, 1) + " s";
    if (unit == "ms") return juce::String(v, 1) + " ms";
    if (unit == "dB") return juce::String(v, 1) + " dB";
    if (unit == "%") return juce::String(v, 0) + " %";
    return juce::String(v, 2);
}

juce::NormalisableRange<float> rangeFor(int index)
{
    const auto& info = paramInfo(index);
    if (info.logarithmic) {
        const float lo = info.minValue, hi = info.maxValue;
        return {lo, hi,
                [](float a, float b, float x) { return a * std::pow(b / a, x); },
                [](float a, float b, float v) { return std::log(v / a) / std::log(b / a); },
                [](float a, float b, float v) { return juce::jlimit(a, b, v); }};
    }
    return {info.minValue, info.maxValue};
}

} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout HyperSpaceAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < kNumParams; ++i) {
        const auto& info = paramInfo(i);
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{info.id, 1}, info.name, rangeFor(i), info.defaultValue,
            juce::AudioParameterFloatAttributes()
                .withLabel(info.unit)
                .withStringFromValueFunction([i](float v, int) { return formatValue(i, v); })
                .withValueFromStringFunction([](const juce::String& s) { return s.getFloatValue(); })));
    }
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{kBypassId, 1}, "Bypass", false));
    return layout;
}

HyperSpaceAudioProcessor::HyperSpaceAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "HyperSpaceReverbState", createLayout())
{
    for (int i = 0; i < kNumParams; ++i) raw_[static_cast<std::size_t>(i)] = apvts_.getRawParameterValue(paramInfo(i).id);
    bypassParam_ = dynamic_cast<juce::AudioParameterBool*>(apvts_.getParameter(kBypassId));
    jassert(bypassParam_ != nullptr);
}

bool HyperSpaceAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void HyperSpaceAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    dryScratch_.setSize(2, kChunkSize, false, true, false);
    core_.setParameters(readParameters());
    corePrepared_ = core_.prepare({sampleRate, static_cast<unsigned>(juce::jlimit(1, kChunkSize, samplesPerBlock))});
    bypassMix_ = bypassParam_->get() ? 1.0f : 0.0f;
    bypassStep_ = static_cast<float>(1.0 / std::max(1.0, 0.030 * sampleRate));
    setLatencySamples(0); // dry path has no latency; pre-delay is an intentional wet effect
}

void HyperSpaceAudioProcessor::releaseResources() {}

void HyperSpaceAudioProcessor::reset()
{
    if (corePrepared_) core_.reset(); // bounded: O(preallocated delay memory)
}

hyperspace::Parameters HyperSpaceAudioProcessor::readParameters() const noexcept
{
    hyperspace::Parameters p;
    for (int i = 0; i < kNumParams; ++i)
        p.set(static_cast<ParamId>(i), raw_[static_cast<std::size_t>(i)]->load(std::memory_order_relaxed));
    return p; // the core sanitises again (NaN/Inf -> default, clamp)
}

void HyperSpaceAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (n <= 0 || numOut < 2 || buffer.getNumChannels() < 2) return;
    const bool monoIn = numIn < 2;
    float* outL = buffer.getWritePointer(0);
    float* outR = buffer.getWritePointer(1);

    if (!corePrepared_) { // unsupported sample rate: unity dry passthrough
        if (monoIn) buffer.copyFrom(1, 0, buffer, 0, 0, n);
        return;
    }

    core_.setParameters(readParameters()); // block-rate delivery; the core smooths per sample
    const float bypassTarget = bypassParam_->get() ? 1.0f : 0.0f;

    for (int pos = 0; pos < n; pos += kChunkSize) {
        const int m = std::min(kChunkSize, n - pos);
        float* dL = dryScratch_.getWritePointer(0);
        float* dR = dryScratch_.getWritePointer(1);
        juce::FloatVectorOperations::copy(dL, outL + pos, m);
        juce::FloatVectorOperations::copy(dR, monoIn ? outL + pos : outR + pos, m);
        core_.process(dL, monoIn ? nullptr : dR, outL + pos, outR + pos, static_cast<unsigned>(m));

        if (bypassMix_ != bypassTarget || bypassMix_ > 0.0f) {
            for (int i = 0; i < m; ++i) {
                if (bypassMix_ < bypassTarget) bypassMix_ = std::min(bypassTarget, bypassMix_ + bypassStep_);
                else if (bypassMix_ > bypassTarget) bypassMix_ = std::max(bypassTarget, bypassMix_ - bypassStep_);
                const float b = bypassMix_;
                outL[pos + i] = (1.0f - b) * outL[pos + i] + b * dL[i];
                outR[pos + i] = (1.0f - b) * outR[pos + i] + b * dR[i];
            }
        }
    }
}

int HyperSpaceAudioProcessor::getNumPrograms() { return hyperspace::numFactoryPresets(); }

void HyperSpaceAudioProcessor::setCurrentProgram(int index)
{
    if (index >= 0 && index < hyperspace::numFactoryPresets()) applyPreset(index);
}

const juce::String HyperSpaceAudioProcessor::getProgramName(int index)
{
    return hyperspace::factoryPreset(index).name;
}

void HyperSpaceAudioProcessor::applyPreset(int index)
{
    const auto& preset = hyperspace::factoryPreset(index);
    for (int i = 0; i < kNumParams; ++i) {
        auto* param = apvts_.getParameter(paramInfo(i).id);
        const float v = preset.params.get(static_cast<ParamId>(i));
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1(v));
        param->endChangeGesture();
    }
    currentProgram_.store(index);
}

void HyperSpaceAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto st = apvts_.copyState();
    st.setProperty("schemaVersion", kStateSchemaVersion, nullptr);
    st.setProperty("pluginVersion", JucePlugin_VersionString, nullptr);
    const int prog = currentProgram_.load();
    st.setProperty("presetId", prog >= 0 ? juce::String(hyperspace::factoryPreset(prog).id) : juce::String(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary(*xml, destData);
}

void HyperSpaceAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts_.state.getType())) return; // malformed: keep current state
    const auto tree = juce::ValueTree::fromXml(*xml);
    // Schema 1 (and older states without a version) store <PARAM id=".." value=".."/>.
    // Missing, non-numeric or non-finite values fall back to defaults; all are clamped.
    auto findValue = [&tree](const juce::String& id, float& out) {
        for (const auto& child : tree)
            if (child.hasProperty("id") && child["id"].toString() == id && child.hasProperty("value")) {
                const auto var = child["value"];
                const double d = var.isString() ? var.toString().getDoubleValue() : static_cast<double>(var);
                if (!std::isfinite(d)) return false;
                out = static_cast<float>(d);
                return true;
            }
        return false;
    };
    for (int i = 0; i < kNumParams; ++i) {
        const auto& info = paramInfo(i);
        float v = info.defaultValue;
        if (findValue(info.id, v)) v = hyperspace::sanitizeParam(static_cast<ParamId>(i), v);
        else v = info.defaultValue;
        auto* param = apvts_.getParameter(info.id);
        param->setValueNotifyingHost(param->convertTo0to1(v));
    }
    float bypass = 0.0f;
    findValue(kBypassId, bypass);
    bypassParam_->setValueNotifyingHost(bypass >= 0.5f ? 1.0f : 0.0f);
    const auto presetId = tree.getProperty("presetId").toString();
    currentProgram_.store(presetId.isEmpty() ? -1 : hyperspace::findFactoryPreset(presetId.toRawUTF8()));
}

juce::AudioProcessorEditor* HyperSpaceAudioProcessor::createEditor() { return new HyperSpaceAudioProcessorEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HyperSpaceAudioProcessor(); }
