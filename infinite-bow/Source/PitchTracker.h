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
