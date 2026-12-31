// Perc Wheel: one struck note, built from measured data (Source/Measured.h).
//
// A note is a set of ringing modes plus twelve bands of noise. The modes are the
// instrument; the noise is everything that isn't a clear pitch: stick, skin slap,
// snare wires, air and a little of the room. Both change with how hard you play.
//
// No memory is allocated, so it is safe to run on the audio thread.
#pragma once
#include "Measured.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace pw
{
struct Random
{
    uint32_t s = 0x9E3779B9u;
    uint32_t next()   { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float bipolar()   { return (float) (int32_t) next() * 4.6566129e-10f; }
    float gaussian()  { return (bipolar() + bipolar() + bipolar()) ; }   // spread close to 1
};

// How an instrument uses its measurements.
struct Model
{
    const measured::Zone* zones; int numZones;
    float rampMs;       // how long the contact takes to push the surface
    float decayFollow;  // how fast ringing shortens as you play above a measured note
    float levelSpread;  // dB, how much each hit differs
    float pitchSpread;  // cents, how much each hit differs (skins move, bars don't)
    float width;        // stereo width of the noise and modes
    float timeSpread;   // how much the length of the strike noise differs from hit to hit
};

struct Entry { const char* name; bool eastern, wasMeasured; Model model; };

// Taiko, ranat ek, t'rung and mokugyo have no recordings: they follow published acoustics.
inline const std::array<Entry, 12>& instruments()
{
    using namespace measured;
    static const std::array<Entry, 12> list {{
        { "Timpani",    false, true,  { Timpani,    5, 3.0f, 0.5f, 1.3f, 4.0f, 0.40f, 0 } },
        { "Snare",      false, true,  { Snare,      1, 1.0f, 0.3f, 0.8f, 8.0f, 0.45f, 0.10f } },
        { "Marimba",    false, true,  { Marimba,    4, 1.2f, 1.0f, 1.0f, 0.0f, 0.35f, 0 } },
        { "Vibraphone", false, true,  { Vibraphone, 3, 1.0f, 0.6f, 1.0f, 0.0f, 0.35f, 0 } },
        { "Xylophone",  false, true,  { Xylophone,  4, 0.6f, 1.0f, 1.0f, 0.0f, 0.35f, 0 } },
        { "Woodblock",  false, true,  { Woodblock,  1, 0.5f, 0.5f, 1.0f, 6.0f, 0.35f, 0 } },
        { "Taiko",      true,  false, { Taiko,      1, 2.5f, 0.5f, 1.3f, 5.0f, 0.40f, 0.08f } },
        { "Tabla",      true,  true,  { Tabla,      2, 1.0f, 0.4f, 1.0f, 4.0f, 0.25f, 0 } },
        { "Ranat ek",   true,  false, { RanatEk,    4, 0.6f, 0.7f, 1.0f, 0.0f, 0.35f, 0.05f } },
        { "Saron",      true,  true,  { Saron,      7, 0.6f, 0.5f, 1.0f, 0.0f, 0.35f, 0 } },
        { "T'rung",     true,  false, { Trung,      4, 1.0f, 0.7f, 1.2f, 0.0f, 0.35f, 0.05f } },
        { "Mokugyo",    true,  false, { Mokugyo,    1, 3.0f, 0.5f, 1.2f, 6.0f, 0.30f, 0.08f } },
    }};
    return list;
}

class StruckVoice
{
public:
    static constexpr int maxModes = 64, bands = 12;

    // hz 0 plays the instrument at its own pitch.
    void start (const Model& m, double sampleRate, float hz, float velocity, Random& rng)
    {
        sr = (float) sampleRate;
        if (hz <= 0) hz = m.zones[0].hz;
        const measured::Zone* z = m.zones;
        for (int i = 1; i < m.numZones; ++i)
            if (std::fabs (std::log2 (m.zones[i].hz / hz)) < std::fabs (std::log2 (z->hz / hz))) z = m.zones + i;

        const float v = std::clamp (velocity + 0.025f * rng.gaussian(), 0.02f, 1.0f);
        // A few loudness levels were recorded; everything between is blended in dB.
        int lo = 0;
        while (lo < z->layers - 2 && v >= z->velocity[lo + 1]) ++lo;
        const float frac = std::clamp ((v - z->velocity[lo]) / (z->velocity[lo + 1] - z->velocity[lo]), 0.0f, 1.0f);
        const int layer = lo + (frac >= 0.5f ? 1 : 0);
        // Where two takes were recorded, each hit lands somewhere between or just past them.
        const float mix = z->takes > 1 ? 0.5f + 0.75f * rng.bipolar() : 0.0f;
        const int take = mix >= 0.5f ? 1 : 0, perTake = z->layers;
        auto blend = [&] (const float* table, int size, int i)
        {
            auto at = [&] (int t)
            {
                const float* p = table + (t * perTake + lo) * size;
                return p[i] + frac * (p[size + i] - p[i]);
            };
            const float x = at (0);
            return z->takes > 1 ? x + mix * (at (1) - x) : x;
        };
        const float loud = std::pow (v, 1.6f);
        const float shift = hz / z->hz;
        const float decay = std::pow (shift, -m.decayFollow);
        const float detune = std::pow (2.0f, m.pitchSpread * rng.gaussian() / 1200.0f);

        // Where the hit lands changes groups of neighboring modes together.
        float wobble[24];
        for (auto& w : wobble) w = m.levelSpread * 1.4f * rng.gaussian();
        auto wobbleAt = [&] (float f)
        {
            const float x = std::clamp (3.0f * std::log2 (std::max (f, 40.0f) / 40.0f), 0.0f, 22.0f);
            const int i = (int) x;
            return wobble[i] + (x - (float) i) * (wobble[i + 1] - wobble[i]);
        };

        count = 0;
        longest = 0;
        for (int i = 0; i < z->count && count < maxModes; ++i)
        {
            const float f = hz * detune * z->ratio[i];
            if (f > 0.45f * sr) continue;
            const float level = loud * fromDb (blend (z->db, z->count, i) + wobbleAt (f));
            const float t60 = z->t60[i] * decay, phase = z->phase[(take * perTake + layer) * z->count + i];
            const float r = std::pow (10.0f, -3.0f / (t60 * sr)), w = 6.2831853f * f / sr;
            const float pan = m.width * 0.5f * std::sin (12.9898f * (float) (i + 1));
            radius[count] = r;  omega[count] = w;
            c[count] = r * std::cos (w);  s[count] = r * std::sin (w);
            re[count] = level * std::cos (phase);  im[count] = level * std::sin (phase);
            gl[count] = 1.0f - pan;  gr[count] = 1.0f + pan;
            longest = std::max (longest, t60);
            ++count;
        }

        for (int b = 0; b < bands; ++b)
        {
            const float f = measured::noiseHz[b];
            const float w = 6.2831853f * f / sr, a = std::sin (w) / (2 * 1.9f), a0 = 1 + a;
            ba[b] = a / a0;  b1[b] = -2 * std::cos (w) / a0;  b2[b] = (1 - a) / a0;
            const float gain = loud * noiseMakeup (b) * fromDb (0.6f * wobbleAt (f));
            for (int t = 0; t < 12; ++t)
                env[b][t] = gain * fromDb (blend (z->noiseDb, 144, b * 12 + t));
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < 4; ++k) st[b][ch][k] = 0;
            cur[b] = env[b][0];  step[b] = 1;
        }
        sideGain = 1.7320508f * m.width;
        midGain = 1.7320508f * std::sqrt (1.0f - m.width * m.width);
        bend = z->bend * (0.4f + 0.6f * v);  bendTime = z->bendTime * sr;
        stretch = m.timeSpread > 0 ? 1.0f + m.timeSpread * rng.bipolar() : 1.0f;
        ramp = std::max (1, (int) (m.rampMs * 0.001f * sr));
        seg = -1;  n = 0;  segEnd = 0;  choke = 1.0f;  chokeStep = 1.0f;
        length = (int) (sr * std::max (1.2f, longest * 1.2f));
        noise.s = rng.next() | 1u;
    }

    // A second hit on the same skin or bar takes some energy from what still rings.
    void damp (float seconds)   { chokeStep = std::pow (10.0f, -3.0f / (seconds * sr)); }
    bool active() const         { return n < length && choke > 1e-4f && (count > 0 || seg < 11); }

    void add (float* left, float* right, int numSamples)
    {
        for (int i = 0; i < numSamples && active(); ++i, ++n)
        {
            const float on = n < ramp ? 0.5f - 0.5f * std::cos (3.1415927f * (float) n / (float) ramp) : 1.0f;
            if ((n & 31) == 0) { if (bend > 0) updateBend(); if ((n & 255) == 0 && n > 0) dropFinishedModes(); }
            float l = 0, r = 0;
            for (int k = 0; k < count; ++k)
            {
                const float y = im[k];
                l += gl[k] * y;  r += gr[k] * y;
                const float t = c[k] * re[k] - s[k] * im[k];
                im[k] = s[k] * re[k] + c[k] * im[k];
                re[k] = t;
            }
            l *= on;  r *= on;

            if (n >= segEnd && seg < 11) nextSegment();
            if (seg < 11)
            {
                // Each band has its own noise: sharing one makes neighboring bands cancel.
                for (int b = 0; b < bands; ++b)
                {
                    const float mid = noise.bipolar() * midGain, side = noise.bipolar() * sideGain;
                    cur[b] *= step[b];
                    l += cur[b] * filter (b, 0, mid + side);
                    r += cur[b] * filter (b, 1, mid - side);
                }
            }
            choke *= chokeStep;
            left[i] += l * choke;  right[i] += r * choke;
        }
    }

private:
    static float fromDb (float d)  { return std::pow (10.0f, d * 0.05f); }

    // White noise through a band comes out quieter the narrower the band is.
    float noiseMakeup (int b) const
    {
        // Two equal bandpasses in a row pass pi/4 of what one passes in noise power terms.
        const float bandwidth = measured::noiseHz[b] / 1.9f;
        return std::sqrt (sr * 0.5f / (bandwidth * 0.7853982f));
    }

    float filter (int b, int ch, float x)
    {
        float* z = st[b][ch];
        for (int k = 0; k < 2; ++k, z += 2)
        {
            const float y = ba[b] * x + z[0];
            z[0] = z[1] - b1[b] * y;
            z[1] = -ba[b] * x - b2[b] * y;
            x = y;
        }
        return x;
    }

    void nextSegment()
    {
        if (++seg >= 11) return;
        segEnd = (int) (measured::noiseTimes[seg + 1] * stretch * sr);
        const float len = (float) std::max (1, segEnd - n);
        for (int b = 0; b < bands; ++b) { cur[b] = env[b][seg]; step[b] = std::pow (env[b][seg + 1] / cur[b], 1.0f / len); }
    }

    // Skins start sharp and settle: a hard hit stretches them, and a hand can press the pitch.
    void updateBend()
    {
        const float x = (float) n / bendTime, semis = bend * std::exp (-x * x);
        const float k = std::pow (2.0f, semis / 12.0f);
        for (int i = 0; i < count; ++i)
        {
            const float w = std::min (omega[i] * k, 2.9f);
            c[i] = radius[i] * std::cos (w);  s[i] = radius[i] * std::sin (w);
        }
        if (semis < 0.005f) bend = 0;
    }

    void dropFinishedModes()
    {
        int kept = 0;
        for (int i = 0; i < count; ++i)
        {
            if (re[i] * re[i] + im[i] * im[i] < 1e-13f) continue;
            if (kept != i)
                for (float* a : { c, s, re, im, gl, gr, radius, omega }) a[kept] = a[i];
            ++kept;
        }
        count = kept;
    }

    float bend = 0, bendTime = 1, stretch = 1;
    float sr = 48000, midGain = 0, sideGain = 0, choke = 1, chokeStep = 1, longest = 0;
    int count = 0, n = 0, length = 0, ramp = 1, seg = -1, segEnd = 0;
    float c[maxModes], s[maxModes], re[maxModes], im[maxModes], gl[maxModes], gr[maxModes], radius[maxModes], omega[maxModes];
    float ba[bands], b1[bands], b2[bands], env[bands][12], cur[bands], step[bands], st[bands][2][4];
    Random noise;
};
} // namespace pw
