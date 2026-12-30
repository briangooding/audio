// Perc Wheel: modal percussion. No framework code here, so the plugin and the
// offline demo renderer share it.
//
// A struck object rings in "modes": fixed frequencies that each die away at
// their own rate. A short pulse (the stick) sets them ringing; a short, soft
// contact is brighter than a long one. Morphing blends the two instruments'
// modes, so the result is one new object and not a crossfade of two sounds.
//
// The numbers come from general acoustics and were set by hand. None has been
// measured from a recording.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace pw
{
constexpr int numModes = 10;

struct Mode { float ratio, amp, t60; };

struct Instrument
{
    const char* name;
    bool eastern;
    int note;                       // MIDI note it sounds best around
    Mode modes[numModes];           // lowest first; unused ones have amp 0
    float contactMs;                // how long the stick or hand touches
    float noise, noiseT60, noiseHz; // rattle or skin noise
    float bend, bendT60;            // semitones sharp at the strike, then settling
    float beatHz;                   // two-mode shimmer, 0 = none
    float tremHz, tremDepth;        // vibraphone motor
};

inline const std::vector<Instrument>& library()
{
    static const std::vector<Instrument> lib {
    // Western
    { "Timpani", false, 43, {{1,1,2.8f},{1.50f,.7f,2.2f},{1.98f,.5f,1.7f},{2.44f,.35f,1.2f},{2.89f,.22f,.9f},{3.36f,.12f,.6f},{3.9f,.07f,.4f},{.85f,.25f,.25f}},
      4.0f, .10f, .05f, 900, .35f, .25f, 0, 0, 0 },
    { "Snare", false, 55, {{1,.8f,.22f},{1.59f,.7f,.18f},{2.14f,.55f,.16f},{2.30f,.45f,.14f},{2.65f,.4f,.12f},{2.92f,.3f,.11f},{3.16f,.25f,.1f},{3.50f,.2f,.09f}},
      1.2f, .85f, .22f, 3500, .8f, .04f, 0, 0, 0 },
    { "Marimba", false, 60, {{1,1,1.1f},{3.99f,.35f,.30f},{9.2f,.14f,.10f},{16.3f,.04f,.05f}},
      1.6f, .04f, .012f, 2500, 0, .1f, 0, 0, 0 },
    { "Vibraphone", false, 65, {{1,1,4.5f},{3.99f,.30f,1.8f},{10.0f,.10f,.5f},{17.8f,.03f,.2f}},
      1.3f, .03f, .01f, 4000, 0, .1f, 0, 5.2f, .35f },
    { "Xylophone", false, 72, {{1,1,.55f},{3.0f,.55f,.22f},{6.1f,.25f,.09f},{10.2f,.10f,.05f}},
      .55f, .08f, .01f, 4500, 0, .1f, 0, 0, 0 },
    { "Woodblock", false, 76, {{1,1,.13f},{1.47f,.5f,.09f},{2.09f,.45f,.07f},{2.56f,.3f,.05f},{3.7f,.15f,.03f}},
      .5f, .20f, .012f, 3000, 0, .1f, 0, 0, 0 },
    // Eastern
    { "Taiko", true, 36, {{1,1,1.4f},{1.59f,.65f,.9f},{2.14f,.45f,.65f},{2.30f,.35f,.55f},{2.65f,.25f,.45f},{2.92f,.2f,.38f},{3.16f,.15f,.3f},{3.50f,.1f,.25f}},
      3.0f, .35f, .09f, 700, 2.2f, .09f, 0, 0, 0 },
    { "Tabla", true, 62, {{1,.7f,.9f},{2.0f,1,1.1f},{3.0f,.75f,.8f},{4.01f,.45f,.55f},{5.02f,.3f,.35f},{6.1f,.1f,.15f}},
      .9f, .18f, .025f, 2200, .5f, .06f, 0, 0, 0 },
    { "Ranat ek", true, 72, {{1,1,.40f},{2.85f,.5f,.16f},{5.4f,.28f,.09f},{8.7f,.12f,.05f}},
      .7f, .10f, .012f, 3500, 0, .1f, 0, 0, 0 },
    { "Saron", true, 67, {{1,1,3.2f},{2.76f,.55f,1.6f},{5.40f,.30f,.8f},{8.93f,.15f,.35f},{13.3f,.06f,.18f}},
      .6f, .05f, .008f, 6000, 0, .1f, 3.5f, 0, 0 },
    { "T'rung", true, 67, {{1,1,.65f},{2.0f,.12f,.3f},{2.72f,.40f,.14f},{5.1f,.18f,.07f},{8.2f,.06f,.04f}},
      1.4f, .14f, .03f, 1500, 0, .1f, 0, 0, 0 },
    { "Mokugyo", true, 64, {{1,1,.30f},{1.52f,.35f,.16f},{2.43f,.22f,.10f},{3.9f,.10f,.05f}},
      2.2f, .10f, .02f, 1200, .3f, .03f, 0, 0, 0 },
    };
    return lib;
}

// Blend two instruments. Frequencies and decay times blend by ratio, which is
// how the ear hears them; levels blend directly.
inline Instrument morph (const Instrument& a, const Instrument& b, float m)
{
    auto lin = [m] (float x, float y) { return x + (y - x) * m; };
    auto geo = [m] (float x, float y) { return x * std::pow (y / x, m); };
    Instrument r = m < 0.5f ? a : b;
    for (int i = 0; i < numModes; ++i)
    {
        Mode x = a.modes[i], y = b.modes[i];
        if (x.amp <= 0) x = { y.ratio, 0, y.t60 };
        if (y.amp <= 0) y = { x.ratio, 0, x.t60 };
        if (x.ratio <= 0) { r.modes[i] = { 0, 0, 0 }; continue; }
        r.modes[i] = { geo (x.ratio, y.ratio), lin (x.amp, y.amp), geo (x.t60, y.t60) };
    }
    r.contactMs = geo (a.contactMs, b.contactMs);
    r.noise     = lin (a.noise, b.noise);
    r.noiseT60  = geo (a.noiseT60, b.noiseT60);
    r.noiseHz   = geo (a.noiseHz, b.noiseHz);
    r.bend      = lin (a.bend, b.bend);
    r.bendT60   = geo (a.bendT60, b.bendT60);
    r.beatHz    = lin (a.beatHz, b.beatHz);
    r.tremHz    = std::max (a.tremHz, b.tremHz);
    r.tremDepth = lin (a.tremDepth, b.tremDepth);
    return r;
}

// Adds one hit into out, starting at sample 'start'.
inline void strike (std::vector<float>& out, size_t start, double sr, const Instrument& in,
                    double hz, float velocity)
{
    const double pi = 3.14159265358979323846;
    // Harder hits touch for less time, so they are brighter as well as louder.
    const int pulse = std::max (2, (int) (sr * in.contactMs * 0.001 * (1.6 - 0.9 * velocity)));
    std::vector<double> hit ((size_t) pulse);
    double area = 0;
    for (int i = 0; i < pulse; ++i) area += hit[(size_t) i] = 1.0 - std::cos (2 * pi * (i + 0.5) / pulse);
    for (auto& v : hit) v /= area;

    double longest = 0.1;
    for (const auto& m : in.modes) if (m.amp > 0) longest = std::max (longest, (double) m.t60);
    const size_t len = (size_t) (sr * longest * 1.1);
    if (out.size() < start + len) out.resize (start + len, 0.0f);

    std::vector<double> y (len, 0.0);
    for (const auto& m : in.modes)
    {
        if (m.amp <= 0) continue;
        for (int twin = 0; twin < (in.beatHz > 0.01f ? 2 : 1); ++twin)
        {
            const double f = hz * m.ratio + twin * in.beatHz;
            if (f >= sr * 0.45) continue;
            const double r = std::pow (10.0, -3.0 / (m.t60 * sr));
            const double gain = m.amp * (in.beatHz > 0.01f ? 0.5 : 1.0);
            double re = 0, im = 0;
            for (size_t n = 0; n < len; ++n)
            {
                const double semis = in.bend * velocity * std::pow (10.0, -3.0 * n / (in.bendT60 * sr));
                const double w = 2 * pi * f * std::pow (2.0, semis / 12.0) / sr;
                const double c = r * std::cos (w), s = r * std::sin (w);
                const double nr = c * re - s * im + (n < hit.size() ? hit[n] : 0.0);
                im = s * re + c * im;
                re = nr;
                y[n] += gain * im;
            }
        }
    }

    // Noise: band-passed, its own decay. Snare wires, skin slap, stick click.
    unsigned int seed = 0x1234567u + (unsigned int) start;
    const double k = 1.0 - std::exp (-2 * pi * in.noiseHz / sr);
    double lp = 0, lp2 = 0;
    const double nr = std::pow (10.0, -3.0 / (in.noiseT60 * sr));
    double env = in.noise * (0.4 + 0.6 * velocity);
    for (size_t n = 0; n < len; ++n, env *= nr)
    {
        seed = seed * 1664525u + 1013904223u;
        const double white = (double) (seed >> 8) / 8388608.0 - 1.0;
        lp  += k * (white - lp);
        lp2 += 0.25 * k * (lp - lp2);
        y[n] += (lp - lp2) * env * 0.9;
    }

    for (size_t n = 0; n < len; ++n)
    {
        const double trem = 1.0 - in.tremDepth * 0.5 * (1.0 - std::cos (2 * pi * in.tremHz * n / sr));
        const double fadeOut = std::min (1.0, (len - n) / (0.02 * sr));
        out[start + n] += (float) (y[n] * trem * fadeOut * velocity * 0.35);
    }
}
} // namespace pw
