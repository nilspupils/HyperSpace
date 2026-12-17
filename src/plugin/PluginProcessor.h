#pragma once
// JUCE adapter: host parameters, state, buses, bypass. All signal processing lives in the
// portable hyperspace_dsp core (HyperSpaceReverb). No DSP is duplicated here.

#include <array>
#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "hyperspace/HyperSpaceReverb.h"
#include "hyperspace/Parameters.h"

class HyperSpaceAudioProcessor final : public juce::AudioProcessor {
public:
    static constexpr int kStateSchemaVersion = 1;
    static constexpr int kChunkSize = 2048;          // bounded sub-block size (scratch memory)
    static constexpr const char* kBypassId = "bypass";

    HyperSpaceAudioProcessor();
    ~HyperSpaceAudioProcessor() override = default;

    // AudioProcessor
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HyperSpace Reverb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return hyperspace::HyperSpaceReverb::tailLengthSeconds(); }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram_.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam_; }

    juce::AudioProcessorValueTreeState& state() noexcept { return apvts_; }
    /// Applies a complete factory preset (message thread). Every parameter is set, so the
    /// audio thread sees one coherent target set at its next block.
    void applyPreset(int index);
    /// Last preset applied (or -1 if parameters were edited / restored without a preset id).
    int currentPresetIndex() const noexcept { return currentProgram_.load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    hyperspace::Parameters readParameters() const noexcept;

    juce::AudioProcessorValueTreeState apvts_;
    std::array<std::atomic<float>*, hyperspace::kNumParams> raw_{};
    juce::AudioParameterBool* bypassParam_ = nullptr;

    hyperspace::HyperSpaceReverb core_;
    bool corePrepared_ = false;
    juce::AudioBuffer<float> dryScratch_;   // allocated in prepareToPlay, never resized in processBlock
    float bypassMix_ = 0.0f;                // 0 = processed, 1 = bypassed (30 ms linear ramp)
    float bypassStep_ = 1.0f;
    std::atomic<int> currentProgram_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HyperSpaceAudioProcessor)
};
