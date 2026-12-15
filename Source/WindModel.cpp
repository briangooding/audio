#include "WindModel.h"

namespace wm
{

namespace
{
    constexpr float pi = 3.14159265358979f;

    float lerp (float a, float b, float t) noexcept     { return a + (b - a) * t; }
    float logLerp (float a, float b, float t) noexcept  { return std::exp (lerp (std::log (std::max (a, 1.0e-3f)), std::log (std::max (b, 1.0e-3f)), t)); }
    float clamp01 (float x) noexcept                    { return std::clamp (x, 0.0f, 1.0f); }

    /** Coefficient for a one-pole smoother that covers ~63% in `ms`. */
    float timeCoef (double sr, float ms, int samplesPerStep = 1) noexcept
    {
        const double seconds = std::max (0.0005, (double) ms * 0.001);
        return (float) (1.0 - std::exp (-(double) samplesPerStep / (seconds * sr)));
    }

    float midiToHz (float note) noexcept                { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }

    /** Bore losses grow with frequency relative to the note, so the loss
        filter follows the pitch (half as fast): low notes get a darker bore,
        which also keeps them on their fundamental. */
    double boreCutoff (double baseHz, double brightness, double octaves, double noteHz) noexcept
    {
        return baseHz * std::exp2 (octaves * brightness) * std::sqrt (std::clamp (noteHz / 262.0, 0.25, 8.0));
    }

    /** Pole of a one-pole lowpass with the given cutoff. */
    float lowpassPole (double sr, double hz) noexcept   { return (float) std::exp (-2.0 * (double) pi * std::min (hz, sr * 0.45) / sr); }

    /** Phase delay, in samples, of a unity-gain one-pole lowpass at a frequency. */
    float onePolePhaseDelay (float pole, double sr, double hz) noexcept
    {
        const double w = 2.0 * (double) pi * hz / sr;
        const double phase = std::atan2 ((double) pole * std::sin (w), 1.0 - (double) pole * std::cos (w));
        return (float) (phase / w);
    }

    // Output levels of the three waveguides differ a lot; these bring a typical
    // note of each to about the same loudness (measured by the render test).
    constexpr float jetNorm = 0.21f, reedNorm = 0.75f, lipNorm = 1.1f;
}

//==============================================================================
InstrumentParams blend (const InstrumentParams& a, const InstrumentParams& b, float t) noexcept
{
    t = clamp01 (t);
    InstrumentParams r;
    r.exciter    = t < 0.5f ? a.exciter : b.exciter;
    r.breath     = lerp (a.breath, b.breath, t);
    r.bore       = lerp (a.bore, b.bore, t);
    r.embouchure = lerp (a.embouchure, b.embouchure, t);
    r.brightness = lerp (a.brightness, b.brightness, t);
    r.damping    = lerp (a.damping, b.damping, t);
    r.noise      = lerp (a.noise, b.noise, t);
    r.chiff      = lerp (a.chiff, b.chiff, t);
    r.buzz       = lerp (a.buzz, b.buzz, t);
    r.bodyFreq   = logLerp (a.bodyFreq, b.bodyFreq, t);
    r.bodyGain   = lerp (a.bodyGain, b.bodyGain, t);
    r.vibDepth   = lerp (a.vibDepth, b.vibDepth, t);
    r.vibRate    = logLerp (a.vibRate, b.vibRate, t);
    r.scoop      = lerp (a.scoop, b.scoop, t);
    r.attack     = logLerp (a.attack, b.attack, t);
    r.release    = logLerp (a.release, b.release, t);
    r.level      = lerp (a.level, b.level, t);
    return r;
}

std::array<float, numExciters> exciterWeights (const InstrumentParams& a, const InstrumentParams& b, float t) noexcept
{
    t = clamp01 (t);
    std::array<float, numExciters> w {};
    const int ea = std::clamp (a.exciter, 0, numExciters - 1);
    const int eb = std::clamp (b.exciter, 0, numExciters - 1);

    if (ea == eb)
    {
        w[(size_t) ea] = 1.0f;   // same family: the model itself changes shape
    }
    else
    {
        // Different families: both models play, their fundamentals held in
        // phase (WindVoice::alignPhases) while their overtones differ, so the
        // law sits between equal-gain and equal-power.
        w[(size_t) ea] = lerp (1.0f - t, std::cos (t * pi * 0.5f), 0.4f);
        w[(size_t) eb] = lerp (t, std::sin (t * pi * 0.5f), 0.4f);
    }
    return w;
}

//==============================================================================
namespace dsp
{
    void Delay::setMaxSamples (int n)
    {
        int size = 1;
        while (size < n + 8)
            size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }

    void Delay::clear() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
    }

    float Delay::read (float delay) const noexcept
    {
        delay = std::clamp (delay, 1.0f, (float) (mask - 4));
        const int i = (int) delay;
        const float f = delay - (float) i;

        const float xm1 = buffer[(size_t) ((writePos - i + 1) & mask)];
        const float x0  = buffer[(size_t) ((writePos - i) & mask)];
        const float x1  = buffer[(size_t) ((writePos - i - 1) & mask)];
        const float x2  = buffer[(size_t) ((writePos - i - 2) & mask)];

        const float fm1 = f + 1.0f, f1 = f - 1.0f, f2 = f - 2.0f;
        return xm1 * (-f * f1 * f2 / 6.0f)
             + x0  * (fm1 * f1 * f2 * 0.5f)
             + x1  * (-fm1 * f * f2 * 0.5f)
             + x2  * (fm1 * f * f1 / 6.0f);
    }

    namespace
    {
        void setNormalised (Biquad& q, double b0, double b1, double b2, double a0, double a1, double a2) noexcept
        {
            q.b0 = (float) (b0 / a0); q.b1 = (float) (b1 / a0); q.b2 = (float) (b2 / a0);
            q.a1 = (float) (a1 / a0); q.a2 = (float) (a2 / a0);
        }

        double safeFreq (double sr, double f) noexcept { return std::clamp (f, 10.0, sr * 0.45); }
    }

    void Biquad::setPeak (double sr, double f, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * (double) pi * safeFreq (sr, f) / sr;
        const double alpha = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised (*this, 1 + alpha * A, -2 * c, 1 - alpha * A, 1 + alpha / A, -2 * c, 1 - alpha / A);
    }

    void Biquad::setBandPass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * (double) pi * safeFreq (sr, f) / sr;
        const double alpha = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised (*this, alpha, 0, -alpha, 1 + alpha, -2 * c, 1 - alpha);
    }

    void Biquad::setHighPass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * (double) pi * safeFreq (sr, f) / sr;
        const double alpha = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised (*this, (1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }

    void Biquad::setLowPass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * (double) pi * safeFreq (sr, f) / sr;
        const double alpha = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised (*this, (1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }

    void Biquad::setResonance (double sr, double f, double radius) noexcept
    {
        const double w = 2.0 * (double) pi * safeFreq (sr, f) / sr;
        a1 = (float) (-2.0 * radius * std::cos (w));
        a2 = (float) (radius * radius);
        b0 = (float) (0.5 - 0.5 * radius * radius);
        b1 = 0.0f;
        b2 = -b0;
    }
}

//==============================================================================
void Intonation::reset (float startCents) noexcept
{
    cents = startCents;
    band.reset();
    smooth.reset();
    prev = energyAll = energyLow = 0.0f;
    sinceCross = accumPeriod = accumTarget = 0.0;
    cycles = 0;
    seenCross = locked = false;
}

void Intonation::setTarget (float hz) noexcept
{
    // A band around the note plus a lowpass leaves mostly the fundamental, so
    // there is one upward zero crossing per period even with strong overtones.
    band.setBandPass (sr, hz, 2.0);
    smooth.setPole (lowpassPole (sr, hz * 1.3));
    targetPeriod = (float) (sr / hz);
    energyCoef = 1.0f / (4.0f * targetPeriod);
}

void Intonation::process (float x) noexcept
{
    const float y = smooth.process (band.process (x));
    energyAll += (x * x - energyAll) * energyCoef;
    energyLow += (y * y - energyLow) * energyCoef;
    sinceCross += 1.0;

    if (prev < 0.0f && y >= 0.0f)
    {
        const double frac = (double) prev / (double) (prev - y);   // 0..1 after the previous sample
        const double crossing = sinceCross - 1.0 + frac;

        if (seenCross)
        {
            accumPeriod += crossing;
            accumTarget += targetPeriod;

            if (++cycles == 4)
            {
                const float err = (float) (1200.0 * std::log2 (accumTarget / accumPeriod));
                const bool clean = std::abs (err) < 250.0f
                                && energyAll > 1.0e-7f
                                && energyLow > 0.04f * energyAll;   // the fundamental is really there

                if (clean)
                {
                    cents = std::clamp (cents - 0.5f * err, -300.0f, 300.0f);
                    locked = true;
                }
                cycles = 0;
                accumPeriod = accumTarget = 0.0;
            }
        }

        seenCross = true;
        sinceCross = 1.0 - frac;
    }

    prev = y;
}

//==============================================================================
void WindVoice::prepare (double sampleRate, uint32_t seed)
{
    sr = sampleRate;
    noise.state = seed | 1u;

    // Room for the lowest note (MIDI 12, ~16 Hz) on the longest waveguide
    // (two periods), plus the tuning correction.
    const int maxLen = (int) std::ceil (sr / 16.0 * 2.6) + 16;
    jetBore.setMaxSamples (maxLen);
    jetDelay.setMaxSamples (maxLen);
    reedBore.setMaxSamples (maxLen);
    lipBore.setMaxSamples (maxLen);

    for (auto& t : intonation)
        t.prepare (sr);

    buzzHP.setHighPass (sr, 1100.0, 0.7);
    buzzBP.setBandPass (sr, 3600.0, 0.9);
    airBP.setBandPass (sr, 5200.0, 0.55);
    outLP.setLowPass (sr, std::min (15000.0, sr * 0.42), 0.6);
    outDC.r  = (float) std::exp (-2.0 * (double) pi * 12.0 / sr);
    jetDC.r  = (float) std::exp (-2.0 * (double) pi * 20.0 / sr);
    lipDC.r  = (float) std::exp (-2.0 * (double) pi * 20.0 / sr);
    reset();
}

void WindVoice::reset()
{
    active = gate = false;
    fresh = true;
    envelope = pressure = fadeGain = chiffEnv = 0.0f;
    crackTime.fill (0.0f);
    guard.fill (0.0f);
    phaseTrim.fill (0.0f);
    jetBore.clear(); jetDelay.clear(); reedBore.clear(); lipBore.clear();
    jetLoss.reset(); jetDC.reset(); reedLoss.reset(); reedDC.reset();
    lipFilter.reset(); lipLoss.reset(); lipDC.reset();
    buzzHP.reset(); buzzBP.reset(); body.reset(); airBP.reset(); outLP.reset(); outDC.reset();
}

void WindVoice::noteOn (int newNote, float vel)
{
    const bool wasSounding = active && envelope > 0.02f;

    if (! active)
        reset();

    note = newNote;
    velocity = std::clamp (vel, 0.0f, 1.0f);
    targetPitch = (float) newNote;
    currentPitch = targetPitch;   // a tongued note starts on its own pitch
    gate = active = true;
    fresh = true;                 // take the remembered tuning for this note
    silentTime = 0.0f;
    chiffEnv = 1.0f;
    timeSinceOn = 0.0f;
    scoopDecay = 1.0f;
    if (! wasSounding)
        vibPhase = 0.0f;
}

void WindVoice::slideTo (int newNote, float vel)
{
    if (! active)
    {
        noteOn (newNote, vel);
        return;
    }

    note = newNote;
    velocity = std::clamp (vel, 0.0f, 1.0f);
    targetPitch = (float) newNote;
    gate = true;
    fresh = true;
    silentTime = 0.0f;
    chiffEnv = std::max (chiffEnv, 0.2f);   // a slurred note has just a hint of articulation
}

void WindVoice::updateCoefficients (const ControlFrame& c) noexcept
{
    const auto& p = c.inst;

    modelWeight[jetModel]  = c.weights[0];
    modelWeight[reedModel] = c.weights[1];
    modelWeight[lipModel]  = c.weights[2];
    for (auto& w : modelWeight)
        if (w < 1.0e-3f) w = 0.0f;

    // Jet (flute family). The bore runs one and a half periods with an
    // inverting reflection; the jet delay decides which mode the jet locks to.
    {
        const float f = modelFreq (jetModel);
        const float pole = lowpassPole (sr, boreCutoff (900.0, p.brightness, 4.0, f) * (1.0 - 0.75 * guard[jetModel]));
        jetLoss.setPole (pole);
        jetRefl = 0.50f - 0.12f * p.bore;
        endRefl = 0.50f + 0.12f * p.bore;
        jetLoopGain = 1.0f - 0.10f * p.damping;
        jetBoreLen = std::max (3.0f, 1.5f * (float) (sr / f) - onePolePhaseDelay (pole, sr, f) - 2.0f);

        float ratio = 0.29f + 0.07f * p.embouchure;
        const float push = clamp01 ((breathTarget - 0.92f) / 0.08f);   // blowing very hard overblows
        ratio *= 1.0f - 0.42f * push;
        jetLen = std::max (1.5f, jetBoreLen * ratio);
    }

    // Reed. Bore 1 reads the tube only at half a period, inverted: even
    // harmonics cancel (cylindrical: clarinet, duduk, hulusi). Bore 0 reads it
    // at a full period: every harmonic sounds (conical: oboe, sax, suona).
    // In between, the even harmonics fade in, while the fundamental (which
    // both paths agree on) never moves. The player's lip pressure on the reed
    // follows the breath so it neither chokes nor stalls.
    {
        const float f = modelFreq (reedModel);
        const float cone = 1.0f - clamp01 (p.bore);
        reedHalfGain = 1.0f - 0.5f * cone;
        reedFullGain = 0.5f * cone;

        // A cone is kept darker relative to its note (and capped), or low
        // notes prefer their second mode.
        const double cylHz  = boreCutoff (1100.0, p.brightness, 3.4, f);
        const double coneHz = std::min (1100.0 * std::exp2 (2.4 * (double) p.brightness) * std::clamp ((double) f / 262.0, 0.25, 8.0),
                                        16.0 * (double) f);
        const float pole = lowpassPole (sr, std::exp (lerp ((float) std::log (cylHz), (float) std::log (coneHz), cone))
                                                * (1.0 - 0.75 * guard[reedModel]));
        reedLoss.setPole (pole);
        reedDC.r = (float) std::exp (-2.0 * (double) pi * (1.0 + 29.0 * (double) cone) / sr);   // only the cone's path builds up DC
        reedLoopGain = lerp (0.95f, 0.98f, cone) * (1.0f - 0.06f * p.damping);
        reedSlope = -0.44f + 0.12f * pressure - 0.05f * (p.embouchure - 0.5f);
        reedLen = std::max (6.0f, (float) (sr / f) - onePolePhaseDelay (pole, sr, f));
    }

    // Lips. The bore is two periods long so the lips, tuned to the note,
    // lock to its second mode like a real brass player's.
    {
        const float f = modelFreq (lipModel);
        const float pole = lowpassPole (sr, boreCutoff (1400.0, p.brightness, 3.4, f) * (1.0 - 0.75 * guard[lipModel]));
        lipLoss.setPole (pole);
        lipReflect = (0.80f + 0.10f * p.bore) * (1.0f - 0.08f * p.damping);
        lipRest = 0.18f + 0.22f * (1.0f - p.embouchure);
        lipBoreLen = std::max (4.0f, 2.0f * (float) (sr / f) - onePolePhaseDelay (pole, sr, f) + 1.0f);
        const float lipHz = f * std::exp2 ((p.embouchure - 0.5f) * 0.08f);
        lipFilter.setResonance (sr, lipHz, std::exp (-(double) pi * 40.0 / sr));
    }

    body.setPeak (sr, p.bodyFreq, 1.1, p.bodyGain);

    attackCoef   = timeCoef (sr, p.attack);
    releaseCoef  = timeCoef (sr, p.release);
    fadeCoef     = timeCoef (sr, p.release * 1.8f + 40.0f);
    pressureCoef = timeCoef (sr, 25.0f);

    noiseAmt = p.noise;
    chiffAmt = p.chiff;
    buzzAmt  = p.buzz;
    airAmt   = p.noise * (c.weights[0] + 0.35f * c.weights[1] + 0.25f * c.weights[2]);
    levelGain = std::pow (10.0f, p.level / 20.0f);
}

float WindVoice::tickJet (float pIn) noexcept
{
    const float boreOut = jetBore.read (jetBoreLen - 1.0f);
    float temp = -jetLoss.process (boreOut) * jetLoopGain;
    temp = jetDC.process (temp);

    float pd = pIn - jetRefl * temp;
    jetDelay.write (pd);
    pd = jetDelay.read (jetLen);

    // Jet deflection: the cubic sigmoid of Cook's flute.
    pd = std::clamp (pd * (pd * pd - 1.0f), -1.0f, 1.0f);

    jetBore.write (pd + endRefl * temp);
    return boreOut;
}

float WindVoice::tickReed (float pIn) noexcept
{
    const float half = reedBore.read (0.5f * reedLen - 1.0f);
    const float full = reedBore.read (reedLen - 1.0f);
    const float r = reedDC.process (reedLoopGain * reedLoss.process (reedFullGain * full - reedHalfGain * half));
    const float pd = r - pIn;
    const float reed = std::clamp (0.7f + reedSlope * pd, -1.0f, 1.0f);
    reedBore.write (std::clamp (pIn + pd * reed, -4.0f, 4.0f));
    return half;
}

float WindVoice::tickLips (float pIn) noexcept
{
    const float mouth = 0.3f * pIn;
    const float bore = lipReflect * lipLoss.process (lipBore.read (lipBoreLen - 1.0f));
    const float x = lipFilter.process (mouth - bore);
    const float open = std::clamp (lipRest - 4.0f * x, 0.0f, 1.0f);   // lips part, then blow shut
    const float out = open * mouth + (1.0f - open) * bore;
    lipBore.write (std::clamp (lipDC.process (out), -4.0f, 4.0f));
    return out;
}

void WindVoice::alignPhases() noexcept
{
    int lead = -1, follow = -1;
    for (int m = 0; m < numModels; ++m)
    {
        if (modelWeight[(size_t) m] < 0.02f)
        {
            phaseTrim[(size_t) m] = 0.0f;
            continue;
        }
        if (lead < 0 || modelWeight[(size_t) m] > modelWeight[(size_t) lead]) { follow = lead; lead = m; }
        else if (follow < 0 || modelWeight[(size_t) m] > modelWeight[(size_t) follow]) follow = m;
    }

    if (lead >= 0)
        phaseTrim[(size_t) lead] = 0.0f;

    if (lead < 0 || follow < 0)
        return;

    const double tl = intonation[(size_t) lead].getTimeSinceCrossing();
    const double tf = intonation[(size_t) follow].getTimeSinceCrossing();
    if (tl < 0.0 || tf < 0.0)
        return;

    // Positive: the follower crossed earlier, so it is ahead and slows down.
    const double period = sr / currentFreq;
    double d = (tf - tl) / period;
    d -= std::floor (d + 0.5);
    phaseTrim[(size_t) follow] = std::clamp ((float) (-60.0 * d), -40.0f, 40.0f);
}

void WindVoice::render (float* out, int numSamples, const ControlFrame& c,
                        std::array<std::array<float, 128>, numExciters>& tuning) noexcept
{
    if (! active)
        return;

    const auto& p = c.inst;
    const float blockSeconds = (float) numSamples / (float) sr;

    // Breath: the instrument's Breath shaped by the player's dynamics.
    float dyn = 1.0f;
    if (c.perf.breathSource == BreathSource::velocity)
        dyn = 1.0f - c.perf.velocitySens * (1.0f - velocity);
    else
        dyn = 0.15f + 0.85f * c.controller;
    breathTarget = clamp01 (p.breath * dyn);

    // Pitch (control rate): glide, scoop, delayed vibrato and slow drift.
    float vib = 0.0f;
    {
        currentPitch += (targetPitch - currentPitch) * timeCoef (sr, std::max (5.0f, c.perf.glideMs), numSamples);

        scoopDecay *= 1.0f - timeCoef (sr, 40.0f + 260.0f * p.scoop, numSamples);
        const float scoop = -1.2f * p.scoop * scoopDecay;

        timeSinceOn += blockSeconds;
        const float vibFade = clamp01 ((timeSinceOn - 0.15f) / 0.45f);
        vibPhase += 2.0f * pi * p.vibRate * blockSeconds;
        if (vibPhase > 2.0f * pi) vibPhase -= 2.0f * pi;
        vib = std::sin (vibPhase) * vibFade * p.vibDepth;

        driftTimer -= blockSeconds;
        if (driftTimer <= 0.0f)
        {
            driftTarget = noise.next() * 0.04f;   // up to 4 cents
            driftTimer = 0.3f + 0.5f * std::abs (noise.next());
        }
        drift += (driftTarget - drift) * timeCoef (sr, 250.0f, numSamples);

        const float pitch = currentPitch + c.pitchBend * c.perf.bendRange + scoop + vib * 0.45f + drift;
        currentFreq = std::clamp (midiToHz (pitch), 16.0f, (float) (sr * 0.2));
        breathTarget = clamp01 (breathTarget * (1.0f + 0.15f * vib));   // the breath pulses with the vibrato
    }

    // A new note starts from what this pitch needed last time.
    const int noteIndex = std::clamp ((int) std::lround (targetPitch), 0, 127);
    if (fresh)
    {
        for (size_t m = 0; m < (size_t) numModels; ++m)
        {
            if (envelope > 0.02f) intonation[m].setCents (tuning[m][(size_t) noteIndex]);
            else                  intonation[m].reset (tuning[m][(size_t) noteIndex]);
        }
        fresh = false;
    }

    updateCoefficients (c);
    for (auto& t : intonation)
        t.setTarget (currentFreq);

    const float chiffCoef = 1.0f - timeCoef (sr, 18.0f + 30.0f * chiffAmt);
    const float wJet = modelWeight[jetModel] * jetNorm, wReed = modelWeight[reedModel] * reedNorm,
                wLip = modelWeight[lipModel] * lipNorm;
    float peak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        envelope += ((gate ? 1.0f : 0.0f) - envelope) * (gate ? attackCoef : releaseCoef);
        pressure += (breathTarget - pressure) * pressureCoef;
        fadeGain += ((gate ? 1.0f : 0.0f) - fadeGain) * (gate ? 0.01f : fadeCoef);
        chiffEnv *= chiffCoef;

        const float n = noise.next();
        const float blow = envelope * (1.0f + n * (0.35f * noiseAmt + 0.9f * chiffAmt * chiffEnv));

        float y = 0.0f;
        if (wJet > 0.0f)  { const float s = tickJet  (blow * (0.95f + 0.35f * pressure));  intonation[jetModel].process (s);  y += wJet * s; }
        if (wReed > 0.0f) { const float s = tickReed (blow * (0.42f + 0.38f * pressure)); intonation[reedModel].process (s); y += wReed * s; }
        if (wLip > 0.0f)  { const float s = tickLips (blow * (0.60f + 0.50f * pressure));  intonation[lipModel].process (s);  y += wLip * s; }

        // Membrane buzz: the high part of the tone drives a saturating
        // membrane whose rattle is heard in a bright band.
        if (buzzAmt > 0.001f)
        {
            const float h = buzzHP.process (y);
            y += buzzAmt * 0.55f * buzzBP.process (std::tanh (h * 14.0f));
        }

        y = body.process (y);

        // Air heard directly, mostly from jets.
        y += airAmt * 0.09f * (envelope * pressure + 0.6f * chiffEnv * chiffAmt) * airBP.process (n);

        y = outDC.process (outLP.process (y)) * levelGain * fadeGain;

        if (! std::isfinite (y))
        {
            reset();
            return;
        }

        out[i] += y;
        peak = std::max (peak, std::abs (y));
    }

    alignPhases();

    // A cracked note: after 60 ms without its fundamental, darken the bore
    // (the player eases the embouchure) until it drops back, then relax slowly.
    for (size_t m = 0; m < (size_t) numModels; ++m)
    {
        const bool settled = timeSinceOn * 1000.0f > 1.5f * p.attack + 60.0f;
        const bool cracked = gate && settled && modelWeight[m] > 0.0f && intonation[m].isCracked();
        crackTime[m] = cracked ? crackTime[m] + blockSeconds : 0.0f;
        if (crackTime[m] > 0.06f)
            guard[m] = std::min (1.0f, guard[m] + blockSeconds / 0.08f);
        else
            guard[m] = std::max (0.0f, guard[m] - blockSeconds / 1.5f);
    }

    // Remember what this note needed, once the pitch has settled.
    if (gate && timeSinceOn > 0.12f && std::abs (currentPitch - targetPitch) < 0.05f)
        for (size_t m = 0; m < (size_t) numModels; ++m)
            if (modelWeight[m] > 0.05f && intonation[m].hasLocked())
            {
                auto& slot = tuning[m][(size_t) noteIndex];
                slot += (intonation[m].getCents() - slot) * 0.2f;

                // Neighbouring notes that were never played start from this guess.
                for (int d = -7; d <= 7; ++d)
                {
                    const int k = noteIndex + d;
                    if (d != 0 && k >= 0 && k < 128)
                        tuning[m][(size_t) k] += (slot - tuning[m][(size_t) k]) * 0.01f * std::exp (-std::abs ((float) d) / 3.0f);
                }
            }

    if (! gate)
    {
        silentTime = peak < 1.0e-5f ? silentTime + blockSeconds : 0.0f;
        if (silentTime > 0.05f || fadeGain < 1.0e-4f)
            reset();
    }
}

//==============================================================================
void WindEngine::prepare (double sampleRate)
{
    sr = sampleRate;
    for (size_t i = 0; i < voices.size(); ++i)
        voices[i].prepare (sr, 0x1234567u + (uint32_t) i * 7919u);
    morphCoef = timeCoef (sr, 40.0f, controlBlock);
    reset();
}

void WindEngine::reset()
{
    for (auto& v : voices)
        v.reset();
    for (auto& row : tuning)
        row.fill (0.0f);
    heldNotes.clear();
    sustainedNotes.clear();
    morph = morphTarget;
}

WindVoice* WindEngine::findVoiceFor (int note)
{
    for (auto& v : voices)
        if (v.isActive() && v.getNote() == note)
            return &v;

    for (auto& v : voices)
        if (! v.isActive())
            return &v;

    // Steal: prefer released voices, then the oldest.
    WindVoice* best = nullptr;
    for (auto& v : voices)
        if (best == nullptr
            || (! v.isGateOn() && best->isGateOn())
            || (v.isGateOn() == best->isGateOn() && v.getAge() < best->getAge()))
            best = &v;
    return best;
}

void WindEngine::noteOn (int note, float velocity)
{
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    heldNotes.push_back (note);
    sustainedNotes.erase (std::remove (sustainedNotes.begin(), sustainedNotes.end(), note), sustainedNotes.end());

    if (perf.mono)
    {
        auto& v = voices[0];
        if (v.isGateOn())
            v.slideTo (note, velocity);   // legato: one breath, the fingers move
        else
            v.noteOn (note, velocity);
        v.setAge (++counter);
        return;
    }

    auto* v = findVoiceFor (note);
    v->noteOn (note, velocity);
    v->setAge (++counter);
}

void WindEngine::noteOff (int note)
{
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());

    if (sustainDown)
    {
        sustainedNotes.push_back (note);
        return;
    }

    if (perf.mono)
    {
        auto& v = voices[0];
        if (v.getNote() != note)
            return;

        if (! heldNotes.empty())
            v.slideTo (heldNotes.back(), 0.8f);   // fall back to the key still held
        else
            v.noteOff();
        return;
    }

    for (auto& v : voices)
        if (v.isGateOn() && v.getNote() == note)
            v.noteOff();
}

void WindEngine::setSustain (bool down)
{
    sustainDown = down;
    if (! down)
    {
        auto pending = sustainedNotes;
        sustainedNotes.clear();
        for (int n : pending)
            if (std::find (heldNotes.begin(), heldNotes.end(), n) == heldNotes.end())
                noteOff (n);
    }
}

void WindEngine::allNotesOff()
{
    heldNotes.clear();
    sustainedNotes.clear();
    for (auto& v : voices)
        v.noteOff();
}

int WindEngine::getNumActiveVoices() const noexcept
{
    int n = 0;
    for (auto& v : voices)
        n += v.isActive() ? 1 : 0;
    return n;
}

void WindEngine::render (float* out, int numSamples) noexcept
{
    std::fill (out, out + numSamples, 0.0f);

    for (int start = 0; start < numSamples; start += controlBlock)
    {
        const int n = std::min (controlBlock, numSamples - start);

        morph += (morphTarget - morph) * morphCoef;
        ControlFrame frame;
        frame.inst = blend (instA, instB, morph);
        frame.weights = exciterWeights (instA, instB, morph);
        frame.perf = perf;
        frame.pitchBend = pitchBend;
        frame.controller = controller;

        for (auto& v : voices)
            v.render (out + start, n, frame, tuning);
    }
}

} // namespace wm
