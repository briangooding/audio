#pragma once

#include <vector>

/** Finds the pitch of a monophonic input (one guitar string at a time) with
    the YIN method.

    Why YIN: it is accurate to a fraction of a cent on clean string tones,
    rarely jumps an octave, and also says how sure it is, which lets the
    plugin ignore pick noise and chords instead of retuning to them.

    To keep it cheap the input is low-passed and decimated to about 12 kHz
    first; guitar fundamentals stay well below that band (60 Hz - 1.5 kHz). */
class PitchTracker
{
public:
    static constexpr float minFrequency = 60.0f;
    static constexpr float maxFrequency = 1500.0f;

    void prepare (double sampleRate);
    void reset();

    /** Sound 1.1: only names a pitch that is really in the input. YIN finds the
        period two notes share, which is often a note nobody played, so each
        result is checked against the spectrum; when several strings ring it
        keeps the current note if that is one of them, else takes the lowest.
        Off, the tracker works exactly as in sound 1.0. */
    void setChordAware (bool on) noexcept { chordAware = on; }

    /** Sound 1.2: a string whose second harmonic is louder than its fundamental is still heard at its own pitch. */
    void setOctaveAware (bool on) noexcept { octaveAware = on; }

    /** Feeds one input sample. Returns true when a new analysis has run. */
    bool push (float sample) noexcept;

    /** Most recent stable pitch in Hz, or 0 if there has been none since reset(). */
    float getFrequency() const noexcept { return frequency; }

    /** True if the latest analysis found a clear pitch. */
    bool isVoiced() const noexcept { return voiced; }

    /** Counts clear detections, so callers can tell a fresh one from an old one. */
    int getDetectionCount() const noexcept { return detections; }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setLowPass (double sampleRate, double cutoff, double q);
        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1 = z2 = 0; }
    };

    void analyse() noexcept;
    void accept (float estimate) noexcept;

    // Sound 1.1.
    bool fundamentalPresent (double hz) const noexcept;
    double levelAt (double hz) const noexcept;
    void takeSpectrum() noexcept;
    bool partialNear (double hz, double cents) const noexcept;
    void chordFrame() noexcept;

    static constexpr int spectrumSize = 2048;      // about 170 ms: long enough to tell a low third apart
    static constexpr int maxPartials = 24;
    struct Partial { double hz = 0.0; double level = 0.0; };

    bool chordAware = false;
    bool octaveAware = false;
    std::vector<double> spectrumRe, spectrumIm, spectrumWindow;
    Partial partials[maxPartials];
    int partialCount = 0;
    int steadyFrames = 0, unclearFrames = 0, framesHeard = 0, lastLook = 0;
    bool severalStrings = false;
    float lastEstimate = 0.0f;
    float falseEstimate = 0.0f;                    // a pitch the long look found nobody playing

    Biquad antiAlias[2];
    int decimation = 4, decimationCounter = 0;
    double analysisRate = 12000.0;

    int window = 512, maxLag = 200, minLag = 8, hop = 128;
    std::vector<float> ring, frame, difference;
    int ringMask = 0, writePosition = 0, hopCounter = 0, filled = 0;

    float history[3] = {};
    int historySize = 0, unvoicedRun = 0;

    float frequency = 0.0f;
    bool voiced = false;
    int detections = 0;
};
