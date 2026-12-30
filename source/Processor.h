#pragma once
#include <plugin_core/plugin_core.h>

class DeEsserProcessor : public pc::PluginBase
{
public:
    static constexpr double lookaheadMs = 12.0;
    static constexpr double shelfRatio = 0.8;   // the shelf starts a little below the band, so it is well open at the band edge

    DeEsserProcessor();
    void prepare (double, int) override;
    void clear() override;
    void render (juce::AudioBuffer<double>&, const juce::AudioBuffer<double>*) override;
    int latency() const override { return lookOn.on() ? (int) std::lround (lookaheadMs * 0.001 * rate) : 0; }
    int maxLatency() const override { return (int) (lookaheadMs * 0.001 * rate) + 2; }
    juce::AudioProcessorEditor* createEditor() override;

    std::atomic<float> reduction { 0 };   // dB, for the display

private:
    /** Moving high shelf, redesigned every 16 samples and interpolated in between. */
    struct Shelf { pc::Svf from, to; pc::SvfState state; };

    pc::ParamRef mode, split, threshold, range, low, high, lookOn, look, link, speed, external, listen, output;
    double rate = 48000;
    pc::Dynamics dynamics;
    pc::EqEngine<2> bandFilter;
    std::array<pc::Delay, 2> delay, bandDelay, fullDelay;
    std::array<double, 2> bandEnvelope {}, fullEnvelope {}, target {};
    std::array<Shelf, 2> shelves;
    juce::AudioBuffer<double> band, full;
    pc::Ramp gain;
    double shelfFreq = 0;
    int phase = 0;
};
