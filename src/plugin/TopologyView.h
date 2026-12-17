#pragma once
// Topology graphic: the 16 hypercube vertices projected to 2D. Vertex positions are
// p_i = sum_k bit_k(i) * g_k(D) * axis_k, so the figure unfolds continuously from a line
// (D=1, 2 vertices) to a square (4), cube (8) and tesseract (16). Edge opacity = coupling g_k.
// W edges use a distinct colour and dashes. Pure GUI: reads a dimension value, no DSP access.

#include <juce_gui_basics/juce_gui_basics.h>

class TopologyView final : public juce::Component {
public:
    void setDimension(float d);
    void paint(juce::Graphics& g) override;

private:
    float dimension_ = 2.5f;
};
