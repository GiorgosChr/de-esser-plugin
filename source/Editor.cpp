#include "Editor.h"
using namespace pc;

RangeGraph::RangeGraph (DeEsserProcessor& p) : FrequencyGraph (p), processor (p), edges { p.state.getParameter ("low"), p.state.getParameter ("high") }
{
    displayRange = 24;
    setTooltip ("Drag the two edges to set the range the detector listens to");
}

int RangeGraph::edgeAt (float x) const
{
    for (int i = 0; i < 2; ++i) if (std::abs (x - xFor (edges[i]->convertFrom0to1 (edges[i]->getValue()))) < 8.0f) return i;
    return -1;
}

void RangeGraph::mouseMove (const juce::MouseEvent& e)
{
    hover = edgeAt (e.position.x);
    setMouseCursor (hover >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}
void RangeGraph::mouseDown (const juce::MouseEvent& e) { dragging = edgeAt (e.position.x); if (dragging >= 0) edges[dragging]->beginChangeGesture(); }
void RangeGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto r = edges[dragging]->getNormalisableRange();
    edges[dragging]->setValueNotifyingHost (edges[dragging]->convertTo0to1 (juce::jlimit (r.start, r.end, (float) hzFor (e.position.x))));
}
void RangeGraph::mouseUp (const juce::MouseEvent&) { if (dragging >= 0) edges[dragging]->endChangeGesture(); dragging = -1; }

void RangeGraph::drawContent (juce::Graphics& g)
{
    const auto r = plot();
    const auto lo = edges[0]->convertFrom0to1 (edges[0]->getValue()), hi = edges[1]->convertFrom0to1 (edges[1]->getValue());
    const auto a = xFor (lo), b = xFor (hi);
    g.setColour (accent.withAlpha (0.12f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a, r.getY(), b, r.getBottom()));
    for (int i = 0; i < 2; ++i)
    {
        const auto x = i == 0 ? a : b;
        const auto hot = i == hover || i == dragging;
        g.setColour (accent.withAlpha (hot ? 1.0f : 0.7f));
        g.fillRect (x - (hot ? 1.0f : 0.5f), r.getY(), hot ? 2.0f : 1.0f, r.getHeight());
        g.fillRoundedRectangle (juce::Rectangle<float> (6, 26).withCentre ({ x, r.getCentreY() }), 3.0f);
    }

    const auto now = processor.reduction.load();
    shown = now < shown ? now : shown + 0.2f * (now - shown);
    const auto sr = processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000.0;
    const auto wide = processor.state.getRawParameterValue ("split")->load() > 0.5f;
    const auto d = FilterDesign::make ({ FilterType::highShelf, lo * DeEsserProcessor::shelfRatio, shown, 0.70710678, 2 }, sr);
    juce::Path p;
    for (float x = r.getX(); x <= r.getRight(); x += 2)
    {
        const auto y = yFor (wide ? (double) shown : gainToDb (std::abs (d.response (std::min (pi, 2 * pi * hzFor (x) / sr)))));
        if (x == r.getX()) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (theme::reduction);
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));
}

DeEsserEditor::DeEsserEditor (DeEsserProcessor& p)
    : EditorBase (p, 960, 620, 820, 520),
      history (p, "threshold", -72.0f, 24.0f), graph (p), mode (p, "mode"), split (p, "split"), speed (p, "speed"),
      threshold (p, "threshold", "Threshold"), range (p, "range", "Range"), low (p, "low", "Band low"), high (p, "high", "Band high"), look (p, "look", "Lookahead"), link (p, "link", "Stereo link"), output (p, "output", "Output"),
      lookOn (p, "lookOn", "Lookahead"), external (p, "external", "External SC"), listen (p, "listen", "Listen to detector")
{
    for (auto* c : std::initializer_list<juce::Component*> { &history, &graph, &mode, &split, &speed, &threshold, &range, &low, &high, &look, &link, &output, &lookOn, &external, &listen })
        addAndMakeVisible (c);
    history.setTooltip ("Input (grey), output (pink) and gain reduction (red). Drag the dashed line to set the threshold.");
    open();
}

void DeEsserEditor::refresh()
{
    look.setEnabled (lookOn.getToggleState());
    history.refresh();
    graph.refresh();
}

void DeEsserEditor::layoutBody (juce::Rectangle<int> r)
{
    auto knobs = r.removeFromBottom (112);
    r.removeFromBottom (8);
    auto options = r.removeFromBottom (28);
    r.removeFromBottom (8);
    history.setBounds (r.removeFromTop (r.getHeight() * 45 / 100));
    r.removeFromTop (8);
    graph.setBounds (r);
    const auto w = options.getWidth();
    mode.setBounds (options.removeFromLeft (w * 28 / 100)); options.removeFromLeft (12);
    split.setBounds (options.removeFromLeft (w * 28 / 100)); options.removeFromLeft (12);
    speed.setBounds (options);
    auto toggles = knobs.removeFromRight (130);
    knobs.removeFromRight (8);
    layoutRow (knobs, { &threshold, &range, &low, &high, &look, &link, &output });
    for (auto* c : std::initializer_list<juce::Component*> { &lookOn, &external, &listen }) c->setBounds (toggles.removeFromTop (34).reduced (0, 3));
}
