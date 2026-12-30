#pragma once
#include "Processor.h"

/** Spectrum with the detection range as two draggable edges and the live shelf. */
class RangeGraph : public pc::FrequencyGraph
{
public:
    explicit RangeGraph (DeEsserProcessor&);
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void drawContent (juce::Graphics&) override;
    int edgeAt (float x) const;
    DeEsserProcessor& processor;
    juce::RangedAudioParameter* edges[2];
    int hover = -1, dragging = -1;
    float shown = 0;
};

class DeEsserEditor : public pc::EditorBase
{
public:
    explicit DeEsserEditor (DeEsserProcessor&);

private:
    void layoutBody (juce::Rectangle<int>) override;
    void refresh() override;

    pc::HistoryView history;
    RangeGraph graph;
    pc::Segments mode, split, speed;
    pc::Knob threshold, range, low, high, look, link, output;
    pc::Toggle lookOn, external, listen;
};
