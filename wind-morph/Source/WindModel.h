#pragma once

// The sound engine: physical models of wind instruments, with no JUCE
// dependency so it can be measured on its own.
//
// Every wind instrument is a resonating tube (the bore) driven by something
// that turns steady breath into vibration (the exciter). There are three kinds:
//
//   Jet   - air blown across an edge: dizi, xiao, flute, shakuhachi, ney
//   Reed  - a vibrating reed: duduk, suona, clarinet, oboe, saxophone
//   Lips  - the player's lips buzzing: trumpet, horn, trombone
//
// Each is a digital waveguide (a delay line the length of one trip down the
// bore and back) closed by the exciter's nonlinearity, after the approach
// described by Smith and Cook. A dizi-style membrane ("buzz"), breath noise,
// a body resonance and human pitch behaviour (vibrato, scoops, drift) sit
// around the waveguides.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace wm
{

enum class Exciter { jet = 0, reed = 1, lips = 2 };
constexpr int numExciters = 3;
constexpr int numWaveguides = 4;   // one per exciter, and the open pipe of sound 1.11's Eastern flutes

/** One instrument, in the units the interface shows. */
struct InstrumentParams
{
    int   exciter    = 0;       // Exciter
    float breath     = 0.7f;    // 0..1 how hard the player blows
    float bore       = 0.5f;    // 0..1 jet: edge/end reflection; reed: conical(0)..cylindrical(1); lips: bell
    float embouchure = 0.5f;    // 0..1 jet length / reed stiffness / lip tension
    float brightness = 0.5f;    // 0..1 how little the bore damps high harmonics
    float damping    = 0.3f;    // 0..1 overall loss in the bore
    float noise      = 0.2f;    // 0..1 breath noise
    float chiff      = 0.2f;    // 0..1 noisy burst at the start of a note
    float buzz       = 0.0f;    // 0..1 membrane buzz (the dizi's dimo)
    float bodyFreq   = 1000.0f; // Hz, body resonance centre
    float bodyGain   = 0.0f;    // dB, -12..+12
    float vibDepth   = 0.2f;    // 0..1 (1 = 45 cents)
    float vibRate    = 5.0f;    // Hz
    float scoop      = 0.0f;    // 0..1 notes start flat and bend up
    float attack     = 60.0f;   // ms
    float release    = 150.0f;  // ms
    float level      = 0.0f;    // dB
};

/** Continuous blend between two instruments. Frequencies and times blend on a
    log scale so the halfway point sounds halfway. */
InstrumentParams blend (const InstrumentParams& a, const InstrumentParams& b, float t) noexcept;

/** How much of each exciter is heard at a morph position. */
std::array<float, numExciters> exciterWeights (const InstrumentParams& a, const InstrumentParams& b, float t) noexcept;

enum class BreathSource { velocity = 0, breathCC = 1, expressionCC = 2, aftertouch = 3 };

struct PerformanceParams
{
    bool  mono          = true;
    float glideMs       = 60.0f;
    BreathSource breathSource = BreathSource::velocity;
    float velocitySens  = 0.6f;    // 0..1
    float bendRange     = 2.0f;    // semitones

    /** Wind Morph 2's extra realism: breath that wavers, pitch that follows
        breath pressure, nasal and singing formants, finger-change dips and
        note-to-note variation. Off, the sound is exactly Wind Morph 1's. */
    bool  enhanced      = false;

    /** Wind Morph 3's Eastern playing (see Tradition). Off, the sound is
        exactly Wind Morph 2's; western instruments sound the same either way. */
    bool  eastern       = false;
    float tradition     = 0.6f;    // 0..1 how much traditional ornament and fingering colour
    bool  traditionalTuning = false;
    int   tonic         = -1;      // pitch class 0..11, or -1 for each instrument's own key
    float drone         = 0.5f;    // 0..1 level of a built-in drone pipe (hulusi)

    /** Wind Morph 5's measured radiation (see Radiation). Off, the sound is
        exactly Wind Morph 4's; instruments without one sound the same either way. */
    bool  measured      = false;

    /** Sound 1.6: Eastern playing that answers to the phrase and the breath
        (half-holes that open and close with the slide, slides shaped by the
        interval, yuri that blooms with the breath, the dizi's membrane as its
        own sound source, attack air). Needs `eastern`. Off, the sound is exactly
        1.5's; western instruments sound the same either way. */
    bool  living        = false;

    /** Sound 1.7: notes start the way a player starts them, with the reed, lips
        or jet already moving at the note's pitch, so the tone doesn't have to
        grow out of breath noise (slowest on low notes). Off, the sound is
        exactly 1.6's. */
    bool  tongued       = false;

    /** Sound 1.8: steadier starts. Refines `tongued` (which it needs): the tube
        no longer clicks when a sounding note is tongued again on a new pitch,
        remembered tuning comes in as the note fills, slow attacks don't dip,
        and no note gets louder than its breath can hold. Off, the sound is
        exactly 1.7's. */
    bool  poised        = false;

    /** Sound 1.9: breath that is heard. Blowing harder plays louder and
        brighter on every instrument, and a conical bore sounds its even
        harmonics fully. Off, the sound is exactly 1.7's. */
    bool  dynamics      = false;

    /** Sound 1.11: the Eastern flutes are open pipes, which sound even and odd
        harmonics alike (before, the jet's tube reflected like a closed one and
        favored the odd ones), and the dizi's membrane is part of that pipe's wall:
        a stiffening oscillator that the pressure at its hole drives and that
        pushes back on the air. Only instruments whose Radiation says `openBore`
        use it (and only with `living`). It also lines up A's and B's filters in a
        morph (`alignSlots`). Off, the sound is exactly 1.10's. */
    bool  openPipe      = false;
    float membraneTension = 0.5f;  // 0..1 how tightly the dimo is stretched

    /** The Play page's up and down: less breath (to -1) or more (to 1) than the
        notes ask for, on every sound. 0 changes nothing at all. */
    float breathLean    = 0.0f;
};

//==============================================================================
/** Wind Morph 3: how an Eastern instrument is built and traditionally played,
    beyond what its knobs describe. Western instruments have none. */
struct Tradition
{
    int tonic = 0;                    // pitch class of the instrument's home note (0 = C)
    uint16_t openNotes = 0xFFF;       // bit k: k semitones above the tonic is an open (natural) fingering
    std::array<float, 12> cents {};   // traditional intonation of each degree above the tonic, in cents
    float halfHole = 0.0f;            // how much darker, breathier and softer a half-holed or cross-fingered note is

    // Two resonances of the real body, in place of the family's generic ones.
    float f1Hz = 1000.0f, f1Db = 0.0f, f1Q = 1.5f;
    float f2Hz = 3000.0f, f2Db = 0.0f, f2Q = 2.0f;

    float grace = 0.0f;               // chance of an upper-neighbour grace note on a tongued note
    float graceMs = 60.0f;            // its length
    float slurDip = 0.0f;             // slurs swing in from below (the hichiriki's enbai)
    float meend = 0.0f;               // slurs glide slowly (the bansuri's and shehnai's meend)
    float yuri = 0.0f;                // vibrato that starts slow and quickens (the shakuhachi's yuri)
    float breathVib = 0.0f;           // share of the vibrato made with the breath rather than the pitch
    float pulsedAir = 0.0f;           // breath noise that pulses with the jet's oscillation (end- and rim-blown flutes)
    float freeReed = 0.0f;            // the pitch is set by a free reed, so breath barely bends it
    float dimo = 0.0f;                // a membrane whose buzz grows with the breath (the dizi)
    float drone = 0.0f;               // level of a drone pipe on the tonic (the hulusi)
    int droneNote = 60;               // the drone's pitch, moved to the chosen tonic when there is one
};

//==============================================================================
/** Wind Morph 5: how a real instrument's sound leaves it, measured. A fixed
    filter fitted so the model's harmonics match recordings of the real
    instrument across its range (the bell's and the reed's resonances, which
    also make low notes brighter than high ones). Two equal high-pass stages,
    three peaks and a low-pass. Each note is then brought back to the loudness
    it had without the filter, so only the tone changes, not the balance
    between low and high notes. */
struct Radiation
{
    float hpHz = 60.0f, hpQ = 0.5f;
    std::array<float, 3> peakHz { 500.0f, 1500.0f, 4000.0f }, peakDb {}, peakQ { 1.0f, 1.0f, 1.0f };
    float lpHz = 12000.0f, lpQ = 0.7f;

    // What's left of the loudness change, measured every 6 semitones from trimLow
    // (dB, added back), so every note keeps exactly its Wind Morph 4 loudness.
    float trimLow = 60.0f;
    std::array<float, 8> trimDb {};

    // Sound 1.5, for the Eastern instruments: even harmonics added the way an
    // off-centre jet or a reed's lopsided opening makes them (0 = none), and
    // breath noise heard with the tone, in dB below it (under -100 = none).
    // Both are left out entirely when unset, so the sound is exactly 1.4's.
    float even = 0.0f;
    float breathDb = -200.0f;

    // Sound 1.9: even harmonics added mostly high up, where a clarinet's open tone
    // holes stop cancelling them. 0 = none.
    float evenHigh = 0.0f;

    // Sound 1.11: 1 for a flute whose bore is open at both ends (WindVoice::tickOpen),
    // how hard its jet is driven past the point where it just speaks (more = brighter),
    // and how far off the edge's centre it blows (more = stronger even harmonics).
    float openBore = 0.0f, jetDrive = 3.0f, jetOffset = 0.3f;

    // Sound 1.10, western, fitted to recordings of soft, medium and loud notes. A soft note
    // is darker: two one-pole low-passes whose corner follows the pitch and the
    // breath (darkHz at A4 and usual breath, times (f / 440)^darkTrack and
    // e^(darkBreath * push), push being the log of the breath over its usual
    // amount). 0 = off, and the sound is exactly 1.9's.
    float darkHz = 0.0f, darkTrack = 0.0f, darkBreath = 0.0f;
    float loudScale = 1.0f;        // how much more (or less) the loudness follows the breath than in 1.9
    float vibBreath = 0.15f;       // the vibrato's pulse in the breath (below 0: louder and brighter as the pitch dips)

    // Sound 1.6: true for a profile worked out from how the instrument is built,
    // for want of clean recordings; false for one fitted to recordings.
    bool voiced = false;
};

//==============================================================================
/** One recorded note of a real instrument, prepared for looped playback. */
struct Sample
{
    float rootNote = 60.0f;        // MIDI note number (fractional) the recording sounds at
    double sampleRate = 48000.0;
    std::vector<float> data;       // mono; when looped, 4 extra samples wrap the loop for interpolation
    int loopStart = 0, loopEnd = 0;
    bool looped = false;
};

/** The recordings of one instrument. */
struct SampleBank
{
    std::vector<Sample> samples;
    float gain = 1.0f;             // brings the loop to the loudness of the model

    bool empty() const noexcept                 { return samples.empty(); }

    /** The recording whose pitch is nearest to a note, or null. */
    const Sample* nearest (float note) const noexcept;
};

/** Fundamental of a steady sound in Hz by autocorrelation, or 0 if it has none. */
float detectPitchHz (const float* data, int numSamples, double sampleRate, float minHz = 60.0f, float maxHz = 2400.0f);

/** Prepares a recording for playback. `rootNote` < 0 means measure the pitch.
    Chooses a seamless loop in the steady part (a whole number of periods,
    with the join cross-faded). */
Sample makeSample (std::vector<float> data, double sampleRate, float rootNote);

/** RMS of a bank's looped (steady) sections, for matching its level to the model. */
float steadyRms (const SampleBank&) noexcept;

//==============================================================================
namespace dsp
{
    /** Circular delay with 4-point Lagrange interpolation (flat enough for a
        waveguide, and well behaved while its length changes). */
    class Delay
    {
    public:
        void setMaxSamples (int n);
        void clear() noexcept;

        void write (float x) noexcept
        {
            writePos = (writePos + 1) & mask;
            buffer[(size_t) writePos] = x;
        }

        /** The sample written `delay` samples ago (delay >= 1). */
        float read (float delay) const noexcept;

        /** Adds to the wave already travelling, `delay` samples in (delay >= 1). */
        void add (float delay, float x) noexcept
        {
            const int i = (int) delay;
            const float f = delay - (float) i;
            buffer[(size_t) ((writePos - i + 1) & mask)] += x * (1.0f - f);
            buffer[(size_t) ((writePos - i) & mask)]     += x * f;
        }

    private:
        std::vector<float> buffer;
        int mask = 0, writePos = 0;
    };

    struct OnePoleLP
    {
        float a = 0.0f, z = 0.0f;
        void setPole (float p) noexcept     { a = p; }
        float process (float x) noexcept    { z = (1.0f - a) * x + a * z; return z; }
        void reset() noexcept               { z = 0.0f; }
    };

    struct DCBlock
    {
        float r = 0.995f, x1 = 0.0f, y1 = 0.0f;
        float process (float x) noexcept    { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
        void reset() noexcept               { x1 = y1 = 0.0f; }
    };

    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void reset() noexcept { z1 = z2 = 0.0f; }

        void setPeak (double sr, double f, double q, double gainDb) noexcept;

        /** |H|^2 at a frequency (for working out a filter's effect on a tone). */
        double powerAt (double sr, double hz) const noexcept;
        /** The phase it turns a frequency by, radians (z = e^(jw), its cosine and sine). */
        double phaseAt (double c, double s) const noexcept
        {
            const double c2 = c * c - s * s, s2 = 2.0 * s * c;
            return std::atan2 (-(b1 * s + b2 * s2), b0 + b1 * c + b2 * c2) - std::atan2 (-(a1 * s + a2 * s2), 1.0 + a1 * c + a2 * c2);
        }
        void setBandPass (double sr, double f, double q) noexcept;
        void setHighPass (double sr, double f, double q) noexcept;
        void setLowPass (double sr, double f, double q) noexcept;

        /** Two-pole resonator with zeros at DC and Nyquist, peak gain ~1 (the lip). */
        void setResonance (double sr, double f, double radius) noexcept;
    };

    struct Noise
    {
        uint32_t state = 0x9E3779B9u;
        float next() noexcept
        {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            return (float) (int32_t) state * (1.0f / 2147483648.0f);
        }
    };
}

//==============================================================================
/** Everything a voice needs for one control block (32 samples). */
struct ControlFrame
{
    InstrumentParams inst;                       // blended
    std::array<float, numExciters> weights {};   // exciter mix
    PerformanceParams perf;
    float pitchBend = 0.0f;                      // -1..1
    float controller = 1.0f;                     // 0..1 breath/expression/aftertouch when used
    float aftertouch = 0.0f;                     // 0..1 key pressure, whatever the breath source (sound 1.6: yuri)

    // Reference recordings, per instrument slot. `refMix` is 0 when the layer is off or empty.
    std::array<const SampleBank*, 2> bank {};
    std::array<float, 2> refMix {};
    std::array<bool, 2> refTransient {};               // sound 1.6: see WindEngine::setReference
    std::array<float, 2> slotWeight { 1.0f, 0.0f };   // how much of each slot is heard (1 - morph, morph)

    // Wind Morph 3: each slot's tradition, or null (western, or Eastern playing off).
    std::array<const Tradition*, 2> tradition {};

    // Wind Morph 5: each slot's measured radiation, or null (none measured, or off).
    std::array<const Radiation*, 2> radiation {};

    // Sound 1.11: how much of the jet's sound is an open pipe (0..1), and that pipe's jet.
    float open = 0.0f, jetDrive = 3.0f, jetOffset = 0.3f;
};

/** Keeps a waveguide in tune the way a player does by ear: it measures the
    period the model actually settles on and nudges the bore length until it
    matches the note. */
class Intonation
{
public:
    void prepare (double sampleRate) noexcept   { sr = sampleRate; reset (0.0f); }
    void reset (float startCents) noexcept;

    /** Moves to a new note without forgetting the signal (legato). */
    void setCents (float c) noexcept            { cents = c; locked = false; }

    /** Once per block: the pitch being aimed at. */
    void setTarget (float hz) noexcept;

    /** Sound 1.6: how far to trust what is measured, 0..1. During a deliberate
        slide the sounding pitch trails the target; correcting that would fight
        the slide and overshoot its end. */
    void setTrust (float t) noexcept            { trust = t; }

    /** Called every sample with the model's output. */
    void process (float x) noexcept;

    /** Correction to apply to the model's frequency, in cents. */
    float getCents() const noexcept             { return cents; }

    /** How strong the note's fundamental is in the bore (RMS, over about four periods). */
    float getLevel() const noexcept             { return std::sqrt (energyLow); }

    /** True once a measurement was taken since the last reset or setCents. */
    bool hasLocked() const noexcept             { return locked; }

    /** True when the model is sounding but its fundamental isn't there: it has
        jumped to a higher mode (the note "cracked"). */
    bool isCracked() const noexcept             { return energyAll > 3.0e-3f && energyLow < 0.03f * energyAll; }

    /** Samples since the fundamental last crossed zero going up, or -1. Two
        models' values compare their phases (their filters are identical). */
    double getTimeSinceCrossing() const noexcept { return seenCross ? sinceCross : -1.0; }

private:
    double sr = 48000.0;
    float cents = 0.0f, targetPeriod = 100.0f, energyCoef = 0.001f;
    dsp::Biquad band;
    dsp::OnePoleLP smooth;
    float prev = 0.0f, energyAll = 0.0f, energyLow = 0.0f;
    double sinceCross = 0.0, accumPeriod = 0.0, accumTarget = 0.0;
    int cycles = 0;
    float trust = 1.0f;
    bool seenCross = false, locked = false;
};

class WindVoice
{
public:
    void prepare (double sampleRate, uint32_t seed);
    void reset();

    /** Starts a note. If the voice is still sounding the breath carries on
        (a re-tongued note), otherwise it starts from silence. */
    void noteOn (int note, float velocity);

    /** Mono legato: moves to a new pitch without re-articulating. */
    void slideTo (int note, float velocity);

    void noteOff() noexcept                     { gate = false; }

    /** Adds this voice's output to `out`. `tuning` is the engine's per-note
        memory of each model's correction, in cents [exciter][note]. */
    void render (float* out, int numSamples, const ControlFrame&,
                 std::array<std::array<float, 128>, numWaveguides>& tuning) noexcept;

    bool isActive() const noexcept              { return active; }
    bool isGateOn() const noexcept              { return gate; }
    int getNote() const noexcept                { return note; }
    uint64_t getAge() const noexcept            { return startOrder; }
    void setAge (uint64_t a) noexcept           { startOrder = a; }

    /** The pitch the voice is aiming at, including vibrato (for tests and display). */
    float getCurrentFrequency() const noexcept  { return currentFreq; }

private:
    // The three waveguides, one per exciter.
    enum Model { jetModel = 0, reedModel = 1, lipModel = 2, openModel = 3, numModels = numWaveguides };

    void updateCoefficients (const ControlFrame&) noexcept;
    void startTongue (const ControlFrame&) noexcept;
    void poiseTongue (const ControlFrame&, float total) noexcept;
    void easeTuningIn (const ControlFrame&, float blockSeconds) noexcept;
    float readTube (const dsp::Delay&, float delay, float oldDelay) const noexcept;
    float holdLevel (Model, float) noexcept;
    float tickJet (float pressure) noexcept;
    float tickOpen (float pressure) noexcept;
    float tickMembrane() noexcept;
    float tickReed (float pressure) noexcept;
    float tickLips (float pressure) noexcept;
    float modelFreq (int model) const noexcept
    {
        return currentFreq * std::exp2 ((intonation[(size_t) model].getCents() * tuneIn[(size_t) model] + phaseTrim[(size_t) model]) / 1200.0f);
    }

    /** During a morph between exciters, keeps the quieter model's fundamental
        in phase with the louder one's, so the blend never cancels. */
    void alignPhases() noexcept;
    void alignReferences (const std::array<float, 2>& refW) noexcept;

    double sr = 48000.0;
    dsp::Noise noise;

    // State.
    bool active = false, gate = false, fresh = true;
    int note = 60;
    float velocity = 0.8f;
    uint64_t startOrder = 0;
    float currentPitch = 60.0f, targetPitch = 60.0f;   // MIDI note numbers
    float currentFreq = 261.6f;
    float envelope = 0.0f;        // 0..1 breath on/off shape
    float pressure = 0.0f;        // smoothed breath level
    float fadeGain = 0.0f;        // final safety fade
    float chiffEnv = 0.0f;
    float scoopDecay = 0.0f;
    float vibPhase = 0.0f, timeSinceOn = 0.0f;
    float drift = 0.0f, driftTarget = 0.0f, driftTimer = 0.0f;
    float silentTime = 0.0f;
    std::array<Intonation, numModels> intonation;
    std::array<float, numModels> modelWeight {};
    std::array<float, numModels> phaseTrim {};      // cents, from alignPhases
    std::array<float, numModels> crackTime {};      // seconds the fundamental has been missing
    std::array<float, numModels> guard {};          // 0..1 how much the player is easing off to recover it

    // Jet.
    dsp::Delay jetBore, jetDelay;
    dsp::OnePoleLP jetLoss;
    dsp::DCBlock jetDC;
    float jetBoreLen = 100.0f, jetLen = 30.0f, jetRefl = 0.5f, endRefl = 0.5f, jetLoopGain = 1.0f;

    // Reed: one bore read at half a period (inverted, the cylinder's odd
    // harmonics) and at a full period (the cone's even harmonics).
    dsp::Delay reedBore;
    dsp::OnePoleLP reedLoss;
    dsp::DCBlock reedDC;
    float reedLen = 100.0f, reedSlope = -0.4f, reedLoopGain = 0.95f, reedHalfGain = 0.5f, reedFullGain = 0.5f;

    // Lips.
    dsp::Delay lipBore;
    dsp::Biquad lipFilter;
    dsp::OnePoleLP lipLoss;
    dsp::DCBlock lipDC;
    float lipBoreLen = 200.0f, lipReflect = 0.85f, lipRest = 0.3f;

    // Shared colour.
    dsp::Biquad buzzHP, buzzBP, body, airBP, outLP;
    dsp::DCBlock outDC;

    // Per-block derived values.
    float attackCoef = 0.0f, releaseCoef = 0.0f, fadeCoef = 0.0f, pressureCoef = 0.0f;
    float breathTarget = 0.0f, levelGain = 1.0f;
    float noiseAmt = 0.0f, chiffAmt = 0.0f, buzzAmt = 0.0f, airAmt = 0.0f;

    // Reference recordings: one player per instrument slot.
    struct RefPlayer
    {
        const SampleBank* bank = nullptr;
        const Sample* sample = nullptr;
        double pos = 0.0;
        float fade = 1.0f;
    };
    float readRef (RefPlayer&, double ratio) noexcept;
    void chooseSamples (const ControlFrame&) noexcept;

    std::array<RefPlayer, 2> ref;
    std::array<Intonation, 2> refPhase;     // finds each recording's fundamental phase
    std::array<float, 2> refTrim {};        // cents, from alignReferences
    float refEnv = 0.0f, modelGain = 1.0f;
    bool refRestart = false;

    // Wind Morph 2 realism.
    dsp::Biquad formJet, formReed1, formReed2, formLip;
    float breathWob = 0.0f, wobTarget = 0.0f, wobTimer = 0.0f, onsetCents = 0.0f, dip = 0.0f, noteBreath = 1.0f;
    bool enhanced = false;

    // Wind Morph 3 Eastern playing.
    void easternBlock (const ControlFrame&, float blockSeconds) noexcept;
    struct Eastern
    {
        bool on = false;                // a tradition is heard in this block
        float weight = 0.0f;            // how much of the sound is Eastern (0..1)
        float halfHole = 0.0f, tuneCents = 0.0f, yuri = 0.0f, breathVib = 0.0f, meend = 0.0f;
        float pulsedAir = 0.0f, freeReed = 0.0f, dimo = 0.0f, drone = 0.0f, droneHz = 0.0f;
    } east;
    dsp::Noise ornamentRng;            // separate from the sound's noise, so nothing else changes
    dsp::Biquad formEast1, formEast2;

    // Wind Morph 5: each slot's measured radiation filter, blended by the morph.
    std::array<std::array<dsp::Biquad, 6>, 2> radFilter;
    std::array<const Radiation*, 2> radNow {};
    void alignSlots (const ControlFrame& c) noexcept;
    float alignPitch = -1000.0f, alignWorth = 0.0f, alignWorthTo = 0.0f;
    struct Turn { float a = 0.0f, x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f; bool wanted = false, on = false; };
    std::array<Turn, 2> slotTurn {};                    // sound 1.11: keeps A's and B's filters in step at the fundamental
    std::array<float, 2> radGain { 1.0f, 1.0f }, radGainTarget { 1.0f, 1.0f };
    float radPitch = -1000.0f;
    std::array<float, 2> evenEnv {}, evenX {}, evenY {}, radBreath {};
    uint32_t radSeed = 0x9e3779b9u;   // its own noise, so the model's noise sequence never changes
    void updateRadiation (const ControlFrame&) noexcept;
    bool graceDue = false, slurDue = false, tuneSnap = true;
    float graceChance = 1.0f, graceLeft = 0.0f, graceSemis = 0.0f, ornament = 0.0f, slurOffset = 0.0f, slurFast = 0.0f, slurSlow = 0.0f, slurFrom = 0.0f;

    // Sound 1.6: playing that answers to the phrase.
    void livingBlock (const ControlFrame&, float veilTarget, float slurDip, float blockSeconds) noexcept;
    float jitter (uint32_t salt) const noexcept;   // -1..1, fixed for each note of a performance
    float pushNow (const ControlFrame&) const noexcept;
    struct Living
    {
        bool on = false;                                         // decided each block; the rest carries on
        float veilFrom = 0.0f, swellSource = 0.0f, swell = 0.0f; // finger moving across an open/half-holed boundary
        float slideScale = 1.0f, slideStart = 60.0f, slideTime = 0.0f, slideLength = 0.0f, slideCurve = 1.0f;
        bool sliding = false;                                    // on the shaped (meend) curve
        float scoopScale = 1.0f, bloom = 0.0f, vibFade = 0.0f;                      // yuri's own clock: runs faster when blown harder
        float wander = 0.0f, lastPitch = 60.0f, gap = 10.0f;
        std::array<float, 2> powerIn {}, powerOut {};            // keeps a voiced body from getting much louder than the model
        float flowSlow = 0.0f, burst = 0.0f;                     // how suddenly the breath arrived
        float mapX = 0.37f, mapSmooth = 0.5f, lastHigh = 0.0f;   // the overdriven membrane's irregular rattle
        float steady = 0.0f, heldFor = 0.0f;                     // for blending recordings
        uint32_t noteCount = 0;
    } live;
    dsp::Noise liveRng;                // its own, so older sounds' noise never changes
    dsp::Biquad membraneBP;
    float airHz = 5200.0f, liveLoss = 1.0f;

    // Sound 1.7: the player's own movement of the exciter at the start of a note (WindVoice::startTongue).
    bool tongueDue = false;
    float tongueLeft = 0.0f;           // 1 while the breath arrives, then falls to 0 as the bore takes over
    float tongueAmt = 0.0f, tongueEase = 0.0f, tonguePhase = 0.0f, tongueInc = 0.0f, tongueStep = 0.0f, tongueHold = 0.8f, tongueBreath = 0.0f;
    float tongue = 0.0f;               // this sample's movement, -1..1
    float reedTongue = 0.0f;           // how far it moves the reed, by the shape of the bore

    // Sound 1.8: steadier starts.
    bool poised = false;
    bool settling = false;                                       // the remembered tuning is still coming in
    std::array<float, numModels> tuneIn { 1.0f, 1.0f, 1.0f, 1.0f };    // how much of it is in use, 0..1
    float rampFrom = 0.0f, rampScale = 1.0f;                     // the breath at which the exciter starts to move
    float calm = 0.0f;                                           // how much steadier the breath is while it does
    float lipMove = 0.0f;                                        // the lips' movement, which leads the pitch's phase a little
    float changing = 0.0f, changeStep = 0.0f;                    // 1..0 while the tube changes to a re-tongued note's length
    float oldJetBore = 0.0f, oldJet = 0.0f, oldReed = 0.0f, oldLip = 0.0f;   // its lengths before that
    std::array<float, numModels> peakNow {}, ceiling {};         // each bore's peak now, and the most the breath can hold
    float peakDecay = 0.999f;

    // Sound 1.9: how the breath shapes the level and brightness.
    float breathGain = 1.0f, highGain = 1.0f, breathLow = 0.0f, breathPole = 0.0f;
    // Sound 1.10: how dark the breath makes each slot's tone (see Radiation::darkHz).
    std::array<float, 2> darkA {}, darkB {}, darkPole {}, darkPoleTo {}, darkGain { 1.0f, 1.0f }, darkGainTo { 1.0f, 1.0f };
    dsp::Biquad airLP;
    float leanGain = 1.0f;         // breathLean on the sounds from before 1.9, where breath is hardly heard
    float opened = 0.0f;           // how far the breath has filled the note, 0 to 1
    std::array<dsp::Biquad, 2> evenHP;                                          // for Radiation::evenHigh

    // Sound 1.11: the open pipe, and the membrane over a hole in its wall.
    dsp::Delay openBore, openJet;
    dsp::OnePoleLP openLoss, jetLag1, jetLag2, octaveLag1, octaveLag2, openAir;
    dsp::DCBlock openDC;
    float openLen = 100.0f, openJetLen = 50.0f, oldOpen = 0.0f, oldOpenJet = 0.0f;
    float openGain = 0.9f, openSlope = 1.0f, openOffset = 0.0f, openRest = 0.0f, openKick = 0.0f;
    float octaveLen = 25.0f, overblow = 0.0f, octaveGain = 0.0f;
    float wake = 0.0f, wakePhase = 0.0f;                 // starts a pipe that should be sounding and isn't (a morph into it, a slow swell)
              // blown very hard, the jet crosses twice as fast and the pipe jumps to its octave
    struct Membrane
    {
        bool on = false;
        float x = 0.0f, last = 0.0f, drive = 0.0f;       // displacement now and one step ago, and the pressure then
        float a = 0.0f, b = 0.0f, stiff = 0.0f;          // the oscillator's step (updateCoefficients)
        float place = 10.0f;                             // samples from the mouth hole to its hole
        int steps = 2;
        float tension = 0.5f;
    } dimoSkin;
    bool coupledSkin = false;                            // membraneBP is set for it
    float dimoSound = 0.0f;

    float halfSmooth = 0.0f, tuneSmooth = 0.0f, airFollow = 0.0f, dronePhase = 0.0f, droneEnv = 0.0f;
};

//==============================================================================
/** The voices, note handling and the morph between two instruments. */
class WindEngine
{
public:
    static constexpr int maxVoices = 8;
    static constexpr int controlBlock = 32;

    void prepare (double sampleRate);
    void reset();

    void setInstruments (const InstrumentParams& a, const InstrumentParams& b) noexcept { instA = a; instB = b; }
    void setMorph (float m) noexcept            { morphTarget = std::clamp (m, 0.0f, 1.0f); }
    void setPerformance (const PerformanceParams& p) noexcept { perf = p; }

    /** Turns an instrument off: with only A (or only B) on, that instrument
        is heard on its own, whatever the morph is. At least one stays on. */
    /** Wind Morph 3: each instrument's tradition (null for western ones).
        Used only when PerformanceParams::eastern is on. */
    void setTraditions (const Tradition* a, const Tradition* b) noexcept { tradition = { a, b }; }

    /** Wind Morph 5: each instrument's measured radiation (null where none was
        measured). Used only when PerformanceParams::measured is on. */
    void setRadiations (const Radiation* a, const Radiation* b) noexcept { radiation = { a, b }; }

    void setSlotsEnabled (bool a, bool b) noexcept { slotOn[0] = a || ! b; slotOn[1] = b || ! a; }

    /** Reference recordings for a slot. The bank must outlive its use here;
        mix 0 turns the layer off. With `transient` on (sound 1.6), the mix
        follows the note: mostly the model while it is attacked, slurred or
        sliding, more of the recording once it is held. */
    void setReference (int slot, const SampleBank* bank, float mix, bool transient = false) noexcept
    {
        refTransient[(size_t) slot] = transient;
        refBank[(size_t) slot] = bank;
        refMix[(size_t) slot] = bank != nullptr && ! bank->empty() ? std::clamp (mix, 0.0f, 1.0f) : 0.0f;
    }

    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allNotesOff();
    void setPitchBend (float v) noexcept        { pitchBend = v; }
    void setController (float v) noexcept       { controller = std::clamp (v, 0.0f, 1.0f); }
    void setAftertouch (float v) noexcept       { aftertouch = std::clamp (v, 0.0f, 1.0f); }
    void setSustain (bool down);

    /** Renders mono into `out` (overwrites). */
    void render (float* out, int numSamples) noexcept;

    float getSmoothedMorph() const noexcept     { return morph; }
    int getNumActiveVoices() const noexcept;
    const WindVoice& getVoice (int i) const     { return voices[(size_t) i]; }

private:
    WindVoice* findVoiceFor (int note);

    std::array<WindVoice, maxVoices> voices;
    std::array<std::array<float, 128>, numWaveguides> tuning {};   // learned corrections, cents
    InstrumentParams instA, instB;
    PerformanceParams perf;
    double sr = 48000.0;
    float morph = 0.0f, morphTarget = 0.0f, morphCoef = 0.0f;
    float pitchBend = 0.0f, controller = 1.0f, aftertouch = 0.0f;
    uint64_t counter = 0;
    bool sustainDown = false;
    bool slotOn[2] = { true, true };
    std::array<const SampleBank*, 2> refBank {};
    std::array<float, 2> refMix {};
    std::array<bool, 2> refTransient {};
    std::array<const Tradition*, 2> tradition {};
    std::array<const Radiation*, 2> radiation {};

    // Mono mode keeps the held keys so releasing one returns to the previous (like a real legato line).
    std::vector<int> heldNotes;
    std::vector<int> sustainedNotes;
};

} // namespace wm

namespace wm
{
/** The loudness (RMS) of an instrument's model on one note, for matching
    recordings to it. Allocates; call from a background thread. */
float measureModelRms (const InstrumentParams&, int note, double sampleRate, bool enhanced);
}
