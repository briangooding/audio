#include "PitchTracker.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double pi = 3.14159265358979323846;

    /** Below this the cumulative-mean difference counts as a clear pitch (YIN's threshold). */
    constexpr float clearThreshold = 0.15f;

    /** If nothing passes clearThreshold, the best dip is still accepted below this. */
    constexpr float acceptThreshold = 0.30f;

    /** Quieter frames than this (RMS) are treated as silence. */
    constexpr float silenceRms = 1.0e-4f;
}

void PitchTracker::Biquad::setLowPass (double sampleRate, double cutoff, double q)
{
    // RBJ cookbook low-pass.
    const double w = 2.0 * pi * cutoff / sampleRate;
    const double alpha = std::sin (w) / (2.0 * q);
    const double c = std::cos (w);
    const double a0 = 1.0 + alpha;

    b0 = (1.0 - c) * 0.5 / a0;
    b1 = (1.0 - c) / a0;
    b2 = b0;
    a1 = -2.0 * c / a0;
    a2 = (1.0 - alpha) / a0;
}

void PitchTracker::prepare (double sampleRate)
{
    decimation = std::max (1, (int) std::lround (sampleRate / 12000.0));
    analysisRate = sampleRate / decimation;

    // Fourth-order Butterworth well below the decimated Nyquist frequency.
    const double cutoff = std::min (2500.0, analysisRate * 0.4);
    antiAlias[0].setLowPass (sampleRate, cutoff, 0.5411961);
    antiAlias[1].setLowPass (sampleRate, cutoff, 1.3065630);

    window = (int) std::lround (analysisRate * 0.043);                 // about 43 ms
    maxLag = (int) std::ceil (analysisRate / minFrequency) + 1;
    minLag = std::max (2, (int) std::floor (analysisRate / maxFrequency));
    hop = std::max (32, (int) std::lround (analysisRate * 0.0107));    // about 11 ms

    int ringSize = 1;
    while (ringSize < window + maxLag + 2)
        ringSize <<= 1;

    ring.assign ((size_t) ringSize, 0.0f);
    ringMask = ringSize - 1;
    frame.assign ((size_t) (window + maxLag + 1), 0.0f);
    difference.assign ((size_t) (maxLag + 2), 0.0f);

    reset();
}

void PitchTracker::reset()
{
    for (auto& f : antiAlias)
        f.reset();

    std::fill (ring.begin(), ring.end(), 0.0f);
    decimationCounter = writePosition = hopCounter = filled = 0;
    historySize = unvoicedRun = 0;
    frequency = 0.0f;
    voiced = false;
    detections = 0;
}

bool PitchTracker::push (float sample) noexcept
{
    double x = sample;
    for (auto& f : antiAlias)
        x = f.process (x);

    if (++decimationCounter < decimation)
        return false;

    decimationCounter = 0;
    ring[(size_t) writePosition] = (float) x;
    writePosition = (writePosition + 1) & ringMask;
    filled = std::min (filled + 1, ringMask + 1);

    if (++hopCounter < hop)
        return false;

    hopCounter = 0;

    if (filled < window + maxLag)
        return false;

    analyse();
    return true;
}

void PitchTracker::analyse() noexcept
{
    const int frameSize = window + maxLag;

    // Oldest sample first.
    int read = (writePosition - frameSize) & ringMask;
    double energy = 0.0;

    for (int i = 0; i < frameSize; ++i)
    {
        frame[(size_t) i] = ring[(size_t) read];
        read = (read + 1) & ringMask;
    }

    for (int i = 0; i < window; ++i)
        energy += (double) frame[(size_t) i] * frame[(size_t) i];

    voiced = false;

    if (std::sqrt (energy / window) < silenceRms)
    {
        if (++unvoicedRun >= 3)
            historySize = 0;
        return;
    }

    // Difference function and its cumulative-mean normalisation.
    difference[0] = 1.0f;
    double runningSum = 0.0;

    for (int lag = 1; lag <= maxLag; ++lag)
    {
        double sum = 0.0;
        const float* a = frame.data();
        const float* b = frame.data() + lag;

        for (int i = 0; i < window; ++i)
        {
            const double d = (double) a[i] - b[i];
            sum += d * d;
        }

        runningSum += sum;
        difference[(size_t) lag] = runningSum > 0.0 ? (float) (sum * lag / runningSum) : 1.0f;
    }

    // First dip under the threshold, followed down to its bottom.
    int best = -1;

    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        if (difference[(size_t) lag] < clearThreshold)
        {
            while (lag + 1 <= maxLag && difference[(size_t) (lag + 1)] < difference[(size_t) lag])
                ++lag;

            best = lag;
            break;
        }
    }

    if (best < 0)
    {
        int lowest = minLag;
        for (int lag = minLag + 1; lag <= maxLag; ++lag)
            if (difference[(size_t) lag] < difference[(size_t) lowest])
                lowest = lag;

        if (difference[(size_t) lowest] < acceptThreshold)
            best = lowest;
    }

    if (best < 0 || best >= maxLag)
    {
        if (++unvoicedRun >= 3)
            historySize = 0;
        return;
    }

    // Parabolic interpolation between the neighbouring lags.
    double lag = best;
    {
        const double l = difference[(size_t) (best - 1)];
        const double c = difference[(size_t) best];
        const double r = difference[(size_t) (best + 1)];
        const double denominator = l - 2.0 * c + r;

        if (std::abs (denominator) > 1.0e-12)
            lag += std::clamp (0.5 * (l - r) / denominator, -0.5, 0.5);
    }

    const float estimate = (float) (analysisRate / lag);

    if (estimate < minFrequency * 0.97f || estimate > maxFrequency * 1.03f)
        return;

    voiced = true;
    unvoicedRun = 0;
    ++detections;

    // Median of the last three detections removes single-frame octave slips;
    // with fewer than three (a fresh note) the newest is used straight away.
    if (historySize < 3)
    {
        history[historySize++] = estimate;
        frequency = estimate;
    }
    else
    {
        history[0] = history[1];
        history[1] = history[2];
        history[2] = estimate;

        float sorted[3] = { history[0], history[1], history[2] };
        std::sort (sorted, sorted + 3);
        frequency = sorted[1];
    }
}
