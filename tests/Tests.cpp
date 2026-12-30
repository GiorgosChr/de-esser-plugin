#include "TestKit.h"
#include "Processor.h"
using namespace pc;

std::unique_ptr<PluginBase> createPlugin() { return std::make_unique<DeEsserProcessor>(); }
std::vector<tk::Settings> transparentSettings() { return { { { "threshold", 0.f }, { "lookOn", 0.f } }, { { "threshold", 0.f }, { "lookOn", 1.f } } }; }
sig::Stereo showcaseSignal (double sr, double s) { return tk::both (sig::voice (sr, s)); }
void showcase (PluginBase& p) { tk::set (p, { { "threshold", -30.f }, { "range", 9.f } }); }

/** Level change in dB of the "s" and vowel segments of the synthetic voice. */
struct Change { double ess, vowel; };
static Change measure (const tk::Settings& s, double sr, double sibilance = 0.35, double brightness = 0)
{
    DeEsserProcessor p;
    tk::set (p, s);
    auto voice = sig::voice (sr, 5, sibilance);
    // optional 3 kHz ring during the vowels, like a bright singer close to the microphone
    for (size_t i = 0; i < voice.size(); ++i)
        if (const auto t = std::fmod ((double) i / sr, 0.6); t < 0.42) voice[i] += brightness * std::sin (pi * t / 0.42) * std::sin (2 * pi * 3000 * (double) i / sr);
    const auto in = tk::both (voice);
    const auto out = tk::render (p, in, sr).out;
    const auto lat = p.getLatencySamples();
    double ei = 0, eo = 0, vi = 0, vo = 0;
    for (int i = (int) sr; i + lat < in.size(); ++i)
    {
        const auto t = std::fmod (i / sr, 0.6);
        const auto a = in.l[(size_t) i] * in.l[(size_t) i], b = out.l[(size_t) (i + lat)] * out.l[(size_t) (i + lat)];
        if (t > 0.45 && t < 0.55) { ei += a; eo += b; }
        if (t > 0.2 && t < 0.37)   // past the release of the previous "s"
            { vi += a; vo += b; }
    }
    return { 10 * std::log10 (eo / ei), 10 * std::log10 (vo / vi) };
}

TEST ("Voice mode reduces sibilants and leaves vowels alone")
{
    for (auto sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (auto split : { 0.f, 1.f })
        {
            const auto c = measure ({ { "threshold", -34.f }, { "range", 8.f }, { "split", split } }, sr);
            const auto tag = juce::String (split > 0 ? "Wide" : "Split") + " band, " + juce::String (sr / 1000, 1) + " kHz: ";
            tk::within (tag + "\"s\" segments", c.ess, -8.2, split > 0 ? -7.0 : -5.0, "dB");
            tk::near (tag + "vowels", c.vowel, 0, 0.05, "dB");
        }
}

TEST ("Voice mode against plain level detection on bright vowels")
{
    // loud voice, quiet sibilants, low threshold: a plain detector would dull the vowels
    const auto voice = measure ({ { "threshold", -46.f }, { "range", 12.f }, { "low", 2200.f }, { "mode", 0.f }, { "split", 1.f } }, 48000, 0.1, 0.012);
    const auto plain = measure ({ { "threshold", -46.f }, { "range", 12.f }, { "low", 2200.f }, { "mode", 1.f }, { "split", 1.f } }, 48000, 0.1, 0.012);
    tk::within ("Voice: \"s\" segments", voice.ess, -12.2, -4, "dB");
    tk::near ("Voice: vowels", voice.vowel, 0, 0.15, "dB");
    tk::info ("Any source: vowels", juce::String (plain.vowel, 2) + " dB");
    tk::below ("Any source reacts more to vowels than Voice", plain.vowel - voice.vowel, -1.0, "dB");
}

TEST ("Range is respected")
{
    for (auto range : { 3.f, 6.f, 12.f })
    {
        DeEsserProcessor p;
        tk::set (p, { { "threshold", -50.f }, { "range", range }, { "split", 1.f }, { "mode", 1.f } });
        const auto x = sig::sine (8000, 0.5, 48000, 96000);
        const auto out = tk::render (p, tk::both (x), 48000).out;
        tk::near ("8 kHz tone far above threshold, range " + juce::String (range, 0) + " dB", gainToDb (sig::rms (out.l, 48000) / sig::rms (x, 48000)), -range, 0.05, "dB");
    }
}

TEST ("Split band leaves the body untouched while working")
{
    // 300 Hz body plus a strong 9 kHz component that triggers full reduction
    DeEsserProcessor p;
    tk::set (p, { { "threshold", -50.f }, { "range", 12.f }, { "mode", 1.f } });
    const auto n = 96000;
    auto x = sig::sine (300, 0.3, 48000, n);
    const auto e = sig::sine (9000, 0.3, 48000, n);
    for (int i = 0; i < n; ++i) x[(size_t) i] += e[(size_t) i];
    const auto out = tk::render (p, tk::both (x), 48000).out;
    tk::near ("300 Hz component", gainToDb (std::abs (sig::tone (out.l, 300, 48000, 48000, 40000)) / 0.3), 0, 0.05, "dB");
    tk::near ("9 kHz component", gainToDb (std::abs (sig::tone (out.l, 9000, 48000, 48000, 40000)) / 0.3), -12, 1.2, "dB");
}

TEST ("Idle transparency")
{
    DeEsserProcessor p;
    tk::set (p, { { "lookOn", 0.f }, { "threshold", 0.f } });
    const auto in = sig::mix (48000, 2, 0.4);
    const auto out = tk::render (p, in, 48000).out;
    double d = 0; for (size_t i = 0; i < in.l.size(); ++i) d = std::max (d, std::abs (in.l[i] - out.l[i]));
    tk::below ("Below threshold: difference to the input", gainToDb (d, -400), -200, "dBFS");
}

TEST ("Lookahead catches the onset")
{
    for (auto on : { 0.f, 1.f })
    {
        DeEsserProcessor p;
        tk::set (p, { { "threshold", -40.f }, { "range", 24.f }, { "split", 1.f }, { "mode", 1.f }, { "speed", 1.f }, { "lookOn", on }, { "look", 4.f } });
        auto x = sig::sine (8000, 0.5, 48000, 48000);
        for (int i = 0; i < 24000; ++i) x[(size_t) i] = 0;
        const auto out = tk::render (p, tk::both (x), 48000).out;
        const auto peak = gainToDb (sig::peak (out.l) / 0.5);
        if (on > 0) tk::below ("With 4 ms lookahead: onset peak relative to the input", peak, -20, "dB");
        else        tk::info ("Without lookahead", juce::String (peak, 1) + " dB");
    }
}

TEST ("Frequencies above the band trigger as little as those below")
{
    DeEsserProcessor p;
    tk::set (p, { { "threshold", -40.f }, { "range", 12.f }, { "mode", 1.f }, { "low", 5000.f }, { "high", 8000.f }, { "split", 1.f } });
    for (auto [f, hit] : std::initializer_list<std::pair<double, bool>> { { 1000, false }, { 6300, true }, { 18000, false } })
    {
        const auto x = sig::sine (f, 0.1, 48000, 72000);
        const auto g = gainToDb (sig::rms (tk::render (p, tk::both (x), 48000).out.l, 36000) / sig::rms (x, 36000));
        if (hit) tk::below (juce::String (f, 0) + " Hz (inside)", g, -10, "dB"); else tk::near (juce::String (f, 0) + " Hz (outside)", g, 0, 0.2, "dB");
    }
}
