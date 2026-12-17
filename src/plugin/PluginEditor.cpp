#include "PluginEditor.h"

#include "Theme.h"
#include "hyperspace/Presets.h"

using hyperspace::ParamId;
using hyperspace::paramInfo;

namespace {
constexpr int kIdx(ParamId id) { return static_cast<int>(id); }
const int kPrimary[] = {kIdx(ParamId::size), kIdx(ParamId::decay), kIdx(ParamId::dispersion),
                        kIdx(ParamId::diffusion), kIdx(ParamId::damping)};
const int kSecondary[] = {kIdx(ParamId::wSize), kIdx(ParamId::wMotion), kIdx(ParamId::preDelay),
                          kIdx(ParamId::width), kIdx(ParamId::mix), kIdx(ParamId::output)};
} // namespace

// ---------------------------------------------------------------- look and feel
HyperSpaceLookAndFeel::HyperSpaceLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, theme::background);
    setColour(juce::Slider::textBoxTextColourId, theme::text);
    setColour(juce::Slider::textBoxOutlineColourId, theme::outline);
    setColour(juce::Slider::textBoxBackgroundColourId, theme::panel);
    setColour(juce::Label::textColourId, theme::text);
    setColour(juce::ComboBox::backgroundColourId, theme::panel);
    setColour(juce::ComboBox::outlineColourId, theme::outline);
    setColour(juce::ComboBox::textColourId, theme::text);
    setColour(juce::PopupMenu::backgroundColourId, theme::panel);
    setColour(juce::TextButton::buttonColourId, theme::panel);
    setColour(juce::ToggleButton::textColourId, theme::text);
    setColour(juce::ToggleButton::tickColourId, theme::accent);
}

void HyperSpaceLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start,
                                             float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(4.0f);
    const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float track = std::max(2.5f, radius * 0.12f);
    const auto accent = s.findColour(juce::Slider::rotarySliderFillColourId);

    juce::Path bg;
    bg.addCentredArc(c.x, c.y, radius - track, radius - track, 0.0f, start, end, true);
    g.setColour(theme::outline);
    g.strokePath(bg, juce::PathStrokeType(track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val;
    val.addCentredArc(c.x, c.y, radius - track, radius - track, 0.0f, start, angle, true);
    g.setColour(accent.withAlpha(s.isEnabled() ? 1.0f : 0.4f));
    g.strokePath(val, juce::PathStrokeType(track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const juce::Point<float> tip = c.getPointOnCircumference(radius - track * 2.2f, angle);
    g.setColour(theme::text);
    g.drawLine(juce::Line<float>(c.getPointOnCircumference(radius * 0.15f, angle), tip), 2.0f);
    if (s.hasKeyboardFocus(false)) {
        g.setColour(accent.withAlpha(0.6f));
        g.drawEllipse(bounds.withSizeKeepingCentre(radius * 2, radius * 2), 1.0f);
    }
}

// ---------------------------------------------------------------- knob
KnobSlider::KnobSlider()
{
    setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 20); // editable numeric entry
    setWantsKeyboardFocus(true);
    setColour(rotarySliderFillColourId, theme::accent);
}

bool KnobSlider::keyPressed(const juce::KeyPress& key)
{
    const auto range = getNormalisableRange();
    const double step = key.getModifiers().isShiftDown() ? 0.002 : 0.02;
    const double norm = range.convertTo0to1(static_cast<float>(getValue()));
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey) {
        setValue(range.convertFrom0to1(static_cast<float>(juce::jlimit(0.0, 1.0, norm + step))), juce::sendNotificationSync);
        return true;
    }
    if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey) {
        setValue(range.convertFrom0to1(static_cast<float>(juce::jlimit(0.0, 1.0, norm - step))), juce::sendNotificationSync);
        return true;
    }
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) {
        setValue(getDoubleClickReturnValue(), juce::sendNotificationSync);
        return true;
    }
    return juce::Slider::keyPressed(key);
}

// ---------------------------------------------------------------- editor
HyperSpaceAudioProcessorEditor::HyperSpaceAudioProcessorEditor(HyperSpaceAudioProcessor& p)
    : AudioProcessorEditor(&p), processor_(p)
{
    setLookAndFeel(&lnf_);
    for (int i = 0; i < hyperspace::kNumParams; ++i) {
        auto& c = controls_[static_cast<std::size_t>(i)];
        const auto& info = paramInfo(i);
        c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.state(), info.id, c.slider);
        c.slider.setDoubleClickReturnValue(true, info.defaultValue);
        c.slider.setTitle(info.name);
        c.slider.setTooltip(juce::String(info.name) + " (double-click or Delete: reset)");
        if (i == kIdx(ParamId::wSize) || i == kIdx(ParamId::wMotion)) c.slider.setColour(juce::Slider::rotarySliderFillColourId, theme::accentW);
        c.label.setText(info.name, juce::dontSendNotification);
        c.label.setJustificationType(juce::Justification::centred);
        c.label.attachToComponent(&c.slider, false);
        addAndMakeVisible(c.slider);
    }
    addAndMakeVisible(topology_);

    for (int i = 0; i < hyperspace::numFactoryPresets(); ++i) presetBox_.addItem(hyperspace::factoryPreset(i).name, i + 1);
    presetBox_.setTextWhenNothingSelected("Custom");
    presetBox_.setTitle("Factory preset");
    presetBox_.onChange = [this] {
        const int id = presetBox_.getSelectedId();
        if (id > 0 && id - 1 != processor_.currentPresetIndex()) processor_.applyPreset(id - 1);
        shownPreset_ = id - 1;
    };
    addAndMakeVisible(presetBox_);
    auto step = [this](int dir) {
        const int n = hyperspace::numFactoryPresets();
        const int cur = std::max(0, processor_.currentPresetIndex());
        processor_.applyPreset((cur + dir + n) % n);
        syncPresetBox();
    };
    prevButton_.onClick = [step] { step(-1); };
    nextButton_.onClick = [step] { step(+1); };
    prevButton_.setTitle("Previous preset");
    nextButton_.setTitle("Next preset");
    addAndMakeVisible(prevButton_);
    addAndMakeVisible(nextButton_);
    bypassAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor_.state(), HyperSpaceAudioProcessor::kBypassId, bypassButton_);
    addAndMakeVisible(bypassButton_);

    wHint_.setJustificationType(juce::Justification::centredLeft);
    wHint_.setColour(juce::Label::textColourId, theme::textDim);
    wHint_.setFont(juce::FontOptions(12.0f));
    addAndMakeVisible(wHint_);

    setResizable(true, true);
    setResizeLimits(720, 460, 1600, 1000);
    setSize(840, 520);
    syncPresetBox();
    timerCallback();
    startTimerHz(25); // bounded GUI refresh; reads parameter values only
}

HyperSpaceAudioProcessorEditor::~HyperSpaceAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void HyperSpaceAudioProcessorEditor::syncPresetBox()
{
    const int cur = processor_.currentPresetIndex();
    if (cur == shownPreset_) return;
    shownPreset_ = cur;
    if (cur >= 0) presetBox_.setSelectedId(cur + 1, juce::dontSendNotification);
    else presetBox_.setSelectedId(0, juce::dontSendNotification);
}

void HyperSpaceAudioProcessorEditor::timerCallback()
{
    const float d = processor_.state().getRawParameterValue("dimension")->load();
    topology_.setDimension(d);
    const bool active = d > 3.0f;
    if (active != wActive_ || wHint_.getText().isEmpty()) {
        wActive_ = active;
        for (int idx : {kIdx(ParamId::wSize), kIdx(ParamId::wMotion)}) {
            auto& c = controls_[static_cast<std::size_t>(idx)];
            // stay enabled: values and automation are kept, only the audible effect is absent
            c.slider.setAlpha(active ? 1.0f : 0.45f);
            c.label.setAlpha(active ? 1.0f : 0.45f);
        }
        wHint_.setText(active ? "W axis active" : "W axis inactive (Dimension <= 3): W Size / W Motion stored, no effect",
                       juce::dontSendNotification);
    }
    syncPresetBox();
}

void HyperSpaceAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(theme::background);
    auto header = getLocalBounds().removeFromTop(44);
    g.setColour(theme::text);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.drawText("HyperSpace Reverb", header.reduced(16, 0), juce::Justification::centredLeft);
    g.setColour(theme::outline);
    g.drawHorizontalLine(44, 0.0f, static_cast<float>(getWidth()));
}

void HyperSpaceAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop(44).reduced(12, 8);
    bypassButton_.setBounds(header.removeFromRight(90));
    header.removeFromRight(8);
    nextButton_.setBounds(header.removeFromRight(28));
    presetBox_.setBounds(header.removeFromRight(200).reduced(4, 0));
    prevButton_.setBounds(header.removeFromRight(28));

    area.reduce(12, 10);
    auto left = area.removeFromLeft(area.getWidth() * 2 / 5);
    auto dimArea = left.removeFromTop(left.getHeight() * 45 / 100);
    controls_[static_cast<std::size_t>(kIdx(ParamId::dimension))].slider.setBounds(dimArea.withTrimmedTop(20).reduced(dimArea.getWidth() / 6, 0));
    topology_.setBounds(left.reduced(4));

    area.removeFromLeft(12);
    auto primary = area.removeFromTop(area.getHeight() / 2);
    const int pw = primary.getWidth() / 5;
    // knob cells: label (22 px) above, square knob + text box, vertically centred in the row
    auto place = [](juce::Slider& s, juce::Rectangle<int> cell) {
        cell = cell.reduced(4);
        const int h = std::min(cell.getHeight() - 22, cell.getWidth() + 26);
        s.setBounds(cell.withSizeKeepingCentre(cell.getWidth(), h + 22).withTrimmedTop(22));
    };
    for (int idx : kPrimary) place(controls_[static_cast<std::size_t>(idx)].slider, primary.removeFromLeft(pw));
    wHint_.setBounds(area.removeFromTop(20));
    const int sw = area.getWidth() / 6;
    for (int idx : kSecondary) place(controls_[static_cast<std::size_t>(idx)].slider, area.removeFromLeft(sw));
}
