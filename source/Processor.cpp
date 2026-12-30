#include "Processor.h"
#include "Editor.h"
using namespace pc;

namespace
{
constexpr int control = 16;

param::Layout layout()
{
    param::Layout l;
    l.add (param::choice ("mode", "Detection", { "Voice", "Any source" }));
    l.add (param::choice ("split", "Processing", { "Split band", "Wide band" }));
    l.add (param::db ("threshold", "Threshold", -60, 0, -30));
    l.add (param::db ("range", "Range", 0, 24, 8));
    l.add (param::freq ("low", "Band low", 5000, 2000, 16000));
    l.add (param::freq ("high", "Band high", 14000, 4000, 20000));
    l.add (param::toggle ("lookOn", "Lookahead on", true));
    l.add (param::ms ("look", "Lookahead", 0, (float) DeEsserProcessor::lookaheadMs, 4, 3));
    l.add (param::percent ("link", "Stereo link", 0, 100, 100));
    l.add (param::choice ("speed", "Speed", { "Slow", "Medium", "Fast" }, 1));
    l.add (param::toggle ("external", "External sidechain", false));
    l.add (param::toggle ("listen", "Listen to detector", false));
    l.add (param::db ("output", "Output", -24, 24, 0));
    return l;
}

std::vector<Preset> presets()
{
    return {
        { "Female vocal",     { { "low", 6000 }, { "high", 16000 }, { "threshold", -32 }, { "range", 8 } } },
        { "Male vocal",       { { "low", 4300 }, { "high", 12000 }, { "threshold", -31 }, { "range", 7 } } },
        { "Podcast, firm",    { { "low", 4500 }, { "high", 13000 }, { "threshold", -36 }, { "range", 12 }, { "speed", 2 } } },
        { "Overheads",        { { "mode", 1 }, { "low", 7000 }, { "high", 20000 }, { "threshold", -28 }, { "range", 6 }, { "speed", 0 }, { "link", 60 } } },
        { "Harsh guitars",    { { "mode", 1 }, { "low", 3200 }, { "high", 7500 }, { "threshold", -30 }, { "range", 5 }, { "speed", 0 } } },
        { "Master, whisper",  { { "mode", 1 }, { "low", 6500 }, { "high", 18000 }, { "threshold", -26 }, { "range", 3 } } },
        { "Wide-band classic", { { "split", 1 }, { "low", 5000 }, { "high", 12000 }, { "threshold", -32 }, { "range", 6 } } },
    };
}
}

DeEsserProcessor::DeEsserProcessor()
    : PluginBase ({ "De-Esser", 0xffff7eb6, true, presets() }, layout()),
      mode (ref ("mode")), split (ref ("split")), threshold (ref ("threshold")), range (ref ("range")), low (ref ("low")), high (ref ("high")), lookOn (ref ("lookOn")), look (ref ("look")),
      link (ref ("link")), speed (ref ("speed")), external (ref ("external")), listen (ref ("listen")), output (ref ("output")) {}

void DeEsserProcessor::prepare (double sr, int)
{
    rate = sr;
    dynamics.prepare (sr);
    bandFilter.prepare (sr);
    band.setSize (2, chunk);
    full.setSize (2, chunk);
    for (auto* set : { &delay, &bandDelay, &fullDelay }) for (auto& d : *set) d.prepare (maxLatency());
    gain.prepare (sr);
    gain.snap (dbToGain (output));
    clear();
}

void DeEsserProcessor::clear()
{
    dynamics.reset(); bandFilter.reset();
    for (auto* set : { &delay, &bandDelay, &fullDelay }) for (auto& d : *set) d.clear();
    bandEnvelope.fill (0); fullEnvelope.fill (0); target.fill (0);
    shelfFreq = low * shelfRatio;
    for (auto& s : shelves) { s.state.reset(); s.from = s.to = FilterDesign::make ({ FilterType::highShelf, shelfFreq, 0, 0.70710678, 2 }, rate).sections[0]; }
    phase = 0;
}

void DeEsserProcessor::render (juce::AudioBuffer<double>& audio, const juce::AudioBuffer<double>* side)
{
    const auto n = audio.getNumSamples(), channels = audio.getNumChannels();
    juce::AudioBuffer<double> b (band.getArrayOfWritePointers(), channels, n), f (full.getArrayOfWritePointers(), channels, n);
    const auto& source = external.on() && side != nullptr ? *side : audio;
    for (int ch = 0; ch < channels; ++ch) { b.copyFrom (ch, 0, source, ch, 0, n); f.copyFrom (ch, 0, source, ch, 0, n); }

    const auto top = std::max ((double) high, low * 1.2);
    EqBand edge;
    edge.on = true;
    edge.spec = { FilterType::lowCut, low, 0, 0.70710678, 4 };
    bandFilter.set (0, edge);
    edge.on = top < 19900.0;
    edge.spec = { FilterType::highCut, top, 0, 0.70710678, 4 };
    bandFilter.set (1, edge);
    bandFilter.finishSetup();
    bandFilter.process (b, nullptr);

    if (lookOn.on())
    {
        const auto fixed = latency(), wait = std::max (0, fixed - (int) std::lround (look * 0.001 * rate));
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < n; ++i)
            {
                audio.setSample (ch, i, delay[(size_t) ch].process (audio.getSample (ch, i), fixed));
                b.setSample (ch, i, bandDelay[(size_t) ch].process (b.getSample (ch, i), wait));
                f.setSample (ch, i, fullDelay[(size_t) ch].process (f.getSample (ch, i), wait));
            }
    }
    if (listen.on()) { for (int ch = 0; ch < channels; ++ch) audio.copyFrom (ch, 0, b, ch, 0, n); return; }

    static constexpr double attacks[] { 2.0, 0.8, 0.25 }, releases[] { 90.0, 50.0, 25.0 };
    DynamicsSettings s;
    s.curve = { DynamicsMode::compress, threshold, 6.0, 6.0, std::max (0.01f, (float) range) };
    s.attackMs = attacks[speed.index()];
    s.releaseMs = releases[speed.index()];
    s.link = link * 0.01;
    dynamics.set (s);
    gain.set (dbToGain (output));

    const auto fast = timeCoeff (4.0, rate), slow = timeCoeff (15.0, rate);
    const auto voice = mode.index() == 0, wide = split.index() == 1;
    auto deepest = 0.0;
    for (int i = 0; i < n; ++i)
    {
        double level[2] {}, db[2] {};
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto c = (size_t) ch;
            const auto x = b.getSample (ch, i), y = f.getSample (ch, i);
            bandEnvelope[c] = std::max (std::abs (x), bandEnvelope[c] * fast);
            fullEnvelope[c] = std::max (std::abs (y), fullEnvelope[c] * slow);
            // Voice mode weighs the band by its share of the whole signal, squared. An "s" is almost all
            // band and keeps its level; a bright vowel is mostly body and drops far below the threshold.
            const auto share = voice ? std::min (1.0, bandEnvelope[c] / (fullEnvelope[c] + 1.0e-9)) : 1.0;
            level[ch] = bandEnvelope[c] * share * share;
        }
        dynamics.tick (level, channels, db);

        if (phase == 0)
        {
            shelfFreq += 0.2 * (low * shelfRatio - shelfFreq);
            for (int ch = 0; ch < channels; ++ch)
            {
                auto& sh = shelves[(size_t) ch];
                sh.from = sh.to;
                sh.to = FilterDesign::make ({ FilterType::highShelf, shelfFreq, wide ? 0.0 : db[ch], 0.70710678, 2 }, rate).sections[0];
            }
        }
        const auto t = (phase + 1.0) / control, g = gain.next();
        double in = 0, out = 0;
        for (int ch = 0; ch < channels; ++ch)
        {
            auto& sh = shelves[(size_t) ch];
            const auto x = audio.getSample (ch, i);
            const auto c = Svf::lerp (sh.from, sh.to, t);
            const auto o = sh.state.tick (x, c.g, c.k);
            const auto y = (c.m0 * x + c.m1 * o.band + c.m2 * o.low) * (wide ? dbToGain (db[ch]) : 1.0) * g;
            audio.setSample (ch, i, y);
            in = std::max (in, std::abs (x)); out = std::max (out, std::abs (y));
        }
        const auto low2 = std::min (db[0], channels > 1 ? db[1] : 0.0);
        deepest = std::min (deepest, low2);
        scopeTick (in, out, low2);
        phase = (phase + 1) % control;
    }
    reduction.store ((float) deepest, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* DeEsserProcessor::createEditor() { return new DeEsserEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DeEsserProcessor(); }
