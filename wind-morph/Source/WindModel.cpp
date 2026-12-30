#include "WindModel.h"
#include <memory>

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

    /** Its gain there. */
    float onePoleGain (float pole, double sr, double hz) noexcept
    {
        const double c = std::cos (2.0 * (double) pi * hz / sr), a = (double) pole;
        return (float) ((1.0 - a) / std::sqrt (1.0 - 2.0 * a * c + a * a));
    }

    // Output levels of the three waveguides differ a lot; these bring a typical
    // note of each to about the same loudness (measured by the render test).
    constexpr float jetNorm = 0.21f, reedNorm = 0.75f, lipNorm = 1.1f;
    constexpr float holeLevel = 0.045f;      // sound 1.6's air at a moving finger
    constexpr float membraneLevel = 0.80f;   // sound 1.6's dimo, set (tools/measure/voicing.py) so a full note keeps sound 1.5's measured balance

    // Sound 1.7: how a note is started, for the jet, reed and lips. Tuned by
    // measuring the model's own attacks, overshoot and cracks; not fitted to recordings.
    constexpr std::array<float, numExciters> tongueBreaths { 0.6f, 0.2f, 0.5f };    // how much the breath pulses
    constexpr std::array<float, numExciters> tongueHolds   { 0.8f, 0.75f, 0.8f };   // breath (0..1) at which the bore starts to take over
    constexpr std::array<float, numExciters> tonguePeriods { 4.0f, 4.0f, 6.0f };    // periods it takes to
    constexpr std::array<float, numExciters> settledTone   { 0.92f, 0.45f, 0.187f }; // a held note's fundamental (RMS in the bore) for each unit of breath, nearly the same for every note
    constexpr std::array<float, numExciters> tongueEasing  { 4.0f, 1.3f, 1.2f };    // how late the player eases off as the note fills in (higher = later)
    constexpr float jetTongue = -0.15f, lipTongue = -0.4f;                          // how far the jet and lips are moved

    // Sound 1.8: the same, chosen by a search over the model's own attack time, rise,
    // overshoot, early pitch and slow attacks; not fitted to recordings either.
    constexpr float jetTongue18 = -0.05f, lipTongue18 = -1.0f;
    constexpr float lipLead = -1.1f;                                                // the lips move this far (radians) behind the pitch
    constexpr std::array<float, numExciters> tongueEasing18 { 4.9f, 1.75f, 1.7f };
    constexpr std::array<float, numExciters> tongueCalm     { 0.55f, 0.5f, 1.0f };  // less air noise in the tone while the player drives it, or it is amplified
    // The highest peak in the bore for each unit of breath. A settled note stays below
    // it on every instrument, so only a roar, a crack or a collision ever reaches it.
    constexpr float jetCeiling = 2.2f, cylinderCeiling = 0.78f, coneCeiling = 1.05f, lipCeiling = 0.41f;

    // Sound 1.11: the open pipe and the dimo.
    constexpr float openNorm = 0.36f;        // brings it to the level of the jet it replaces
    constexpr float openPush = 0.12f;        // how much each swing of the jet adds to the wave
    constexpr float openAirHz = 1000.0f;     // a jet's turbulence is dark: its breath noise falls above this
    constexpr float openAirGain = 11.0f;
    constexpr float openHissHz = 2600.0f, openHiss = 0.25f;   // the air heard directly: lower and softer than the old jet's
    constexpr float openTongue = 3.0f;       // how far the jet is moved to start a note
    constexpr float openTone = 0.9f;         // a held note's fundamental (RMS in the bore) for each unit of breath
    constexpr float openCeiling = 2.4f;
    constexpr float skinHz = 3500.0f;        // the unstretched membrane's resonance; it rises as it swings
    constexpr float skinDamping = 0.15f;
    constexpr float skinStiffening = 3.0f;
    constexpr float skinSlack = 0.35f;       // wrinkles: it rests off its centre
    constexpr float skinSnap = 30.0f;        // ... and pulls tight when it swings outward past them
    constexpr float skinRing = 5500.0f;      // where it is heard best (Hz), and how narrowly
    constexpr float skinRingQ = 2.4f;
    constexpr float skinLoad = 0.02f;        // how much its movement takes from the pipe
    constexpr float skinSeconds = 0.00032f;  // the time sound takes from the mouth hole to the membrane's (about 11 cm)
    constexpr float skinLevel = 4.2f;
    constexpr float skinTilt = 0.098f;       // it is heard less on higher notes, by this much (log) each semitone

    float smoothStep (float x) noexcept                 { return x * x * (3.0f - 2.0f * x); }
    float softStart (float attackMs, float fullMs) noexcept { return clamp01 (fullMs / std::max (1.0f, attackMs)); }   // 1 for a quick attack, towards 0 for a slow one

    // Sound 1.9: how much louder (dB per dB of breath) and brighter each family gets as
    // it's blown harder. Set by hand so a soft note is about 10 dB under a loud one at the
    // default Velocity Sens; not fitted to recordings.
    constexpr std::array<float, numExciters> breathLoudness { 1.5f, 1.3f, 1.2f };
    constexpr std::array<float, numExciters> breathShine    { 0.5f, 0.6f, 0.8f };
    constexpr float usualBreath = 0.88f;     // velocity 0.8 at the default Velocity Sens keeps its level

    // Wind Morph 3: scale degrees of a tradition.
    int degreeOf (int note, int tonic) noexcept         { return ((note - tonic) % 12 + 12) % 12; }
    bool isOpen (const Tradition& t, int note, int tonic) noexcept { return ((t.openNotes >> degreeOf (note, tonic)) & 1) != 0; }

    /** The next open note above, in semitones: where a grace note flicks to. */
    float upperNeighbour (const Tradition& t, int note, int tonic) noexcept
    {
        for (int k = 1; k <= 3; ++k)
            if (isOpen (t, note + k, tonic))
                return (float) k;
        return 2.0f;
    }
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

    double Biquad::powerAt (double sr, double hz) const noexcept
    {
        const double w = 2.0 * (double) pi * hz / sr, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const double dr = 1.0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        return (nr * nr + ni * ni) / std::max (1.0e-30, dr * dr + di * di);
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
                    cents = std::clamp (cents - 0.5f * trust * err, -300.0f, 300.0f);
                    locked = locked || trust > 0.5f;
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
    ornamentRng.state = (seed * 2654435761u) | 1u;
    liveRng.state = (seed * 40503u) | 1u;
    live.noteCount = 0;

    // Room for the lowest note (MIDI 12, ~16 Hz) on the longest waveguide
    // (two periods), plus the tuning correction.
    const int maxLen = (int) std::ceil (sr / 16.0 * 2.6) + 16;
    jetBore.setMaxSamples (maxLen);
    jetDelay.setMaxSamples (maxLen);
    reedBore.setMaxSamples (maxLen);
    lipBore.setMaxSamples (maxLen);
    openBore.setMaxSamples (maxLen);
    openJet.setMaxSamples (maxLen);

    for (auto& t : intonation)
        t.prepare (sr);
    for (auto& t : refPhase)
        t.prepare (sr);

    buzzHP.setHighPass (sr, 1100.0, 0.7);
    buzzBP.setBandPass (sr, 3600.0, 0.9);
    airBP.setBandPass (sr, 5200.0, 0.55);
    airHz = 5200.0f;
    membraneBP.setBandPass (sr, 2100.0, 1.2);
    outLP.setLowPass (sr, std::min (15000.0, sr * 0.42), 0.6);
    airLP.setLowPass (sr, std::min (15000.0, sr * 0.42), 0.6);
    outDC.r  = (float) std::exp (-2.0 * (double) pi * 12.0 / sr);
    jetDC.r  = (float) std::exp (-2.0 * (double) pi * 20.0 / sr);
    lipDC.r  = (float) std::exp (-2.0 * (double) pi * 20.0 / sr);
    openAir.setPole (lowpassPole (sr, openAirHz));
    openDC.r = (float) std::exp (-2.0 * (double) pi * 5.0 / sr);
    reset();
}

void WindVoice::reset()
{
    radNow = {};
    active = gate = tongueDue = false;
    tongueLeft = tongue = lipMove = changing = 0.0f;
    settling = false;
    tuneIn.fill (1.0f);
    peakNow.fill (0.0f);
    fresh = true;
    envelope = pressure = fadeGain = chiffEnv = 0.0f;
    crackTime.fill (0.0f);
    guard.fill (0.0f);
    phaseTrim.fill (0.0f);
    jetBore.clear(); jetDelay.clear(); reedBore.clear(); lipBore.clear();
    jetLoss.reset(); jetDC.reset(); reedLoss.reset(); reedDC.reset();
    lipFilter.reset(); lipLoss.reset(); lipDC.reset();
    openBore.clear(); openJet.clear(); openLoss.reset(); openDC.reset(); jetLag1.reset(); jetLag2.reset(); octaveLag1.reset(); octaveLag2.reset(); openAir.reset();
    dimoSkin = {};
    dimoSound = 0.0f;
    buzzHP.reset(); buzzBP.reset(); body.reset(); airBP.reset(); outLP.reset(); outDC.reset();
    formJet.reset(); formReed1.reset(); formReed2.reset(); formLip.reset();
    refEnv = 0.0f; modelGain = 1.0f;
    refTrim.fill (0.0f);
    for (auto& t : refPhase) t.reset (0.0f);
    for (auto& r : ref) { r.sample = nullptr; r.pos = 0.0; r.fade = 1.0f; }
    refRestart = false;
    breathWob = wobTarget = onsetCents = dip = 0.0f;
    breathGain = highGain = 1.0f;
    breathLow = 0.0f;
    darkA = darkB = darkPole = darkPoleTo = {};
    darkGain = darkGainTo = { 1.0f, 1.0f };
    airLP.reset();
    leanGain = 1.0f;
    opened = 0.0f;
    wobTimer = 0.0f;
    noteBreath = 1.0f;
    east = {};
    formEast1.reset(); formEast2.reset();
    graceDue = slurDue = false;
    tuneSnap = true;
    graceLeft = graceSemis = ornament = slurOffset = slurFast = slurSlow = 0.0f;
    halfSmooth = tuneSmooth = airFollow = dronePhase = droneEnv = 0.0f;
    {
        const auto count = live.noteCount;   // carries on, so a repeated phrase varies
        live = {};
        live.noteCount = count;
        liveLoss = 1.0f;
        membraneBP.reset();
    }
}

void WindVoice::noteOn (int newNote, float vel)
{
    const bool wasSounding = active && envelope > 0.02f;
    const float gap = active ? timeSinceOn : 10.0f;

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
    tongueDue = true;
    timeSinceOn = 0.0f;
    scoopDecay = 1.0f;
    if (! wasSounding)
        vibPhase = 0.0f;

    refRestart = true;
    if (enhanced)
    {
        // No two breaths are the same: a little pitch overshoot and level difference per note.
        onsetCents = noise.next() * 6.0f;
        noteBreath = 1.0f + noise.next() * 0.04f;
        dip = 0.0f;
    }

    // Wind Morph 3: whether this note gets a grace note is decided when the
    // block knows the instrument's tradition.
    ++live.noteCount;
    live.gap = gap;
    live.slideScale = 1.0f;
    live.sliding = false;
    live.bloom = live.heldFor = 0.0f;
    graceDue = true;
    graceChance = 0.5f + 0.5f * ornamentRng.next();
    tuneSnap = true;
}

void WindVoice::slideTo (int newNote, float vel)
{
    if (! active)
    {
        noteOn (newNote, vel);
        return;
    }

    slurDue = true;
    slurFrom = targetPitch;
    ++live.noteCount;
    live.sliding = false;
    live.heldFor = 0.0f;
    live.bloom = std::min (live.bloom, 0.3f);   // each held note blooms afresh
    graceLeft = 0.0f;
    note = newNote;
    velocity = std::clamp (vel, 0.0f, 1.0f);
    targetPitch = (float) newNote;
    gate = true;
    fresh = true;
    silentTime = 0.0f;
    chiffEnv = std::max (chiffEnv, enhanced ? 0.35f : 0.2f);   // a slurred note has just a hint of articulation
    if (enhanced)
        dip = 1.0f;                                              // the air dips as the fingers move
}

void WindVoice::updateCoefficients (const ControlFrame& c) noexcept
{
    const auto& p = c.inst;

    modelWeight[jetModel]  = c.weights[0] * (1.0f - c.open);
    modelWeight[openModel] = c.weights[0] * c.open;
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
        jetLoopGain = (1.0f - 0.10f * p.damping) * liveLoss;
        jetBoreLen = std::max (3.0f, 1.5f * (float) (sr / f) - onePolePhaseDelay (pole, sr, f) - 2.0f);

        float ratio = 0.29f + 0.07f * p.embouchure;
        const float push = clamp01 ((breathTarget - 0.92f) / 0.08f);   // blowing very hard overblows
        ratio *= 1.0f - 0.42f * push;
        jetLen = std::max (1.5f, jetBoreLen * ratio);
    }

    // The open pipe (sound 1.11). A wave comes back upright after one period, so
    // every harmonic resonates. The jet takes half a period to cross to the edge,
    // which feeds the fundamental and leaves the octave to the bore.
    if (modelWeight[openModel] > 0.0f)
    {
        const float f = modelFreq (openModel);
        const float pole = lowpassPole (sr, boreCutoff (900.0, p.brightness, 4.0, f) * (1.0 - 0.75 * guard[openModel] * (1.0 - overblow)));   // an overblown octave is no crack
        openLoss.setPole (pole);
        openGain = (0.86f + 0.06f * p.bore) * (1.0f - 0.05f * p.damping) * (0.6f + 0.4f * liveLoss);
        openLen = std::max (4.0f, (float) (sr / f) - onePolePhaseDelay (pole, sr, f));

        // A jet follows slow swings and hardly the fast ones, so the overtones the edge makes
        // are kept by the pipe and not fought (or taken over) by the jet.
        const float lag = lowpassPole (sr, 1.2 * (double) f);
        jetLag1.setPole (lag);
        jetLag2.setPole (lag);
        openJetLen = std::max (1.0f, 0.5f * (float) (sr / f) - 2.0f * onePolePhaseDelay (lag, sr, f));
        overblow = smoothStep (clamp01 ((breathTarget - 0.92f) / 0.06f));
        const float octave = lowpassPole (sr, 2.4 * (double) f);
        octaveLag1.setPole (octave);
        octaveLag2.setPole (octave);
        octaveLen = std::max (1.0f, 0.25f * (float) (sr / f) - 2.0f * onePolePhaseDelay (octave, sr, 2.0 * (double) f));

        // Driven a set amount past the breath at which the pipe just speaks. A soft
        // note is still past it, but less: it is purer, as well as quieter.
        openOffset = c.jetOffset * (1.0f + 0.6f * (p.embouchure - 0.5f));
        openRest = std::tanh (openOffset);
        const float air = std::max (0.2f, pressure * (0.95f + 0.35f * pressure));
        const float kept = openGain * onePoleGain (pole, sr, f), follows = onePoleGain (lag, sr, f);   // very high notes lose more in the pipe
        openSlope = 0.98f / (follows * follows) * c.jetDrive * (1.0f - kept) / (openPush * (1.0f - openRest * openRest)) / std::sqrt (air * 0.85f);
        openKick = openTongue / openSlope;
        octaveGain = 1.3f * (1.0f - openGain * onePoleGain (pole, sr, 2.0 * (double) f)) / (1.0f - kept);   // the octave loses more, so it needs more

        auto& skin = dimoSkin;
        skin.on = east.dimo > 0.0f && p.buzz > 0.001f;
        if (skin.on)
        {
            skin.steps = sr < 50000.0 ? 2 : 1;
            const double hz = (double) skinHz * std::exp2 (1.2 * ((double) c.perf.membraneTension - 0.5));
            const double k = 2.0 * std::tan ((double) pi * std::min (0.3, hz / (sr * skin.steps)));   // this resonance, on this step
            skin.a = (float) ((double) skinDamping * k);
            skin.stiff = (float) (k * k);
            if (std::abs (c.perf.membraneTension - skin.tension) > 0.002f || ! coupledSkin)
            {
                skin.tension = c.perf.membraneTension;
                coupledSkin = true;
                membraneBP.setBandPass (sr, (double) skinRing * std::exp2 (0.8 * ((double) skin.tension - 0.5)), skinRingQ);
            }
            skin.place = std::min (skinSeconds * (float) sr, 0.42f * openLen);
        }
    }
    else
        dimoSkin.on = false;
    if (! dimoSkin.on && coupledSkin)
    {
        coupledSkin = false;
        membraneBP.setBandPass (sr, 2100.0, 1.2);   // sound 1.6's, for a dizi with another exciter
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
        if (c.perf.dynamics)
        {
            // Read at both points, a tube returns even harmonics at (full - half): that
            // cancels them even in a full cone. Sound 1.9 moves over to the full
            // length (nearly) alone, so a cone's even harmonics are about as strong as its odd ones.
            const float x = clamp01 ((cone - 0.1f) / 0.5f), open = smoothStep (x);
            reedFullGain = lerp (0.5f * cone, 0.95f, open);
            reedHalfGain = 1.0f - reedFullGain;
        }
        reedTongue = 0.05f + 0.2f * (1.0f - cone) * (1.0f - cone);   // a cone answers more strongly, so it needs less
        if (c.perf.poised)   // the lowest cones (bassoon) roar if pushed; higher ones need more
            reedTongue = 0.05f + 0.1f * cone * clamp01 ((f - 110.0f) / 40.0f) + 0.33f * (1.0f - cone) * (1.0f - cone);
        if (c.perf.dynamics)
        {
            // Read at its full length, a cone fills more slowly, so the reed is pushed harder to start it.
            const float x = clamp01 ((cone - 0.1f) / 0.5f);
            reedTongue *= lerp (1.0f, 3.3f, smoothStep (x));
        }

        // A cone is kept darker relative to its note (and capped), or low
        // notes prefer their second mode.
        const double cylHz  = boreCutoff (1100.0, p.brightness, 3.4, f);
        const double coneHz = std::min (1100.0 * std::exp2 (2.4 * (double) p.brightness) * std::clamp ((double) f / 262.0, 0.25, 8.0),
                                        16.0 * (double) f);
        const float pole = lowpassPole (sr, std::exp (lerp ((float) std::log (cylHz), (float) std::log (coneHz), cone))
                                                * (1.0 - 0.75 * guard[reedModel]));
        reedLoss.setPole (pole);
        reedDC.r = (float) std::exp (-2.0 * (double) pi * (1.0 + 29.0 * (double) cone) / sr);   // only the cone's path builds up DC
        if (c.perf.dynamics)
            // Kept well under the note: a low cut close to it turns the fundamental's phase, which
            // pulled the lowest sax and bassoon notes out of tune with their own overtones.
            reedDC.r = (float) std::exp (-2.0 * (double) pi * std::min (1.0 + 29.0 * (double) cone, 0.06 * (double) f) / sr);
        reedLoopGain = lerp (0.95f, 0.98f, cone) * (1.0f - 0.06f * p.damping) * (0.5f + 0.5f * liveLoss);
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

    if (c.perf.enhanced)
    {
        // Resonances of the real bodies that a bare waveguide lacks: the
        // flute's singing band, the reed's nasal pair, the horn's bell.
        // In Wind Morph 3 an Eastern instrument's own resonances take their place.
        const double fam = east.on ? 1.0 - (double) east.weight : 1.0;
        formJet.setPeak (sr, 2700.0, 1.4, 3.0 * (double) c.weights[0] * fam);
        formReed1.setPeak (sr, 1300.0, 2.2, 4.0 * (double) c.weights[1] * fam);
        formReed2.setPeak (sr, 3000.0, 2.6, 2.5 * (double) c.weights[1] * fam);
        formLip.setPeak (sr, 1700.0, 1.2, 3.0 * (double) c.weights[2] * fam);
    }
}

void WindVoice::startTongue (const ControlFrame& c) noexcept
{
    // Left to itself, a waveguide's tone grows out of breath noise by a fixed
    // factor per trip along the bore, so a low note, whose trips are long, takes
    // most of a second to speak, and a higher mode sometimes gets there first (a
    // crack). A player doesn't wait: the lips already buzz, or the tongue sets the
    // reed or jet moving, at the note they want. So a new note starts with the
    // exciter moved at the pitch being aimed at. That holds until most of the
    // breath has arrived (so the Attack knob still sets the pace), then hands
    // over to the bore within a few periods. Slurs don't use it: the tube already sounds.
    if (tongueDue && c.perf.tongued)
    {
        tongueAmt = clamp01 (1.0f - 2.0f * envelope);   // none while the last note still sounds: it carries the tube along
        tonguePhase = 0.0f;
        tongueLeft = 1.0f;
    }
    tongueDue = false;
    if (! c.perf.tongued)
        tongueLeft = 0.0f;
    if (tongueLeft <= 0.0f)
        return;

    // The player eases off as the tube answers, and stops pushing once the note has
    // its settled level for this breath. Without this, slow attacks swell far past
    // that level and drop back (brass most).
    const float blown[] { 0.95f + 0.35f * pressure, 0.42f + 0.38f * pressure, 0.60f + 0.50f * pressure };

    float total = 0.0f, periods = 0.0f, ease = 0.0f;
    tongueBreath = tongueHold = 0.0f;
    for (size_t m = 0; m < (size_t) numExciters; ++m)
    {
        total        += c.weights[m];
        tongueBreath += c.weights[m] * tongueBreaths[m];
        tongueHold   += c.weights[m] * tongueHolds[m];
        periods      += c.weights[m] * tonguePeriods[m];
        float reached = intonation[m].getLevel() / (settledTone[m] * blown[m] * std::max (0.02f, envelope));
        if (m == 0 && c.open > 0.5f)
            reached = intonation[openModel].getLevel() / (openTone * blown[m] * std::max (0.02f, envelope));
        ease         += c.weights[m] * clamp01 ((c.perf.poised ? tongueEasing18[m] : tongueEasing[m]) * (1.0f - reached));
    }
    total = std::max (total, 1.0e-6f);
    tongueBreath /= total;
    tongueHold /= total;
    tongueEase = ease / total;
    tongueInc = 2.0f * pi * currentFreq / (float) sr;
    tongueStep = currentFreq * total / (periods * (float) sr);
    if (c.perf.poised)
        poiseTongue (c, total);

    // The pitch heard now is the player's, not the bore's: nothing to correct or remember yet.
    for (auto& t : intonation)
        t.setTrust (0.0f);
}

void WindVoice::poiseTongue (const ControlFrame& c, float total) noexcept
{
    const auto& w = c.weights;
    const float cone = 1.0f - clamp01 (c.inst.bore);

    // A cylindrical reed only keeps itself going near full breath, so letting go of
    // it earlier made slow attacks drop out. A cone starts to roar if held that long.
    tongueHold = (0.8f * w[0] + lerp (0.9f, 0.71f, clamp01 (1.3f * cone)) * w[1] + 0.7f * w[2]) / total;
    const float periods = 4.5f * w[0] + (4.0f + 2.0f * cone) * w[1] + 8.0f * w[2];
    tongueStep = currentFreq * total / (periods * (float) sr);
    tongueBreath = (0.6f * w[0] + (0.05f + 0.03f * cone) * w[1]) / total;
    calm = (tongueCalm[0] * w[0] + tongueCalm[1] * w[1] + tongueCalm[2] * w[2]) / total;

    // Nothing speaks below a certain breath: the tone then comes up faster than
    // the breath does, as on the real instruments, not in step with it.
    rampFrom = (0.11f * w[0] + (0.13f + 0.10f * cone) * w[1] + 0.03f * w[2]) / total;
    const float rampTo = (0.6f * w[0] + (0.37f + 0.13f * cone) * w[1] + 0.25f * w[2]) / total;
    rampScale = 1.0f / (rampTo - rampFrom);

    // A slow attack is tongued gently. A jet is the exception: at low breath it
    // needs more help, or it stays silent and then jumps in.
    const float quick = softStart (c.inst.attack, 120.0f);
    tongueEase *= (w[0] * lerp (5.0f, 1.0f, quick) + w[1] * lerp (0.6f, 1.0f, quick) + w[2] * softStart (c.inst.attack, 60.0f)) / total;
}

void WindVoice::easeTuningIn (const ControlFrame& c, float blockSeconds) noexcept
{
    // The correction a bore needs grows with its level: a low bassoon note needs
    // none as it starts and over 100 cents once settled. Used from the first
    // moment, the remembered correction made every repeated note start flat.
    if (! c.perf.poised || ! settling)
    {
        settling = false;
        tuneIn.fill (1.0f);
        return;
    }

    static constexpr std::array<float, numExciters> from { 0.1f, 0.35f, 0.1f }, to { 0.4f, 0.6f, 0.4f };
    const std::array<float, numExciters> blown { 0.95f + 0.35f * pressure, 0.42f + 0.38f * pressure, 0.60f + 0.50f * pressure };
    const std::array<float, numExciters> full { settledTone[0], settledTone[1] * (0.95f + 0.3f * (1.0f - c.inst.bore)), settledTone[2] };
    settling = false;
    for (size_t m = 0; m < (size_t) numExciters; ++m)
    {
        const float level = intonation[m].getLevel() / (full[m] * blown[m]);
        tuneIn[m] = std::max (tuneIn[m], smoothStep (clamp01 ((level - from[m]) / (to[m] - from[m]))));
        if (timeSinceOn > 0.5f)   // a note that never fills (extreme settings) gets it all the same
            tuneIn[m] = std::min (1.0f, tuneIn[m] + blockSeconds / 0.015f);
        settling = settling || (c.weights[m] > 1.0e-3f && tuneIn[m] < 1.0f);
    }
    if (c.open > 0.0f)
    {
        auto& in = tuneIn[openModel];
        in = std::max (in, smoothStep (clamp01 ((intonation[openModel].getLevel() / (openTone * blown[0]) - from[0]) / (to[0] - from[0]))));
        if (timeSinceOn > 0.5f)
            in = std::min (1.0f, in + blockSeconds / 0.015f);
        settling = settling || in < 1.0f;
    }

    if (settling)
        for (auto& t : intonation)
            t.setTrust (0.0f);   // still changing: nothing to learn yet
}

float WindVoice::readTube (const dsp::Delay& tube, float delay, float oldDelay) const noexcept
{
    // Tonguing a new pitch while the tube still sounds used to change its length
    // in one sample. That cut the wave: a click that then echoed along the tube,
    // up to 26 dB over the note on brass. So the length moves over a few milliseconds.
    const float now = tube.read (delay);
    if (changing <= 0.0f)
        return now;
    return now + (tube.read (oldDelay) - now) * smoothStep (changing);
}

float WindVoice::holdLevel (Model m, float s) noexcept
{
    // Only so much sound can come from so much breath.
    if (! poised)
        return s;
    auto& peak = peakNow[(size_t) m];
    peak = std::max (std::abs (s), peak * peakDecay);
    const float most = ceiling[(size_t) m];
    return peak > most ? s * most / peak : s;
}

float WindVoice::tickJet (float pIn) noexcept
{
    const float boreOut = readTube (jetBore, jetBoreLen - 1.0f, oldJetBore - 1.0f);
    float temp = -jetLoss.process (boreOut) * jetLoopGain;
    temp = jetDC.process (temp);

    float pd = pIn - jetRefl * temp;
    jetDelay.write (pd);
    pd = readTube (jetDelay, jetLen, oldJet);
    if (tongueLeft > 0.0f)
        pd += (poised ? jetTongue18 : jetTongue) * pIn * tongue;

    // Jet deflection: the cubic sigmoid of Cook's flute.
    pd = std::clamp (pd * (pd * pd - 1.0f), -1.0f, 1.0f);

    jetBore.write (pd + endRefl * temp);
    return boreOut;
}

float WindVoice::tickOpen (float pIn) noexcept
{
    const float boreOut = readTube (openBore, openLen - 1.0f, oldOpen - 1.0f);
    const float back = openDC.process (openGain * openLoss.process (boreOut));

    // The pipe's air swings the jet across the edge; each swing feeds the pipe.
    openJet.write (back);
    float swing = jetLag2.process (jetLag1.process (readTube (openJet, openJetLen, oldOpenJet)));
    const float faster = octaveLag2.process (octaveLag1.process (openJet.read (octaveLen)));
    if (overblow > 0.0f)
        swing = std::min (1.0f, 2.0f - 2.0f * overblow) * swing + std::min (1.0f, 2.0f * overblow) * octaveGain * faster;
    if (tongueLeft > 0.0f)
        swing -= openKick * tongue;   // moved at the pitch being aimed at
    if (wake > 0.0f)
    {
        swing -= openKick * wake * std::sin (wakePhase);
        wakePhase += 2.0f * pi * currentFreq / (float) sr;
        if (wakePhase > 2.0f * pi) wakePhase -= 2.0f * pi;
    }
    const float jet = std::tanh (openSlope * swing + openOffset) - openRest;

    openBore.write (std::clamp (back - openPush * pIn * jet, -8.0f, 8.0f));
    if (dimoSkin.on)
        dimoSound = tickMembrane();
    return boreOut;
}

float WindVoice::tickMembrane() noexcept
{
    // The dimo: a skin over a hole between the mouth hole and the fingers. The
    // pressure inside pushes it; it stiffens as it stretches, which squares off its
    // swing and throws energy up to where it rings (5 to 7 kHz when blown full).
    // Its movement takes air from the pipe. The step is solved implicitly, so it
    // can't gain energy however hard it is driven.
    auto& s = dimoSkin;
    const float outward = s.place, inward = openLen - s.place;
    const float pressureHere = openBore.read (outward) - openBore.read (inward);
    const float push0 = s.drive, push1 = pressureHere + skinSlack;
    s.drive = push1;

    float sound = 0.0f, flow = 0.0f;
    for (int i = 0; i < s.steps; ++i)
    {
        const float push = s.steps == 1 ? push1 : 0.5f * (i == 0 ? push0 + push1 : 2.0f * push1);
        const float tight = clamp01 (0.5f + 4.0f * s.x);
        const float spring = 0.5f * s.stiff * (1.0f + skinStiffening * s.x * s.x + skinSnap * smoothStep (tight));
        const float next = (2.0f * s.x - (1.0f - s.a + spring) * s.last + s.stiff * push) / (1.0f + s.a + spring);
        sound += next - 2.0f * s.x + s.last;   // what is heard is the skin's acceleration
        flow += next - s.last;
        s.last = s.x;
        s.x = next;
    }
    const float scale = 1.0f / (float) s.steps;
    flow *= skinLoad * scale / std::sqrt (s.stiff);
    openBore.add (outward, -flow);
    openBore.add (inward, flow);
    return sound * scale / s.stiff;
}

float WindVoice::tickReed (float pIn) noexcept
{
    const float half = readTube (reedBore, 0.5f * reedLen - 1.0f, 0.5f * oldReed - 1.0f);
    const float full = readTube (reedBore, reedLen - 1.0f, oldReed - 1.0f);
    const float r = reedDC.process (reedLoopGain * reedLoss.process (reedFullGain * full - reedHalfGain * half));
    const float pd = r - pIn;
    float opening = 0.7f + reedSlope * pd;
    if (tongueLeft > 0.0f)
        opening += reedTongue * tongue;
    const float reed = std::clamp (opening, -1.0f, 1.0f);
    reedBore.write (std::clamp (pIn + pd * reed, -4.0f, 4.0f));
    return half;
}

float WindVoice::tickLips (float pIn) noexcept
{
    const float mouth = 0.3f * pIn;
    const float bore = lipReflect * lipLoss.process (readTube (lipBore, lipBoreLen - 1.0f, oldLip - 1.0f));
    const float x = lipFilter.process (mouth - bore);
    float parting = lipRest - 4.0f * x;
    if (tongueLeft > 0.0f)
        parting += poised ? lipTongue18 * lipMove : lipTongue * tongue;
    const float open = std::clamp (parting, 0.0f, 1.0f);   // lips part, then blow shut
    const float out = open * mouth + (1.0f - open) * bore;
    lipBore.write (std::clamp (lipDC.process (out), -4.0f, 4.0f));
    return out;
}

void WindVoice::alignReferences (const std::array<float, 2>& refW) noexcept
{
    // Like alignPhases: a recording and the model sounding the same note
    // would otherwise sit at a random phase and could cancel when blended.
    // The recording's fundamental is nudged into step with the model's.
    int lead = -1;
    for (int m = 0; m < numModels; ++m)
        if (modelWeight[(size_t) m] > 0.02f && (lead < 0 || modelWeight[(size_t) m] > modelWeight[(size_t) lead]))
            lead = m;

    const double tl = lead >= 0 ? intonation[(size_t) lead].getTimeSinceCrossing() : -1.0;
    for (size_t k = 0; k < 2; ++k)
    {
        const double tr = refPhase[k].getTimeSinceCrossing();
        if (refW[k] <= 0.0f || tl < 0.0 || tr < 0.0)
        {
            refTrim[k] = 0.0f;
            continue;
        }
        const double period = sr / currentFreq;
        double d = (tr - tl) / period;
        d -= std::floor (d + 0.5);
        refTrim[k] = std::clamp ((float) (-60.0 * d), -40.0f, 40.0f);
    }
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

void WindVoice::easternBlock (const ControlFrame& c, float blockSeconds) noexcept
{
    const bool wasOn = east.on;
    east = {};
    live.on = false;
    liveLoss = 1.0f;
    std::array<float, 2> w {};
    for (size_t k = 0; k < 2; ++k)
        w[k] = c.perf.eastern && c.tradition[k] != nullptr ? std::max (0.0f, c.slotWeight[k]) : 0.0f;
    const float total = w[0] + w[1];
    if (total < 1.0e-4f)
    {
        if (wasOn)
        {
            ornament = slurOffset = slurFast = slurSlow = graceLeft = 0.0f;
            halfSmooth = tuneSmooth = 0.0f;
            tuneSnap = true;
            live.sliding = false;
            live.swell = live.swellSource = 0.0f;
            live.slideScale = 1.0f;
        }
        graceDue = slurDue = false;
        return;
    }

    const float style = clamp01 (c.perf.tradition);
    const int noteIndex = std::clamp ((int) std::lround (targetPitch), 0, 127);
    const size_t lead = w[1] > w[0] ? 1 : 0;
    const Tradition& lt = *c.tradition[lead];
    const int leadTonic = c.perf.tonic >= 0 ? c.perf.tonic % 12 : lt.tonic;

    float halfHole = 0.0f, tune = 0.0f, grace = 0.0f, graceMs = 0.0f, slurDip = 0.0f;
    float g1 = 0.0f, g2 = 0.0f, drone = 0.0f;
    for (size_t k = 0; k < 2; ++k)
    {
        if (w[k] <= 0.0f)
            continue;
        const Tradition& t = *c.tradition[k];
        const int tonic = c.perf.tonic >= 0 ? c.perf.tonic % 12 : t.tonic;
        const float wk = w[k];

        // A note outside the instrument's natural scale is half-holed or
        // cross-fingered: veiled, breathier and a little softer.
        halfHole += wk * (isOpen (t, noteIndex, tonic) ? 0.0f : t.halfHole) * style;
        if (c.perf.traditionalTuning)
            tune += wk * t.cents[(size_t) degreeOf (noteIndex, tonic)];

        east.yuri      += wk * t.yuri * style;
        east.breathVib += wk * t.breathVib * style;
        east.meend     += wk * t.meend * style;
        east.pulsedAir += wk * t.pulsedAir;
        east.freeReed  += wk * t.freeReed;
        east.dimo      += wk * t.dimo;
        grace   += wk * t.grace * style;
        graceMs += wk * t.graceMs / total;
        slurDip += wk * t.slurDip * style;
        drone   += wk * t.drone;
        g1 += wk * t.f1Db;
        g2 += wk * t.f2Db;
    }

    // The body's resonances, blended between the two instruments.
    {
        const Tradition* a = w[0] > 0.0f ? c.tradition[0] : c.tradition[1];
        const Tradition* b = w[1] > 0.0f ? c.tradition[1] : c.tradition[0];
        const float t = w[0] > 0.0f && w[1] > 0.0f ? w[1] / total : 0.0f;
        formEast1.setPeak (sr, logLerp (a->f1Hz, b->f1Hz, t), lerp (a->f1Q, b->f1Q, t), (double) g1);
        formEast2.setPeak (sr, logLerp (a->f2Hz, b->f2Hz, t), lerp (a->f2Q, b->f2Q, t), (double) g2);
    }

    if (c.perf.living)
    {
        livingBlock (c, halfHole, slurDip, blockSeconds);

        // The cavity behind a beating double reed (cheeks, chest, bell throat):
        // eased off, the low resonance fills out; pushed, the upper one takes over.
        const float beating = c.weights[1] * std::max (0.0f, 1.0f - east.freeReed) * std::min (1.0f, total);
        if (beating > 0.0f)
        {
            const float rel = std::clamp (pressure / std::max (0.05f, c.inst.breath) - 0.88f, -0.5f, 0.2f) * beating;
            const Tradition* a = w[0] > 0.0f ? c.tradition[0] : c.tradition[1];
            const Tradition* b = w[1] > 0.0f ? c.tradition[1] : c.tradition[0];
            const float t = w[0] > 0.0f && w[1] > 0.0f ? w[1] / total : 0.0f;
            formEast1.setPeak (sr, logLerp (a->f1Hz, b->f1Hz, t) * std::exp2 (0.25f * rel), lerp (a->f1Q, b->f1Q, t), (double) (g1 - 3.0f * rel));
            formEast2.setPeak (sr, logLerp (a->f2Hz, b->f2Hz, t), lerp (a->f2Q, b->f2Q, t), (double) (g2 + 7.0f * rel));
        }
    }

    // A drone pipe sounds the tonic for as long as the breath lasts (one
    // breath, so only in mono, where the notes are one line).
    if (c.perf.mono && drone > 0.0f && c.perf.drone > 0.0f)
    {
        int dn = lt.droneNote;
        if (c.perf.tonic >= 0)
            dn += (degreeOf (leadTonic, dn % 12) + 6) % 12 - 6;
        east.drone = drone * clamp01 (c.perf.drone);
        east.droneHz = midiToHz ((float) dn);
    }

    // Grace note: a quick flick to the next open note above, then down onto the note.
    if (graceDue)
    {
        graceDue = false;
        if (graceChance < grace)
        {
            graceSemis = upperNeighbour (lt, noteIndex, leadTonic);
            graceLeft = graceMs * 0.001f * (0.8f + 0.2f * (1.0f + ornamentRng.next()));
            if (live.on)
            {
                // Quicker when played harder or in a run, and never twice the same.
                graceLeft *= (1.2f - 0.4f * velocity) * (0.6f + 0.4f * clamp01 (live.gap / 0.35f)) * (1.0f + 0.12f * jitter (1));
                graceSemis *= 1.0f + 0.06f * jitter (2);
            }
            ornament = graceSemis;
        }
    }

    // Slurs swing below the new note just as the slide arrives, then rise
    // into it (enbai), further for wider leaps: the difference of a fast and
    // a slow decay, which starts at zero, dips and settles.
    if (slurDue)
    {
        slurDue = false;
        const float leap = std::min (7.0f, std::abs (targetPitch - slurFrom));
        slurFast = slurSlow = 2.0f * std::min (1.6f, slurDip * (0.6f + 0.1f * leap));
        if (live.on)
            slurFast = slurSlow = slurFast * (1.2f - 0.25f * velocity) * (1.0f + 0.08f * jitter (3));   // a gentle slur swings deeper
    }

    const int n = (int) std::lround (blockSeconds * (float) sr);
    float target = 0.0f;
    if (graceLeft > 0.0f)
    {
        graceLeft -= blockSeconds;
        target = graceSemis;
    }
    ornament += (target - ornament) * timeCoef (sr, 9.0f, n);
    if (std::abs (ornament) < 1.0e-4f) ornament = 0.0f;
    const float slideMs = std::max (5.0f, c.perf.glideMs * (1.0f + 3.0f * east.meend) * live.slideScale);
    slurFast *= 1.0f - timeCoef (sr, slideMs, n);
    slurSlow *= 1.0f - timeCoef (sr, 3.0f * slideMs + 120.0f, n);
    slurOffset = slurFast - slurSlow;
    if (std::abs (slurOffset) < 1.0e-4f && slurSlow < 1.0e-3f) slurOffset = slurFast = slurSlow = 0.0f;

    if (! live.on)
        halfSmooth += (halfHole - halfSmooth) * timeCoef (sr, 25.0f, n);
    if (tuneSnap || ! wasOn)
        tuneSmooth = tune;
    else
        tuneSmooth += (tune - tuneSmooth) * timeCoef (sr, slideMs, n);
    tuneSnap = false;

    east.on = true;
    east.weight = std::min (1.0f, total);
    east.halfHole = halfSmooth;
    east.tuneCents = tuneSmooth;
}

float WindVoice::jitter (uint32_t salt) const noexcept
{
    uint32_t h = (live.noteCount * 2654435761u) ^ ((uint32_t) note * 40503u) ^ (salt * 2246822519u);
    h ^= h >> 15; h *= 2246822519u;
    h ^= h >> 13; h *= 3266489917u;
    h ^= h >> 16;
    return (float) (int32_t) h * (1.0f / 2147483648.0f);
}

float WindVoice::pushNow (const ControlFrame& c) const noexcept
{
    // How hard this instrument is being blown for it: 0 softest, 1 full.
    return clamp01 ((pressure / std::max (0.05f, c.inst.breath) - 0.45f) / 0.5f);
}

void WindVoice::livingBlock (const ControlFrame& c, float veilTarget, float slurDip, float blockSeconds) noexcept
{
    live.on = true;
    const int n = (int) std::lround (blockSeconds * (float) sr);
    const float style = clamp01 (c.perf.tradition);

    if (graceDue)
    {
        // A tongued note: the fingers are already down.
        live.veilFrom = veilTarget;
        live.slideStart = targetPitch;
        if (envelope < 0.02f)
            halfSmooth = veilTarget;
        live.scoopScale = 1.0f + 0.14f * east.weight * jitter (5);
        // Air bursts harder when the attack is harder (end- and rim-blown flutes).
        chiffEnv *= 1.0f + east.pulsedAir * (0.7f * velocity - 0.45f);
    }

    if (slurDue)
    {
        const float interval = std::min (12.0f, std::abs (targetPitch - currentPitch));

        // Wider slides take a little longer, harder slurs are quicker. How much
        // this matters follows how much the instrument slides at all.
        const float shaped = clamp01 (2.0f * (east.meend + slurDip));
        const float scale = (0.75f + 0.0625f * interval) * (1.25f - 0.5f * velocity) * (1.0f + 0.06f * jitter (4));
        live.slideScale = lerp (1.0f, scale, shaped);

        // Meend: slow to leave, quicker through the middle, easing onto the note;
        // the wider the slide, the longer it lingers before leaving.
        live.slideStart = currentPitch;
        live.sliding = east.meend > 0.0f && interval > 0.05f;
        live.slideTime = 0.0f;
        live.slideLength = 0.0025f * std::max (5.0f, c.perf.glideMs * (1.0f + 3.0f * east.meend) * live.slideScale);
        live.slideCurve = 1.25f + 0.04f * interval;

        // A finger crossing between open and half-holed: the hole hisses and leaks on the way.
        const float crossing = std::abs (veilTarget - halfSmooth);
        live.veilFrom = halfSmooth;
        if (crossing > 0.01f)
            live.swellSource = std::min (1.0f, 1.2f * std::pow (crossing, 0.7f));
    }

    // The hole opens or closes with the slide itself: one gesture, not two.
    const float span = targetPitch - live.slideStart;
    const float done = std::abs (span) < 0.05f ? 1.0f : clamp01 ((currentPitch - live.slideStart) / span);
    float veil = lerp (live.veilFrom, veilTarget, done);

    // Bending down on an end-blown flute shades the edge (meri).
    veil += style * 0.4f * east.pulsedAir * clamp01 (-0.5f * c.pitchBend * c.perf.bendRange);
    halfSmooth += (std::min (1.0f, veil) - halfSmooth) * timeCoef (sr, 10.0f, n);

    const float slideMs = std::max (5.0f, c.perf.glideMs * (1.0f + 3.0f * east.meend) * live.slideScale);
    live.swellSource *= 1.0f - timeCoef (sr, std::min (220.0f, 45.0f + 0.35f * slideMs), n);
    live.swell += (live.swellSource - live.swell) * timeCoef (sr, 12.0f, n);
    if (live.swellSource < 1.0e-5f && live.swell < 1.0e-4f)
        live.swellSource = live.swell = 0.0f;

    // A half-covered hole holds its pitch loosely.
    live.wander += (8.0f * liveRng.next() - live.wander) * timeCoef (sr, 25.0f, n);
    liveLoss = 1.0f - 0.03f * halfSmooth - 0.04f * live.swell;
}

void WindVoice::updateRadiation (const ControlFrame& c) noexcept
{
    for (size_t k = 0; k < 2; ++k)
    {
        const Radiation* r = c.perf.measured ? c.radiation[k] : nullptr;
        if (r == radNow[k])
            continue;
        radNow[k] = r;
        if (r == nullptr)
            continue;
        evenEnv[k] = evenX[k] = evenY[k] = 0.0f;
        radBreath[k] = r->breathDb > -100.0f ? std::pow (10.0f, r->breathDb / 20.0f) : 0.0f;
        auto& f = radFilter[k];
        f[0].setHighPass (sr, r->hpHz, r->hpQ);
        f[1].setHighPass (sr, r->hpHz, r->hpQ);
        for (size_t i = 0; i < 3; ++i)
            f[2 + i].setPeak (sr, r->peakHz[i], r->peakQ[i], r->peakDb[i]);
        f[5].setLowPass (sr, r->lpHz, r->lpQ);
        evenHP[k].reset();
        darkA[k] = darkB[k] = 0.0f;
        darkPole[k] = -1.0f;   // jump to the new instrument's
        for (auto& b : f)
            b.reset();
        radPitch = -1000.0f;   // work out the loudness again, and jump straight to it
    }

    // Keep each note's loudness: the filter's effect on a typical model tone at
    // this pitch (harmonic k at 1/k^2, about the model's own falling spectrum).
    if ((radNow[0] != nullptr || radNow[1] != nullptr) && std::abs (currentPitch - radPitch) > 0.05f)
    {
        const bool snap = radPitch < -100.0f;
        radPitch = currentPitch;
        const double f0 = (double) midiToHz (currentPitch);
        for (size_t k = 0; k < 2; ++k)
        {
            if (radNow[k] == nullptr)
                continue;
            if (radNow[k]->evenHigh > 0.0f)
                evenHP[k].setHighPass (sr, std::max (800.0, 1.8 * f0), 0.6);   // above the tone holes' cutoff, and above the fundamental
            double plain = 0.0, through = 0.0;
            for (int h = 1; h <= 24 && h * f0 < 0.45 * sr; ++h)
            {
                const double a2 = 1.0 / ((double) h * h * h * h);
                double g = 1.0;
                for (const auto& b : radFilter[k])
                    g *= b.powerAt (sr, h * f0);
                plain += a2;
                through += a2 * g;
            }
            const auto& r = *radNow[k];
            const float pos = std::clamp ((currentPitch - r.trimLow) / 6.0f, 0.0f, 7.0f);
            const int i = std::min (6, (int) pos);
            const float trim = r.trimDb[(size_t) i] + (pos - (float) i) * (r.trimDb[(size_t) i + 1] - r.trimDb[(size_t) i]);
            radGainTarget[k] = (float) std::sqrt (plain / std::max (1.0e-12, through)) * std::pow (10.0f, trim / 20.0f);
            if (snap)
                radGain[k] = radGainTarget[k];
        }
    }
}

void WindVoice::alignSlots (const ControlFrame& c) noexcept
{
    // Each instrument's filter also shifts the fundamental in time, a low note's by up
    // to half a period. Blended in a morph, A's and B's could then cancel. The one that
    // is ahead passes two all-pass filters that hold it back by the difference, as far
    // as that helps the whole tone and not just its fundamental.
    const auto refitted = [this] (size_t k) { return radNow[k] != nullptr && (radNow[k]->darkHz > 0.0f || radNow[k]->openBore > 0.0f); };
    const float blend = c.perf.openPipe && (refitted (0) || refitted (1))
                            ? smoothStep (clamp01 (20.0f * std::min (c.slotWeight[0], c.slotWeight[1]))) : 0.0f;
    if (! (blend > 0.0f))
    {
        for (auto& t : slotTurn)
            t.on = t.wanted = false;
        alignPitch = -1000.0f;
        return;
    }

    const double w = 2.0 * (double) pi * (double) currentFreq / sr;
    const auto phase = [this] (size_t k, double at)
    {
        double sum = 0.0;
        if (radNow[k] == nullptr)
            return sum;
        const double cw = std::cos (at), sw = std::sin (at);
        for (size_t i = 0; i < radFilter[k].size(); ++i)
        {
            double t = radFilter[k][i].phaseAt (cw, sw);
            if (i < 2 && t < -0.1) t += 2.0 * (double) pi;   // a high-pass only leads
            sum += t;
        }
        if (radNow[k]->darkHz > 0.0f && darkPole[k] > 0.0f)
            sum -= 2.0 * std::atan2 ((double) darkPole[k] * sw, 1.0 - (double) darkPole[k] * cw);
        return sum;
    };
    const float apart = (float) std::clamp (phase (0, w) - phase (1, w), -5.8, 5.8);   // how far A is ahead of B, radians
    const auto poleFor = [this] (float lag)
    {
        const float g = std::tan (0.25f * lag) / std::tan (pi * currentFreq / (float) sr);
        return (1.0f - g) / (1.0f + g);
    };

    if (std::abs (currentPitch - alignPitch) > 0.5f)
    {
        const bool snap = alignPitch < -100.0f;
        alignPitch = currentPitch;
        // What A and B share, harmonic by harmonic (1/k^2, as for the loudness), as they are and held back.
        const double a = std::abs (apart) > 0.002f ? (double) poleFor (std::abs (apart)) : 1.0;
        double as = 0.0, held = 0.0, all = 1.0e-12;
        for (int h = 1; h <= 10 && h * w < 0.9 * (double) pi; ++h)
        {
            double gain = 1.0 / ((double) h * h * h * h);
            for (size_t k = 0; k < 2; ++k)
                if (radNow[k] != nullptr)
                {
                    double g = 1.0;
                    for (const auto& f : radFilter[k])
                        g *= f.powerAt (sr, h * w * sr / (2.0 * (double) pi));
                    gain *= std::sqrt (g);
                }
            const double d = phase (0, h * w) - phase (1, h * w);
            const double back = std::abs (apart) > 0.002f ? 4.0 * std::atan ((1.0 - a) / (1.0 + a) * std::tan (0.5 * h * w)) : 0.0;
            as += gain * std::cos (d);
            held += gain * std::cos (d - (apart > 0.0f ? back : -back));
            all += gain;
        }
        alignWorthTo = smoothStep (clamp01 ((float) ((held - as) / all) * 5.0f));
        if (snap)
            alignWorth = alignWorthTo;
    }
    alignWorth += 0.03f * (alignWorthTo - alignWorth);

    const float ahead = blend * alignWorth * apart;
    for (size_t k = 0; k < 2; ++k)
    {
        auto& t = slotTurn[k];
        const float lag = k == 0 ? ahead : -ahead;
        t.wanted = lag > 0.002f;
        if (t.wanted)
            t.a = poleFor (lag);
        else
            t.on = false;
    }
}

void WindVoice::render (float* out, int numSamples, const ControlFrame& c,
                        std::array<std::array<float, 128>, numWaveguides>& tuning) noexcept
{
    enhanced = c.perf.enhanced;
    if (! active)
        return;

    updateRadiation (c);
    const bool radiating = radNow[0] != nullptr || radNow[1] != nullptr;
    const auto& p = c.inst;
    const float blockSeconds = (float) numSamples / (float) sr;

    // Breath: the instrument's Breath shaped by the player's dynamics.
    float dyn = 1.0f;
    if (c.perf.breathSource == BreathSource::velocity)
        dyn = 1.0f - c.perf.velocitySens * (1.0f - velocity);
    else
        dyn = 0.15f + 0.85f * c.controller;
    breathTarget = clamp01 (p.breath * dyn);
    if (enhanced)
    {
        // A human breath is never perfectly steady.
        wobTimer -= blockSeconds;
        if (wobTimer <= 0.0f)
        {
            wobTarget = noise.next();
            wobTimer = 0.08f + 0.15f * std::abs (noise.next());
        }
        breathWob += (wobTarget - breathWob) * timeCoef (sr, 70.0f, numSamples);
        // Natural variation never tips a jet into overblowing by itself.
        const float base = breathTarget;
        breathTarget = clamp01 (base * noteBreath * (1.0f + 0.035f * breathWob));
        if (base < 0.9f)
            breathTarget = std::min (breathTarget, 0.9f);
    }

    // The Play page's breath: a third of it reaches the bore, so no note cracks, and the
    // rest is added to the loudness and brightness below.
    const float lean = c.perf.breathLean < 0.0f ? c.perf.breathLean : 0.3f * c.perf.breathLean;
    if (lean != 0.0f)
    {
        const float before = breathTarget;
        breathTarget = clamp01 (breathTarget * std::exp (0.35f * lean));
        if (c.open > 0.0f && before <= 0.9f)
            breathTarget = std::min (breathTarget, 0.9f);   // an open pipe would jump to its octave
    }

    easternBlock (c, blockSeconds);

    // Pitch (control rate): glide, scoop, delayed vibrato and slow drift.
    float vib = 0.0f;
    // Sound 1.10: a fitted instrument's vibrato pulses the breath its own way (below),
    // after the bore, so it can't make the note crack.
    float ownPulse = 0.0f;
    for (size_t k = 0; k < 2; ++k)
        if (radNow[k] != nullptr && radNow[k]->darkHz > 0.0f)
            ownPulse += c.slotWeight[k];
    const float pulse = ownPulse > 0.0f ? 0.15f * (1.0f - clamp01 (ownPulse)) : 0.15f;
    {
        float glideMs = east.on ? c.perf.glideMs * (1.0f + 3.0f * east.meend) : c.perf.glideMs;
        if (live.on)
            glideMs *= live.slideScale;
        if (live.on && live.sliding)
        {
            live.slideTime += blockSeconds;
            const float at = clamp01 (live.slideTime / live.slideLength);
            const float left = 1.0f - std::pow (at, live.slideCurve);
            currentPitch = targetPitch + (live.slideStart - targetPitch) * left * left * left;
            live.sliding = at < 1.0f;
        }
        else
            currentPitch += (targetPitch - currentPitch) * timeCoef (sr, std::max (5.0f, glideMs), numSamples);

        scoopDecay *= 1.0f - timeCoef (sr, 40.0f + 260.0f * p.scoop, numSamples);
        float scoop = -1.2f * p.scoop * scoopDecay;
        if (live.on)
            scoop *= live.scoopScale;

        timeSinceOn += blockSeconds;
        float vibFade = clamp01 ((timeSinceOn - 0.15f) / 0.45f);
        float vibRate = p.vibRate;
        if (east.on)
        {
            // Yuri: the vibrato starts slow and shallow, then quickens.
            vibFade = clamp01 ((timeSinceOn - 0.15f) / (0.45f + 1.2f * east.yuri));
            vibRate *= 1.0f + east.yuri * (-0.5f + 0.75f * clamp01 ((timeSinceOn - 0.15f) / 1.8f));
        }
        float vibDepth = p.vibDepth;
        if (live.on)
        {
            // Yuri runs on its own clock, faster the harder the note is blown or
            // the key pressed: it starts sooner, quickens sooner and swings wider.
            const float push = pushNow (c), y = std::min (1.0f, 1.5f * east.yuri);
            live.bloom += blockSeconds * lerp (1.0f, lerp (0.55f, 1.5f, push) * (1.0f + 0.6f * c.aftertouch), y);
            const float fade = clamp01 ((live.bloom - 0.15f - 0.15f * y) / (0.45f + 1.2f * east.yuri));
            live.vibFade += (fade * fade * (3.0f - 2.0f * fade) - live.vibFade) * timeCoef (sr, 50.0f, numSamples);
            vibFade = lerp (vibFade, live.vibFade, east.weight);
            vibRate = p.vibRate * (1.0f + east.yuri * (-0.5f + 0.75f * clamp01 ((live.bloom - 0.15f) / 1.8f)));
            vibDepth *= 1.0f + y * (0.7f * (push - 0.6f) + 0.5f * c.aftertouch);
        }
        vibPhase += 2.0f * pi * vibRate * blockSeconds;
        if (vibPhase > 2.0f * pi) vibPhase -= 2.0f * pi;
        vib = std::sin (vibPhase) * vibFade * vibDepth;

        driftTimer -= blockSeconds;
        if (driftTimer <= 0.0f)
        {
            driftTarget = noise.next() * 0.04f;   // up to 4 cents
            driftTimer = 0.3f + 0.5f * std::abs (noise.next());
        }
        drift += (driftTarget - drift) * timeCoef (sr, 250.0f, numSamples);

        float extra = 0.0f;
        if (enhanced)
        {
            // Blowing harder sharpens the pitch (most on jets), and a note
            // settles from a slight overshoot.
            onsetCents *= 1.0f - timeCoef (sr, 120.0f, numSamples);
            float coupling = 22.0f * c.weights[0] + 8.0f * c.weights[1] + 12.0f * c.weights[2];
            float onset = onsetCents;
            if (east.on)
            {
                // A free reed sets its own pitch: breath hardly bends it.
                coupling *= 1.0f - 0.85f * east.freeReed;
                onset *= 1.0f - 0.7f * east.freeReed;
            }
            extra = (onset + coupling * (pressure - 0.6f)) * 0.01f;
            if (live.on)
            {
                // The breath's pull on the pitch: more on a beating reed and on a
                // half-holed note, never more than about 9 cents, hardly any on a free reed.
                const float loose = 1.0f - 0.95f * east.freeReed;
                const float pull = (24.0f * c.weights[0] + 13.0f * c.weights[1] * (1.0f - 0.91f * east.freeReed) + 12.0f * c.weights[2])
                                 * (1.0f + 0.6f * halfSmooth * loose) * (pressure - 0.6f);
                const float bounded = 9.0f * std::tanh (pull / 9.0f);
                const float unsteady = std::clamp (live.wander, -2.0f, 2.0f) * (2.0f * halfSmooth + 6.0f * live.swell) * loose;
                extra = lerp (extra, (onset + bounded) * 0.01f, east.weight) + 0.01f * unsteady;
            }
        }
        if (! east.on)
        {
            const float pitch = currentPitch + c.pitchBend * c.perf.bendRange + scoop + vib * 0.45f + drift + extra;
            currentFreq = std::clamp (midiToHz (pitch), 16.0f, (float) (sr * 0.2));
            breathTarget = clamp01 (breathTarget * (1.0f + pulse * vib));   // the breath pulses with the vibrato
        }
        else
        {
            // Some of the vibrato is made with the breath, not the pitch; grace
            // notes, slurs and traditional intonation move the pitch.
            const float pitch = currentPitch + c.pitchBend * c.perf.bendRange + scoop + vib * 0.45f * (1.0f - 0.75f * east.breathVib)
                              + drift * (1.0f - 0.6f * east.freeReed) + extra + ornament + slurOffset + 0.01f * east.tuneCents;
            currentFreq = std::clamp (midiToHz (pitch), 16.0f, (float) (sr * 0.2));
            breathTarget = clamp01 (breathTarget * (1.0f + pulse * (1.0f + 2.0f * east.breathVib) * vib));
        }
    }

    // How far the pitch is being moved on purpose (slides, grace notes, enbai,
    // scoops), so the intonation doesn't undo it.
    if (live.on)
    {
        const float moving = currentPitch + ornament + slurOffset - 1.2f * p.scoop * scoopDecay;
        const float rate = std::abs (moving - live.lastPitch) / std::max (1.0e-5f, blockSeconds);   // semitones per second
        live.lastPitch = moving;
        const float trust = std::max (0.08f, 1.0f / (1.0f + 0.1f * rate * rate));
        for (auto& t : intonation)
            t.setTrust (fresh ? 1.0f : trust);
    }
    else
        for (auto& t : intonation)
            t.setTrust (1.0f);

    // An open pipe only speaks when something sets its air moving. The tongue does, but a
    // held note that morphs into one, or a breath controller rising from nothing, has no tongue.
    const bool alone = wake <= 0.0f;   // sounding by itself until now
    wake = 0.0f;
    if (modelWeight[openModel] > 0.0f && gate && tongueLeft <= 0.0f && overblow <= 0.0f)
    {
        const float reached = intonation[openModel].getLevel() / (openTone * (0.95f + 0.35f * pressure) * std::max (0.02f, envelope));
        // Only when it has fallen well under its level (a settled note sits at 0.7 to 1), or it would fight a tone that is there.
        const float wanted = clamp01 (4.0f * (0.45f - reached));
        if (wanted > 0.0f)
        {
            if (alone)
            {
                const double since = intonation[openModel].getTimeSinceCrossing();   // in step with what still sounds
                wakePhase = since >= 0.0 ? 2.0f * pi * (float) std::fmod (since * currentFreq / sr, 1.0) : 0.0f;
            }
            wake = wanted;
            intonation[openModel].setTrust (0.0f);
        }
    }

    if (c.open > 0.0f && overblow > 0.02f)
        intonation[openModel].setTrust (0.0f);   // jumping to the octave: the note's own pitch isn't there to be measured

    poised = c.perf.poised;
    const int noteIndex = std::clamp ((int) std::lround (targetPitch), 0, 127);
    if (poised && tongueDue && envelope < 0.02f)
    {
        settling = true;
        for (size_t m = 0; m < (size_t) numModels; ++m)
            tuneIn[m] = std::abs (tuning[m][(size_t) noteIndex]) > 5.0f ? 0.0f : 1.0f;   // nothing learned yet: nothing to hold back
    }
    if (poised && fresh && envelope > 0.001f && changing < 0.5f)
    {
        oldJetBore = jetBoreLen;
        oldJet = jetLen;
        oldReed = reedLen;
        oldLip = lipBoreLen;
        oldOpen = openLen;
        oldOpenJet = openJetLen;
        changing = 1.0f;
        changeStep = 1.0f / (0.008f * (float) sr);
    }

    easeTuningIn (c, blockSeconds);
    startTongue (c);

    // A new note starts from what this pitch needed last time.
    if (fresh)
    {
        for (size_t m = 0; m < (size_t) numModels; ++m)
        {
            if (envelope > 0.02f) intonation[m].setCents (tuning[m][(size_t) noteIndex]);
            else                  intonation[m].reset (tuning[m][(size_t) noteIndex]);
        }
        fresh = false;
    }

    if (live.on && (halfSmooth > 1.0e-4f || live.swell > 0.0f))
    {
        // The half-covered hole: a leakier, darker bore and more turbulence, all
        // moving with the finger. Blowing harder clears the note a little.
        ControlFrame veiled = c;
        const float clear = std::clamp (1.0f - 0.5f * (pressure / std::max (0.05f, p.breath) - 0.88f), 0.9f, 1.25f);
        const float h = halfSmooth * clear, s = live.swell;
        veiled.inst.brightness = std::max (0.0f, p.brightness - 0.22f * h - 0.10f * s);
        veiled.inst.damping = std::min (1.0f, p.damping + 0.25f * h + 0.35f * s);
        veiled.inst.noise = std::min (1.0f, p.noise + 0.3f * h + 0.55f * s);
        veiled.inst.level = p.level - 2.5f * h - 1.0f * s;
        updateCoefficients (veiled);
    }
    else if (! live.on && east.on && east.halfHole > 1.0e-4f)
    {
        // A half-holed or cross-fingered note.
        ControlFrame veiled = c;
        const float h = east.halfHole;
        veiled.inst.brightness = std::max (0.0f, c.inst.brightness - 0.22f * h);
        veiled.inst.damping = std::min (1.0f, c.inst.damping + 0.25f * h);
        veiled.inst.noise = std::min (1.0f, c.inst.noise + 0.3f * h);
        veiled.inst.level = c.inst.level - 2.5f * h;
        updateCoefficients (veiled);
    }
    else
        updateCoefficients (c);
    for (auto& t : intonation)
        t.setTarget (currentFreq);
    if (poised)
        // In a morph, alignPhases nudges the quieter bore into step with the louder one.
        // The tuning must aim at the nudged pitch: it used to take the nudge for an error
        // and cancel it, so the two could stay stuck out of step and thin the sound.
        for (size_t m = 0; m < (size_t) numModels; ++m)
            if (phaseTrim[m] != 0.0f)
                intonation[m].setTarget (currentFreq * std::exp2 (phaseTrim[m] / 1200.0f));

    // The hiss of a half-covered hole sits lower than that of an open one.
    {
        const float openHz = lerp (5200.0f, openHissHz, c.open);
        const float wanted = live.on ? openHz * std::exp2 (-0.8f * halfSmooth - 0.3f * live.swell) : 5200.0f;
        if (std::abs (wanted - airHz) > 10.0f || (wanted >= 5200.0f && airHz < 5200.0f) || (c.open > 0.0f && wanted != airHz))
        {
            airHz = wanted;
            airBP.setBandPass (sr, wanted, 0.55);
        }
    }

    // Reference recordings: how much of each slot's recording is in the mix.
    chooseSamples (c);
    std::array<float, 2> mixNow = c.refMix;
    if (c.refTransient[0] || c.refTransient[1])
    {
        // The model keeps the attack, slurs and slides; the recording fills the held note.
        live.heldFor += blockSeconds;
        const float away = std::abs (currentPitch - targetPitch) + std::abs (ornament) + std::abs (slurOffset);
        const bool held = away < 0.12f && live.heldFor > 0.07f;
        live.steady += ((held ? 1.0f : 0.0f) - live.steady) * timeCoef (sr, held ? 140.0f : 8.0f, numSamples);
        for (size_t k = 0; k < 2; ++k)
            if (const float m = c.refMix[k]; c.refTransient[k] && m > 0.0f)
                mixNow[k] = lerp (0.15f * m, 1.0f - std::pow (1.0f - m, 1.5f), live.steady);
    }
    std::array<float, 2> refW {}, refRatio {};
    float refTotal = 0.0f;
    for (size_t k = 0; k < 2; ++k)
        if (ref[k].sample != nullptr && c.refMix[k] > 0.0f)
        {
            const float w = c.slotWeight[k] * mixNow[k];
            refW[k] = w;
            refTotal += w;
            refRatio[k] = (float) ((double) currentFreq / (double) midiToHz (ref[k].sample->rootNote) * ref[k].sample->sampleRate / sr
                                   * (double) std::exp2 (refTrim[k] / 1200.0f));
            refPhase[k].setTarget (currentFreq);
        }
    const bool refActive = refTotal > 1.0e-4f || refEnv > 1.0e-4f;
    // The recording is phase-locked to the model, so a plain crossfade keeps
    // the level; a little of the equal-power law covers the parts that don't line up.
    const float M = std::min (1.0f, refTotal);
    const float modelGainTarget = refTotal > 1.0e-4f ? lerp (1.0f - M, std::cos (M * 0.5f * pi), 0.4f) : 1.0f;
    const float refScale = refTotal > 1.0e-4f ? lerp (M, std::sin (M * 0.5f * pi), 0.4f) / refTotal : 0.0f;
    const float refDyn = clamp01 (dyn);
    const float dipDecay = 1.0f - timeCoef (sr, 35.0f);

    const float chiffCoef = 1.0f - timeCoef (sr, 18.0f + 30.0f * chiffAmt);
    const float wJet = modelWeight[jetModel] * jetNorm, wReed = modelWeight[reedModel] * reedNorm,
                wLip = modelWeight[lipModel] * lipNorm, wOpen = modelWeight[openModel] * openNorm;
    float peak = 0.0f;
    const float followCoef = timeCoef (sr, 8.0f);
    const float droneInc = (float) (east.droneHz / sr);
    // The membrane speaks best in the middle register, less at either end.
    const float fromMiddle = (currentPitch - 79.0f) / 9.0f;
    const float membraneReg = 0.6f + 0.4f * std::exp (-0.5f * fromMiddle * fromMiddle);
    const float skinReg = std::exp (-skinTilt * std::clamp (currentPitch - 78.0f, -14.0f, 16.0f));
    const float airScale = openAirGain * (float) std::sqrt (sr / 48000.0), hissScale = lerp (1.0f, openHiss, c.open);   // as much air at any sample rate
    const float overblown = clamp01 ((breathTarget - 0.88f) / 0.10f);
    const float flowCoef = timeCoef (sr, 45.0f);
    if (radiating)
        alignSlots (c);

    const bool shaped = c.perf.dynamics;
    const float leanTo = shaped ? 1.0f : std::exp (1.2f * lean);
    if (envelope < 0.02f)
        leanGain = leanTo;
    const float airBeside = c.weights[0] / std::max (1.0e-6f, c.weights[0] + c.weights[1] + c.weights[2]);
    float gainTarget = 1.0f, highTarget = 1.0f;
    if (shaped)
    {
        float push = std::log (std::clamp (breathTarget / std::max (0.05f, p.breath * usualBreath * noteBreath), 0.1f, 1.5f));
        if (lean != 0.0f)
            push += 0.65f * lean;
        const float loose = 1.0f - 0.6f * east.freeReed;   // a free reed's loudness hardly follows the breath
        float loud = 0.0f, shine = 0.0f, total = 1.0e-6f;
        for (size_t m = 0; m < (size_t) numExciters; ++m)
        {
            loud += c.weights[m] * breathLoudness[m];
            shine += c.weights[m] * breathShine[m];
            total += c.weights[m];
        }
        gainTarget = std::exp (push * loose * loud / total);
        highTarget = std::exp (push * loose * shine / total);
        breathPole = lowpassPole (sr, 3.0 * (double) currentFreq);
        if (envelope < 0.02f) { breathGain = gainTarget; highGain = highTarget; }

        const float opening = lerp (0.25f, 1.6f, c.weights[2] / total);   // brass most
        if (envelope < 0.02f)
            opened = 0.0f;
        opened += (envelope - opened) * timeCoef (sr, 40.0f, numSamples);
        for (size_t k = 0; k < 2; ++k)
        {
            if (radNow[k] == nullptr || radNow[k]->darkHz <= 0.0f)
                continue;
            const auto& r = *radNow[k];
            // At most what the recordings' widest vibrato does to the breath, however deep it's set.
            const float swing = 0.3f * std::tanh (r.vibBreath * vib / 0.3f);
            const float blown = push + swing;
            const double corner = std::clamp ((double) r.darkHz * std::pow ((double) currentFreq / 440.0, (double) r.darkTrack)
                                                  * std::exp ((double) (r.darkBreath * loose * blown)),
                                              std::max (60.0, 0.35 * (double) currentFreq), std::min (20000.0, 0.45 * sr));   // lower would only turn the whole note down
            // A note starts dark and opens as the breath fills it, the way a brass note does. A high note has
            // little above its fundamental to hold back, so it opens nearly at once.
            const double reach = std::clamp (std::log2 (corner / std::max (20.0, (double) currentFreq)) / 3.0 - 0.25, 0.0, 1.0);
            darkPoleTo[k] = lowpassPole (sr, std::max (60.0, corner * std::pow (std::clamp ((double) opened, 0.2, 1.0), reach * (double) opening)));
            // Keep the settled note's fundamental at its level, so only the tone darkens, then add the loudness.
            const float a = lowpassPole (sr, corner), w = 2.0f * pi * currentFreq / (float) sr;
            const float held = (1.0f + a * a - 2.0f * a * std::cos (w)) / ((1.0f - a) * (1.0f - a));   // 1 / |H(f0)| of both poles
            darkGainTo[k] = held * std::exp (loose * loud / total * ((r.loudScale - 1.0f) * push + r.loudScale * swing));
            if (envelope < 0.02f || darkPole[k] < 0.0f) { darkPole[k] = darkPoleTo[k]; darkGain[k] = darkGainTo[k]; }
        }
    }

    // How fast the measured radiation's gain follows a new note. It can be over 30 dB
    // more on a low note, so in sound 1.8 it falls at once for a higher note and
    // rises no faster than a lower one fills the tube.
    float gainFall = 0.002f, gainRise = 0.002f;
    if (poised)
    {
        gainFall = timeCoef (sr, 0.5f);
        gainRise = timeCoef (sr, 40.0f);
        ceiling = { jetCeiling * (0.95f + 0.35f * pressure),
                    lerp (coneCeiling, cylinderCeiling, clamp01 (p.bore)) * (0.42f + 0.38f * pressure),
                    lipCeiling * (0.60f + 0.50f * pressure),
                    openCeiling * (0.95f + 0.35f * pressure) };
        peakDecay = 1.0f - timeCoef (sr, 1500.0f / currentFreq);   // over a period and a half
    }

    for (int i = 0; i < numSamples; ++i)
    {
        envelope += ((gate ? 1.0f : 0.0f) - envelope) * (gate ? attackCoef : releaseCoef);
        pressure += (breathTarget - pressure) * pressureCoef;
        fadeGain += ((gate ? 1.0f : 0.0f) - fadeGain) * (gate ? 0.01f : fadeCoef);
        chiffEnv *= chiffCoef;
        if (changing > 0.0f)
            changing = std::max (0.0f, changing - changeStep);

        const float n = noise.next();
        float blow = envelope * (1.0f + n * (0.35f * noiseAmt + 0.9f * chiffAmt * chiffEnv));
        if (poised && tongueLeft > 0.0f)
            blow = envelope * (1.0f + n * (0.35f * noiseAmt + 0.9f * chiffAmt * chiffEnv) * (1.0f - calm * tongueLeft * tongueAmt));
        float blowOpen = 0.0f;
        if (wOpen > 0.0f)
        {
            const float rough = airScale * openAir.process (n) * (0.35f * noiseAmt + 0.9f * chiffAmt * chiffEnv);
            blowOpen = envelope * std::max (0.0f, 1.0f + rough * (1.0f - calm * tongueLeft * tongueAmt));
        }
        if (enhanced)
        {
            dip *= dipDecay;
            blow *= 1.0f - 0.35f * dip;
            blowOpen *= 1.0f - 0.35f * dip;
        }

        if (tongueLeft > 0.0f)
        {
            if (envelope > tongueHold || ! gate)
                tongueLeft = std::max (0.0f, tongueLeft - tongueStep);
            if (poised)
            {
                const float reach = tongueAmt * tongueEase * smoothStep (tongueLeft) * smoothStep (clamp01 ((envelope - rampFrom) * rampScale));
                tongue = reach * std::sin (tonguePhase);
                if (wLip > 0.0f)
                    lipMove = reach * std::sin (tonguePhase + lipLead);
                blow *= std::max (0.0f, 1.0f + tongueBreath * tongue);
                blowOpen *= std::max (0.0f, 1.0f + tongueBreath * tongue);
            }
            else
            {
                tongue = tongueAmt * tongueEase * tongueLeft * tongueLeft * (3.0f - 2.0f * tongueLeft) * std::sin (tonguePhase);
                blow *= 1.0f + tongueBreath * tongue;
            }
            tonguePhase += tongueInc;
            if (tonguePhase > 2.0f * pi) tonguePhase -= 2.0f * pi;
        }

        float y = 0.0f;
        if (wJet > 0.0f)  { const float s = tickJet  (blow * (0.95f + 0.35f * pressure));  intonation[jetModel].process (s);  y += wJet * holdLevel (jetModel, s); }
        if (wReed > 0.0f) { const float s = tickReed (blow * (0.42f + 0.38f * pressure)); intonation[reedModel].process (s); y += wReed * holdLevel (reedModel, s); }
        if (wLip > 0.0f)  { const float s = tickLips (blow * (0.60f + 0.50f * pressure));  intonation[lipModel].process (s);  y += wLip * holdLevel (lipModel, s); }
        if (wOpen > 0.0f) { const float s = tickOpen (blowOpen * (0.95f + 0.35f * pressure));  intonation[openModel].process (s);  y += wOpen * holdLevel (openModel, s); }

        if (shaped)
        {
            // How hard the player blows, as loudness and brightness: the waveguides
            // settle at nearly the same swing whatever the breath, the jet most.
            breathLow = (1.0f - breathPole) * y + breathPole * breathLow;
            breathGain += (gainTarget - breathGain) * pressureCoef;
            highGain += (highTarget - highGain) * pressureCoef;
            y = breathGain * (breathLow + highGain * (y - breathLow));
        }

        float airPulse = 1.0f, membrane = 0.0f;
        if (live.on)
        {
            // How suddenly the breath arrives: the lead of the breath over its own slow average.
            const float flow = envelope * pressure;
            live.flowSlow += (flow - live.flowSlow) * flowCoef;
            live.burst = clamp01 (4.0f * (flow - live.flowSlow));

            // A fast attack is loose, loud air; as the note settles, the air
            // falls into step with the jet's swing.
            airFollow += (std::abs (y) - airFollow) * followCoef;
            const float phase = clamp01 (0.5f + 0.25f * y / (airFollow + 1.0e-6f));
            const float depth = east.pulsedAir * (1.0f - 0.8f * live.burst);
            airPulse = (1.0f - depth + depth * 2.0f * phase) * (1.0f + 2.5f * east.pulsedAir * live.burst);
        }
        else if (east.on)
        {
            // Air that rushes past the edge with each swing of the jet.
            airFollow += (std::abs (y) - airFollow) * followCoef;
            const float phase = clamp01 (0.5f + 0.25f * y / (airFollow + 1.0e-6f));
            airPulse = 1.0f - east.pulsedAir + east.pulsedAir * 2.0f * phase;
        }

        // Membrane buzz: the high part of the tone drives a saturating
        // membrane whose rattle is heard in a bright band.
        if (buzzAmt > 0.001f)
        {
            const float h = buzzHP.process (y);
            if (live.on)
            {
                // The dimo is a sound source of its own: silent under soft breath,
                // blooming as the tone fills, irregular when struck or overblown.
                // Other instruments' buzz (a suona's rasp) stays in the bore.
                const float dimo = std::min (1.0f, east.dimo);
                y += (1.0f - dimo) * buzzAmt * 0.55f * buzzBP.process (std::tanh (h * 14.0f));
                if (dimo > 0.0f && dimoSkin.on)
                {
                    // Already part of the pipe; it blooms with the breath.
                    const float bloom = smoothStep (clamp01 ((envelope * pressure - 0.15f) / 0.55f));
                    membrane = dimo * buzzAmt * skinLevel * skinReg * wOpen * breathGain * (0.3f + 0.7f * bloom) * membraneBP.process (dimoSound);
                }
                else if (dimo > 0.0f)
                {
                    const float x = clamp01 ((envelope * pressure - 0.32f) / 0.40f), open = x * x * (3.0f - 2.0f * x);
                    const float chaos = clamp01 (0.8f * live.burst + overblown) * open;
                    if (live.lastHigh < 0.0f && h >= 0.0f)
                        live.mapX = std::clamp (3.86f * live.mapX * (1.0f - live.mapX), 0.05f, 0.97f);   // a new strength each swing
                    live.lastHigh = h;
                    live.mapSmooth += (live.mapX - live.mapSmooth) * 0.05f;
                    const float uneven = 1.0f + 1.1f * chaos * (live.mapSmooth - 0.5f);
                    const float strike = std::tanh (h * 14.0f * (0.5f + 1.1f * open) * uneven);
                    membrane = dimo * buzzAmt * membraneLevel * membraneReg * (0.05f + 0.95f * open) * uneven * membraneBP.process (strike);
                }
            }
            else if (! east.on)
                y += buzzAmt * 0.55f * buzzBP.process (std::tanh (h * 14.0f));
            else
            {
                // The dimo is barely touched when played softly and rattles when pushed.
                const float push = 1.0f + east.dimo * (1.6f * pressure - 0.6f);
                y += buzzAmt * 0.55f * (1.0f + east.dimo * (pressure - 0.45f)) * buzzBP.process (std::tanh (h * 14.0f * push));
            }
        }

        if (east.drone > 0.0f)
        {
            // A free-reed drone pipe: a steady tone rich in harmonics.
            dronePhase += droneInc;
            if (dronePhase >= 1.0f) dronePhase -= 1.0f;
            const float th = 2.0f * pi * dronePhase, s1 = std::sin (th), c1 = std::cos (th);
            float sk = s1, ck = c1, sum = 0.0f;
            static constexpr float amp[] = { 1.0f, 0.55f, 0.42f, 0.28f, 0.18f, 0.11f };
            for (float a : amp)
            {
                sum += a * sk;
                const float sn = sk * c1 + ck * s1;
                ck = ck * c1 - sk * s1;
                sk = sn;
            }
            droneEnv += (envelope - droneEnv) * 0.002f;
            y += east.drone * 0.06f * droneEnv * (0.7f + 0.3f * pressure) * sum;
        }

        y = body.process (y);
        if (enhanced)
            y = formLip.process (formReed2.process (formReed1.process (formJet.process (y))));
        if (east.on)
            y = formEast2.process (formEast1.process (y));

        // Air heard directly, mostly from jets.
        const float air = airBP.process (n);
        float hissNow = airAmt * 0.09f * (envelope * pressure + 0.6f * chiffEnv * chiffAmt) * air * airPulse;
        if (c.open > 0.0f)
            hissNow *= hissScale;
        y += hissNow;
        const float hissOut = ownPulse > 0.0f ? airBeside * airLP.process (hissNow) : 0.0f;

        y = outDC.process (outLP.process (y));

        // Wind Morph 5: the sound as it leaves the real instrument, A's and B's blended.
        if (radiating)
        {
            float s = 0.0f;
            for (size_t k = 0; k < 2; ++k)
            {
                float yk = y;
                if (radNow[k] != nullptr)
                {
                    const float even = radNow[k]->even;
                    const float evenHigh = radNow[k]->evenHigh;
                    if (even > 0.0f || radBreath[k] > 0.0f || evenHigh > 0.0f)
                    {
                        // Scaled to the tone's own level, so soft and loud notes keep the same balance.
                        evenEnv[k] += (std::abs (yk) - evenEnv[k]) * 0.002f;
                        const float a = evenEnv[k] * 1.5708f + 1.0e-5f;
                        float add = even * yk * yk / a;
                        if (evenHigh > 0.0f)
                            add += evenHigh * yk * evenHP[k].process (yk) / a;
                        if (radBreath[k] > 0.0f)
                        {
                            radSeed = radSeed * 1664525u + 1013904223u;
                            float hiss = a * radBreath[k] * (float) (int32_t) radSeed * 4.656613e-10f;
                            if (live.on)
                                hiss *= airPulse;
                            add += hiss;
                        }
                        const float dcFree = add - evenX[k] + 0.995f * evenY[k];
                        evenX[k] = add;
                        evenY[k] = dcFree;
                        yk += dcFree;
                    }
                    if (radNow[k]->darkHz > 0.0f)
                    {
                        // Only the tone darkens; the air a flute sends past the edge stays as it is.
                        darkPole[k] += (darkPoleTo[k] - darkPole[k]) * pressureCoef;
                        darkGain[k] += (darkGainTo[k] - darkGain[k]) * pressureCoef;
                        const float d = darkPole[k];
                        darkA[k] = (1.0f - d) * (yk - hissOut) + d * darkA[k];
                        darkB[k] = (1.0f - d) * darkA[k] + d * darkB[k];
                        yk = darkGain[k] * darkB[k] + hissOut;
                    }
                    for (auto& f : radFilter[k])
                        yk = f.process (yk);
                    radGain[k] += (radGainTarget[k] - radGain[k]) * (radGainTarget[k] < radGain[k] ? gainFall : gainRise);
                    yk *= radGain[k];
                    const bool open = radNow[k]->openBore > 0.0f, fitted = radNow[k]->darkHz > 0.0f;
                    if (fitted || (live.on && (radNow[k]->voiced || open)))
                    {
                        // At most 3 dB louder than the model (4.5 for one fitted at every loudness, 6 for an open pipe), whatever the knobs make it play.
                        live.powerIn[k]  += (y * y - live.powerIn[k]) * 0.0005f;
                        live.powerOut[k] += (yk * yk - live.powerOut[k]) * 0.0005f;
                        const float allowed = (fitted ? 2.8f : radNow[k]->voiced ? 2.0f : 4.0f) * live.powerIn[k] + 1.0e-7f;
                        if (live.powerOut[k] > allowed)
                            yk *= std::sqrt (allowed / live.powerOut[k]);
                    }
                }
                if (auto& t = slotTurn[k]; t.wanted)
                {
                    if (! t.on) { t.x1 = t.y1 = t.x2 = t.y2 = yk; t.on = true; }
                    const float once = t.a * (yk - t.y1) + t.x1;
                    t.x1 = yk;
                    t.y1 = once;
                    const float twice = t.a * (once - t.y2) + t.x2;
                    t.x2 = once;
                    t.y2 = twice;
                    yk = twice;
                }
                s += c.slotWeight[k] * yk;
            }
            y = s;
        }

        // The dizi's membrane sits over its own hole, so it reaches the air
        // directly, not through the bore's end. So does the hiss of a hole
        // that a finger is halfway across.
        if (live.on)
            y += membrane + holeLevel * live.swell * envelope * pressure * air;

        // The recordings follow the same breath, level and release as the model.
        float yr = 0.0f;
        if (refActive)
        {
            refEnv += ((gate ? 1.0f : 0.0f) - refEnv) * (gate ? 0.004f : releaseCoef);
            modelGain += (modelGainTarget - modelGain) * 0.01f;
            float s = 0.0f;
            for (size_t k = 0; k < 2; ++k)
                if (refW[k] > 0.0f)
                {
                    const float v = readRef (ref[k], (double) refRatio[k]);
                    refPhase[k].process (v);
                    s += refW[k] * ref[k].bank->gain * v;
                }
            yr = s * refScale * refEnv * refDyn;
        }
        else
            modelGain = 1.0f;

        y = (y * modelGain + yr) * levelGain * fadeGain;
        if (leanTo != 1.0f || leanGain != 1.0f)
        {
            leanGain += (leanTo - leanGain) * pressureCoef;
            if (std::abs (leanGain - leanTo) < 1.0e-6f)
                leanGain = leanTo;
            y *= leanGain;
        }

        if (! std::isfinite (y))
        {
            reset();
            return;
        }

        out[i] += y;
        peak = std::max (peak, std::abs (y));
    }

    alignPhases();
    alignReferences (refW);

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
    if (gate && timeSinceOn > 0.12f && std::abs (currentPitch - targetPitch) < 0.05f
        && (! east.on || std::abs (ornament) + std::abs (slurOffset) < 0.05f)
        && (! live.on || live.swell < 0.05f))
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
// Reference recordings.

const Sample* SampleBank::nearest (float note) const noexcept
{
    const Sample* best = nullptr;
    float bestDist = 1.0e9f;
    for (const auto& s : samples)
    {
        const float d = std::abs (s.rootNote - note);
        if (d < bestDist) { bestDist = d; best = &s; }
    }
    return best;
}

float detectPitchHz (const float* x, int n, double sr, float minHz, float maxHz)
{
    // Normalised autocorrelation over a window from the middle of the sound.
    const int win = std::min (n, 4096);
    if (win < 256)
        return 0.0f;
    const int start = std::max (0, n / 2 - win / 2);
    const int minLag = std::max (2, (int) (sr / maxHz)), maxLag = std::min (win / 2, (int) (sr / minHz));
    if (maxLag <= minLag)
        return 0.0f;

    std::vector<float> r ((size_t) maxLag + 2, 0.0f);
    double e0 = 0.0;
    for (int i = 0; i < win - maxLag; ++i)
        e0 += (double) x[start + i] * x[start + i];
    if (e0 < 1.0e-9)
        return 0.0f;

    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double sum = 0.0, e1 = 0.0;
        for (int i = 0; i < win - maxLag; ++i)
        {
            sum += (double) x[start + i] * x[start + i + lag];
            e1 += (double) x[start + i + lag] * x[start + i + lag];
        }
        r[(size_t) lag] = (float) (sum / std::sqrt (e0 * e1 + 1.0e-12));
    }

    float best = 0.0f;
    for (int lag = minLag + 1; lag < maxLag; ++lag)
        best = std::max (best, r[(size_t) lag]);
    if (best < 0.5f)
        return 0.0f;

    // The first strong local peak (the fundamental, not a multiple of it).
    for (int lag = minLag + 1; lag < maxLag; ++lag)
        if (r[(size_t) lag] >= 0.9f * best && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
        {
            const float a = r[(size_t) lag - 1], b = r[(size_t) lag], c = r[(size_t) lag + 1];
            const float denom = a - 2.0f * b + c;
            const float shift = std::abs (denom) > 1.0e-9f ? 0.5f * (a - c) / denom : 0.0f;
            return (float) (sr / ((double) lag + (double) shift));
        }
    return 0.0f;
}

Sample makeSample (std::vector<float> data, double sr, float rootNote)
{
    Sample s;
    s.sampleRate = sr;
    const int n = (int) data.size();

    const float hz = n > 512 ? detectPitchHz (data.data(), n, sr) : 0.0f;
    float measured = hz > 0.0f ? 69.0f + 12.0f * std::log2 (hz / 440.0f) : -1.0f;
    if (rootNote < 0.0f)
        rootNote = measured > 0.0f ? measured : 60.0f;
    else if (measured > 0.0f && std::abs (measured - rootNote) < 0.7f)
        rootNote = measured;   // the file name says the note, the audio says exactly how in tune it is
    s.rootNote = rootNote;

    // A seamless loop: a whole number of periods in the steady middle, the
    // join cross-faded over a couple of periods.
    const double period = sr / (double) midiToHz (rootNote);
    if (n < (int) (0.3 * sr) || period < 2.0)
    {
        data.resize ((size_t) n + 4, 0.0f);
        s.data = std::move (data);
        return s;
    }

    const int fade = (int) std::min (period * 3.0, 0.05 * sr);
    int ls = std::max (fade + 1, (int) (0.30 * n));
    // Start on an upward zero crossing.
    while (ls < n - 2 && ! (data[(size_t) ls - 1] < 0.0f && data[(size_t) ls] >= 0.0f))
        ++ls;
    const int periods = std::max (3, (int) std::floor (0.45 * n / period));
    int le = ls + (int) std::lround ((double) periods * period);
    if (le > n - 8)
    {
        le = n - 8;
        if (le - ls < 3 * period)
        {
            data.resize ((size_t) n + 4, 0.0f);
            s.data = std::move (data);
            return s;
        }
    }

    for (int i = 0; i < fade; ++i)
    {
        const float t = (float) (i + 1) / (float) (fade + 1);
        const float in = std::sin (0.5f * pi * t), out = std::cos (0.5f * pi * t);
        data[(size_t) (le - fade + i)] = data[(size_t) (le - fade + i)] * out + data[(size_t) (ls - fade + i)] * in;
    }

    data.resize ((size_t) le + 4);
    for (int k = 0; k < 4; ++k)
        data[(size_t) (le + k)] = data[(size_t) (ls + k)];

    s.data = std::move (data);
    s.loopStart = ls;
    s.loopEnd = le;
    s.looped = true;
    return s;
}

float steadyRms (const SampleBank& bank) noexcept
{
    double sum = 0.0;
    int count = 0;
    for (const auto& s : bank.samples)
    {
        const int a = s.looped ? s.loopStart : 0, b = s.looped ? s.loopEnd : (int) s.data.size() - 4;
        for (int i = a; i < b; ++i)
            sum += (double) s.data[(size_t) i] * s.data[(size_t) i];
        count += std::max (0, b - a);
    }
    return count > 0 ? (float) std::sqrt (sum / count) : 0.0f;
}

float measureModelRms (const InstrumentParams& p, int note, double sr, bool enhanced)
{
    auto engine = std::make_unique<WindEngine>();
    engine->prepare (sr);
    engine->setInstruments (p, p);
    engine->setMorph (0.0f);
    PerformanceParams perf;
    perf.enhanced = enhanced;
    engine->setPerformance (perf);
    engine->noteOn (note, 0.8f);

    std::vector<float> buf ((size_t) (sr * 1.2));
    for (size_t i = 0; i < buf.size(); i += 256)
        engine->render (buf.data() + i, (int) std::min<size_t> (256, buf.size() - i));

    double sum = 0.0;
    const size_t from = buf.size() / 2;
    for (size_t i = from; i < buf.size(); ++i)
        sum += (double) buf[i] * buf[i];
    return (float) std::sqrt (sum / (double) (buf.size() - from));
}

void WindVoice::chooseSamples (const ControlFrame& c) noexcept
{
    for (size_t k = 0; k < 2; ++k)
    {
        auto& r = ref[k];
        if (c.bank[k] != r.bank)
        {
            r.bank = c.bank[k];
            r.sample = nullptr;
        }
        if (r.bank == nullptr || r.bank->empty())
        {
            r.sample = nullptr;
            continue;
        }

        const Sample* s = r.bank->nearest (targetPitch);
        if (refRestart || s != r.sample)
        {
            const bool fromStart = refRestart || r.sample == nullptr;
            r.sample = s;
            if (fromStart)
            {
                r.pos = 0.0;
                refPhase[k].reset (0.0f);
            }
            else if (s->looped && r.pos >= (double) s->loopEnd)
                r.pos = (double) s->loopStart + std::fmod (r.pos - (double) s->loopStart, (double) (s->loopEnd - s->loopStart));
            r.fade = 0.0f;   // a short fade in, so a change of recording never clicks
        }
    }
    refRestart = false;
}

float WindVoice::readRef (RefPlayer& r, double ratio) noexcept
{
    const Sample& s = *r.sample;
    const int end = s.looped ? s.loopEnd : (int) s.data.size() - 4;
    if (r.pos >= (double) end)
    {
        if (! s.looped)
            return 0.0f;
        r.pos -= (double) (s.loopEnd - s.loopStart);
    }

    const int i = (int) r.pos;
    const float f = (float) (r.pos - (double) i);
    const float* d = s.data.data();
    const float xm1 = d[std::max (i - 1, 0)], x0 = d[i], x1 = d[i + 1], x2 = d[i + 2];
    const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    const float y = ((c3 * f + c2) * f + c1) * f + x0;

    r.pos += ratio;
    r.fade += (1.0f - r.fade) * 0.004f;
    return y * r.fade;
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

        const float target = (slotOn[0] && slotOn[1]) ? morphTarget : (slotOn[0] ? 0.0f : 1.0f);
        morph += (target - morph) * morphCoef;
        ControlFrame frame;
        frame.inst = blend (instA, instB, morph);
        frame.weights = exciterWeights (instA, instB, morph);
        frame.perf = perf;
        frame.pitchBend = pitchBend;
        frame.controller = controller;
        frame.aftertouch = aftertouch;
        frame.bank = refBank;
        frame.refMix = refMix;
        frame.refTransient = refTransient;
        frame.slotWeight = { 1.0f - morph, morph };
        if (perf.eastern)
            frame.tradition = { slotOn[0] ? tradition[0] : nullptr, slotOn[1] ? tradition[1] : nullptr };
        if (perf.measured)
            frame.radiation = { slotOn[0] ? radiation[0] : nullptr, slotOn[1] ? radiation[1] : nullptr };

        if (perf.openPipe && perf.measured && perf.living)
        {
            // Sound 1.11: how much of the jets' share of the sound comes from open pipes.
            float jets = 0.0f, open = 0.0f, drive = 0.0f, offset = 0.0f;
            for (size_t k = 0; k < 2; ++k)
            {
                const int exciter = k == 0 ? instA.exciter : instB.exciter;
                if (exciter != (int) Exciter::jet)
                    continue;
                jets += frame.slotWeight[k];
                if (const auto* r = frame.radiation[k])
                {
                    const float w = frame.slotWeight[k] * r->openBore;
                    open += w;
                    drive += w * r->jetDrive;
                    offset += w * r->jetOffset;
                }
            }
            if (open > 1.0e-4f)
            {
                frame.open = std::min (1.0f, open / jets);
                frame.jetDrive = drive / open;
                frame.jetOffset = offset / open;
            }
        }

        for (auto& v : voices)
            v.render (out + start, n, frame, tuning);
    }
}

} // namespace wm
