#pragma once

#include <atomic>
#include <vector>
#include "PitchTracker.h"

/** Settings in the units the controls show. */
struct BowSettings
{
    float placement = 0.65f;        // 0 = at the bridge, 1 = over the neck pickup
    float intensity = 0.6f;         // 0..1, how hard the bow drives the string
    float swellMs = 300.0f;         // time for a note to fade in
    float harmonic = 0.0f;          // 0..1, blend towards the octave (harmonic mode)
    float glideMs = 30.0f;          // pitch slide between notes
    float sensitivityDb = -50.0f;   // input level that starts and keeps a note going
    float releaseMs = 600.0f;       // fade-out once the input stops
    int sound = 2;                  // sound version: 0 = 1.0, 1 = 1.1 (chords, dynamics, Glide), 2 = 1.2 (the guitar's own tone, bloom)
    bool nylon = false;             // false: steel strings, magnetic bow; true: nylon strings, acoustic driver
};

/** Simulates a magnetic string sustainer (the kind of hand-held device that
    sits over the strings and bows them with a magnetic field).

    Such a device is a feedback loop: a coil senses the string, an amplifier
    boosts the signal and a driver coil pushes it back into the same string,
    so the note never dies away and fades in instead of starting with a pick
    attack. This engine copies that loop:

    1. A pitch tracker finds the note being played.
    2. A digital string (a delay line one period long, with a little damping)
       is tuned to that note. Its loop gain is set just above what the damping
       takes away, and a soft limiter in the loop holds the level steady, the
       same way the real device's amplifier settles: infinite sustain.
       The input is fed in at a low level, so the string starts from the
       guitar's own sound.
    3. Placement takes the sound from a point along the string. Close to the
       bridge the harmonics are strong (bright, thin, slightly nasal); towards
       the neck the fundamental takes over (smooth, flute-like) - the same
       change a player hears moving the device along the string.
    4. A swell envelope fades the note in and releases it when the input
       drops below Sensitivity (the player muted the string).

    Nylon mode. A magnetic bow does nothing on nylon strings, so for classical
    guitars the same effect comes from an acoustic driver: a small transducer
    or speaker that shakes the body or the air in front of the strings and so
    feeds the sound back into them. That changes the sound in three ways,
    which the engine copies when nylon is on:
    - Nylon strings are softer and lose their upper harmonics faster, so the
      string is darker and the driver pushes it more gently (less grit).
    - The sound reaches the string through the guitar's body, so it takes on
      the body's resonances (air resonance near 100 Hz, top plate near
      200 Hz and 400 Hz) and loses some of its highest treble.
    - Acoustic feedback is never perfectly steady, so the level breathes a
      little.

    Output is mono; the processor mixes it with the dry signal. */
class BowEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setSettings (const BowSettings& s) noexcept { settings = s; }

    /** Turns mono input into the bowed string sound. in and out may be the same buffer. */
    void process (const float* in, float* out, int numSamples) noexcept;

    /** For the display (safe to read from the message thread). */
    float getDisplayFrequency() const noexcept { return displayFrequency.load(); }
    float getDisplayEnvelope() const noexcept  { return displayEnvelope.load(); }
    bool isSounding() const noexcept           { return displaySounding.load(); }

private:
    /** One string: a fractional delay loop with damping, DC blocking and a soft limiter. */
    struct StringLoop
    {
        std::vector<float> buffer;
        int mask = 0, writePosition = 0;
        double lowPass = 0.0, dcIn = 0.0, dcOut = 0.0;
        double meanSquare = 0.0, normGain = 1.0;

        void prepare (int maxDelay);
        void clear() noexcept;

        /** Reads delay samples back (1 = the last written), 3rd-order Lagrange interpolation. */
        float read (double delay) const noexcept;

        /** Advances the loop one sample and returns what was written. */
        float tick (float excitation, double delay, double damping, double dcCoefficient,
                    double gain, double drive) noexcept;
    };

    struct LoopTuning
    {
        double delay = 100.0;     // loop delay that gives the wanted period
        double gain = 1.0;        // loop gain that just overcomes the damping at the fundamental
    };

    LoopTuning tuneLoop (double frequency, double damping) const noexcept;
    float renderString (StringLoop&, float excitation, double frequency, double damping,
                        double growth, double drive, double pickPosition) noexcept;

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setPeak (double sampleRate, double frequency, double q, double gainDb);
        void setHighShelf (double sampleRate, double frequency, double gainDb);
        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1 = z2 = 0; }
    };

    /** Sound 1.2: holds the note's own tone. Each harmonic of the guitar is measured
        as the note rings, then kept going by its own oscillator, locked to the real
        string while that can still be heard. */
    struct Harmonics
    {
        static constexpr int count = 28;
        static constexpr int tickLength = 16;

        struct One
        {
            double re = 1.0, im = 0.0, stepRe = 1.0, stepIm = 0.0;     // the oscillator
            double zRe[3] = {}, zIm[3] = {};                           // the input at this harmonic
            double lastBehind = 0.0, ahead = 0.0, turned = 0.0;                      // the real string's phase against ours, and how fast it moves
            double level = 0.0;                                        // measured, held (amplitude)
            double heard = 0.0;                                        // what plays now
            double wander = 0.0, wanderTo = 0.0;                       // its own slow drift, in dB
            int wanderTime = 0;
        };

        One one[count];
        int tick = 0;
        double sinceNote = 1.0e9;       // seconds since the note began
        double settleTime = 0.0;
        int leader = 0;                 // the harmonic that sets the pitch
        bool inTune = false;            // the exact pitch has been found
        double fine = 0.0;              // the string's exact pitch against the tracker's (ratio)
        double drift = 0.0, driftTo = 0.0;
        int driftTime = 0;
        double bloom = 0.0;             // how far the feedback has built up, 0 to 1
        unsigned int random = 777u;

        double noise() noexcept { random = random * 1664525u + 1013904223u; return (double) (random >> 8) / 8388608.0 - 1.0; }
        void clear() noexcept { *this = Harmonics(); }
    };

    Harmonics harmonics;
    double naturalString (double x, double frequency, double pickPosition, double brightness, double fundamentalMix, double octaveMix) noexcept;

    enum class Stage { idle, attack, sustain, release };

    double sampleRate = 48000.0;
    BowSettings settings;
    PitchTracker tracker;
    StringLoop fundamental, octave;

    Stage stage = Stage::idle;
    double envelope = 0.0, attackPhase = 0.0;
    double logFrequency = 0.0;          // log2 of the sounding frequency
    double targetLogFrequency = 0.0;
    bool hasPitch = false;
    int detectionsAtGateOpen = 0;

    double inputEnvelope = 0.0;         // fast follower, for the gate
    double noteLevel = 0.0;             // peak level of the note, held through the sustain
    bool gateOpen = false;
    int belowCount = 0;

    // Sound 1.1.
    double quickEnvelope = 0.0;         // follows the input's level closely
    double quietest[2] = {};            // its lowest in this and the last 12 ms: a pick rises faster than strings beat
    int quietTime = 0;
    double pickLevel = 0.0;             // the level of the newest pick, still being measured
    int levelTime = 0, levelSkip = 0;   // samples left to measure it, and to wait for the old note to clear
    double notePeak = 0.0, lastPeak = 0.0, slowEnvelope = 0.0;
    int sinceRise = 0, sincePick = 0;       // samples since anything grew louder, and since a real pick
    double rawPeak = 0.0;                   // the loudest sample of this pick
    int hushed = 0;                         // samples since a faded string suddenly went quiet
    double clickLow[2] = {}, clickQuick = 0.0, clickSlow = 0.0, clickPeak = 0.0;   // the treble burst of a pick
    bool handedOver = false;                // the bow has taken the note over from the guitar
    double hold = 0.0, directGain = 0.0;    // how much of the held string, and of the guitar's own, is heard
    bool fading = false;                    // the input went quiet by itself, not by a hand on the strings
    bool mayFall = true;                    // whether this pick may also lower the held level   // sound 1.2: how loud this note's pick was, and the one before
    double glideFrom = 0.0, glidePosition = 1.0;

    double dcCoefficient = 0.995;

    // Nylon: the guitar body between driver and string, and the breathing of acoustic feedback.
    Biquad body[4];
    double nylonAmount = 0.0;           // 0 = steel, 1 = nylon, smoothed so switching doesn't click
    double breathTarget = 0.0, breath = 0.0;
    int breathCounter = 0;
    unsigned int randomState = 12345u;

    std::atomic<float> displayFrequency { 0.0f }, displayEnvelope { 0.0f };
    std::atomic<bool> displaySounding { false };
};
