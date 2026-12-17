#include "TopologyView.h"

#include "Theme.h"
#include "hyperspace/Topology.h"

void TopologyView::setDimension(float d)
{
    if (std::abs(d - dimension_) < 1.0e-4f) return;
    dimension_ = d;
    repaint();
}

void TopologyView::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(8.0f);
    g.setColour(theme::panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);

    const auto cpl = hyperspace::couplingForDimension(dimension_);
    // Fixed, readable 2D axis directions (unit: fraction of the view size).
    const juce::Point<float> axes[4] = {{0.46f, 0.0f}, {0.0f, 0.42f}, {0.22f, -0.16f}, {-0.13f, -0.20f}};
    const float scale = std::min(bounds.getWidth(), bounds.getHeight());
    juce::Point<float> pos[hyperspace::kNumLines];
    juce::Point<float> centroid;
    for (int i = 0; i < hyperspace::kNumLines; ++i) {
        juce::Point<float> p;
        for (int k = 0; k < 4; ++k)
            if (i & (1 << k)) p += axes[k] * (cpl.g[k] * scale);
        pos[i] = p;
        centroid += p / static_cast<float>(hyperspace::kNumLines);
    }
    const auto offset = bounds.getCentre() - centroid;
    for (auto& p : pos) p += offset;

    // Edges: one per vertex pair differing in bit k, opacity = coupling of axis k.
    for (int k = 0; k < 4; ++k) {
        const float alpha = cpl.g[k];
        if (alpha <= 0.0f) continue;
        const auto colour = (k == 3 ? theme::accentW : theme::accent).withAlpha(0.25f + 0.75f * alpha);
        g.setColour(colour);
        for (int i = 0; i < hyperspace::kNumLines; ++i) {
            if (i & (1 << k)) continue;
            const int j = i | (1 << k);
            // only draw edges whose lower vertex is itself reachable
            bool reachable = true;
            for (int b = 0; b < 4; ++b)
                if ((i & (1 << b)) && cpl.g[b] <= 0.0f) reachable = false;
            if (!reachable) continue;
            const juce::Line<float> line(pos[i], pos[j]);
            if (k == 3) {
                const float dashes[] = {5.0f, 4.0f};
                g.drawDashedLine(line, dashes, 2, 1.5f);
            } else {
                g.drawLine(line, 1.6f);
            }
        }
    }
    int reachableCount = 0;
    for (int i = 0; i < hyperspace::kNumLines; ++i) {
        float w = 1.0f;
        for (int b = 0; b < 4; ++b)
            if (i & (1 << b)) w *= cpl.g[b];
        if (w <= 0.0f) continue;
        ++reachableCount;
        const float r = 3.0f + 2.5f * w;
        g.setColour((i & 8) ? theme::accentW : theme::text);
        g.fillEllipse(pos[i].x - r, pos[i].y - r, 2 * r, 2 * r);
    }
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(juce::String(reachableCount) + " reachable vertices", getLocalBounds().reduced(10, 6),
               juce::Justification::bottomLeft);
    g.drawText("D = " + juce::String(dimension_, 2), getLocalBounds().reduced(10, 6), juce::Justification::topRight);
}
