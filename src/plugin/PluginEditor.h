#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "TopologyView.h"

class HyperSpaceLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    HyperSpaceLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end,
                          juce::Slider&) override;
};

/// Rotary control with keyboard stepping (arrow keys, shift = fine) and double-click reset.
class KnobSlider final : public juce::Slider {
public:
    KnobSlider();
    bool keyPressed(const juce::KeyPress& key) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
};

class HyperSpaceAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit HyperSpaceAudioProcessorEditor(HyperSpaceAudioProcessor&);
    ~HyperSpaceAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncPresetBox();

    struct Control {
        KnobSlider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    HyperSpaceAudioProcessor& processor_;
    HyperSpaceLookAndFeel lnf_;
    std::array<Control, hyperspace::kNumParams> controls_;
    TopologyView topology_;
    juce::ComboBox presetBox_;
    juce::TextButton prevButton_{"<"}, nextButton_{">"};
    juce::ToggleButton bypassButton_{"Bypass"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment_;
    juce::Label wHint_;
    bool wActive_ = true;
    int shownPreset_ = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HyperSpaceAudioProcessorEditor)
};
