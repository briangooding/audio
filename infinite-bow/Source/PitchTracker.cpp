#include "PitchTracker.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    constexpr double pi = 3.14159265358979323846;

    /** Below this the cumulative-mean difference counts as a clear pitch (YIN's threshold). */
    constexpr float clearThreshold = 0.15f;

    /** If nothing passes clearThreshold, the best dip is still accepted below this. */
    constexpr float acceptThreshold = 0.30f;

    /** Quieter frames than this (RMS) are treated as silence. */
    constexpr float silenceRms = 1.0e-4f;

    // Sound 1.1: partials this far under the strongest one (amplitude) don't count as a note.
    constexpr double weakPartial = 0.12;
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
    while (ringSize < std::max (window + maxLag + 2, spectrumSize + 2))
        ringSize <<= 1;

    ring.assign ((size_t) ringSize, 0.0f);
    ringMask = ringSize - 1;
    frame.assign ((size_t) (window + maxLag + 1), 0.0f);
    difference.assign ((size_t) (maxLag + 2), 0.0f);

    spectrumRe.assign ((size_t) spectrumSize, 0.0);
    spectrumIm.assign ((size_t) spectrumSize, 0.0);
    spectrumWindow.resize ((size_t) spectrumSize);
    for (int i = 0; i < spectrumSize; ++i)
        spectrumWindow[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * pi * i / spectrumSize);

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
    partialCount = steadyFrames = unclearFrames = framesHeard = 0;
    lastEstimate = falseEstimate = 0.0f;
    severalStrings = false;
    lastLook = 0;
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
        steadyFrames = unclearFrames = framesHeard = 0;
        falseEstimate = 0.0f;
        severalStrings = false;
        lastLook = 0;
        return;
    }

    ++framesHeard;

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

    if (best < 0 && ! chordAware)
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
        if (chordAware)
        {
            ++steadyFrames;      // beating strings are clear now and then: still the same sound
            chordFrame();
        }
        return;
    }

    if (octaveAware && 2 * best + 2 < maxLag)
    {
        // The first dip can be the second harmonic's. The string's own is an octave
        // lower if that fits clearly better and a tone really sounds there.
        int lower = 2 * best;
        for (int lag = 2 * best - 2; lag <= 2 * best + 2; ++lag)
            if (difference[(size_t) lag] < difference[(size_t) lower])
                lower = lag;

        const double hz = analysisRate / best;
        if (difference[(size_t) lower] < 0.6f * difference[(size_t) best] && levelAt (0.5 * hz) > 0.06 * levelAt (hz))
            best = lower;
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

    if (chordAware)
    {
        ++steadyFrames;
        if (lastEstimate <= 0.0f || std::abs (std::log2 (estimate / lastEstimate)) > 0.04f)
            steadyFrames = lastLook = 0;
        lastEstimate = estimate;

        // Two notes a fifth apart repeat together an octave under the lower one: a
        // clear period, but no string sounds it.
        bool real = fundamentalPresent (estimate);

        // Two notes close together average out to a pitch between them. Only a long
        // look can tell, so wait until the whole of it is this one sound.
        const int longLook = spectrumSize / hop + 2;
        if (falseEstimate > 0.0f && std::abs (std::log2 (estimate / falseEstimate)) > 0.04f)
            falseEstimate = 0.0f;
        const bool look = severalStrings ? framesHeard % 2 == 0 : steadyFrames >= longLook && steadyFrames - lastLook >= 8;
        if (real && look)
        {
            lastLook = steadyFrames;
            takeSpectrum();
            if (partialNear (estimate, 40.0) || (partialNear (2.0 * estimate, 40.0) && partialNear (3.0 * estimate, 40.0)))
            {
                falseEstimate = 0.0f;
                severalStrings = false;
            }
            else
            {
                falseEstimate = estimate;
                severalStrings = true;
                unclearFrames = std::max (unclearFrames, longLook + 3 - (longLook + 3) % 4 - 1);   // no need to wait again
            }
        }
        real = real && falseEstimate <= 0.0f && ! severalStrings;

        if (! real)
        {
            chordFrame();
            return;
        }
        unclearFrames = 0;
    }

    accept (estimate);
}

void PitchTracker::accept (float estimate) noexcept
{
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

//==============================================================================
// Sound 1.1: several strings at once.

double PitchTracker::levelAt (double hz) const noexcept
{
    const int n = window + maxLag;
    const double w = 2.0 * pi * hz / analysisRate;
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = 2.0 * pi * i / (n - 1);
        const double x = (0.42 - 0.5 * std::cos (t) + 0.08 * std::cos (2.0 * t)) * frame[(size_t) i];
        re += x * std::cos (w * i);
        im += x * std::sin (w * i);
    }
    return std::sqrt (re * re + im * im);
}

bool PitchTracker::fundamentalPresent (double hz) const noexcept
{
    // The level of the first seven harmonics over the frame, with a Blackman window
    // (its side lobes are low enough to see a missing one beside a strong one).
    const int n = window + maxLag;
    double level[8] = {}, strongest = 0.0;

    for (int h = 1; h <= 7 && h * hz < 2300.0; ++h)
    {
        const double w = 2.0 * pi * h * hz / analysisRate;
        const double turnRe = std::cos (w), turnIm = std::sin (w);
        const double slow = 2.0 * pi / (n - 1);
        const double slowRe = std::cos (slow), slowIm = std::sin (slow);
        double re = 1.0, im = 0.0, cr = 1.0, ci = 0.0, sumRe = 0.0, sumIm = 0.0;

        for (int i = 0; i < n; ++i)
        {
            const double taper = 0.42 - 0.5 * cr + 0.08 * (2.0 * cr * cr - 1.0);
            const double x = taper * frame[(size_t) i];
            sumRe += x * re;
            sumIm += x * im;
            const double r = re * turnRe - im * turnIm;
            im = re * turnIm + im * turnRe;
            re = r;
            const double c = cr * slowRe - ci * slowIm;
            ci = cr * slowIm + ci * slowRe;
            cr = c;
        }

        level[h] = std::sqrt (sumRe * sumRe + sumIm * sumIm);
        strongest = std::max (strongest, level[h]);
    }

    if (level[1] > 0.03 * strongest)
        return true;

    // A pickup near the bridge can hear very little of a low string's fundamental,
    // but then nearly all its other harmonics are there.
    int present = 0;
    for (int h = 2; h <= 7; ++h)
        present += level[h] > 0.03 * strongest ? 1 : 0;
    return present >= 5;
}

void PitchTracker::takeSpectrum() noexcept
{
    // A windowed FFT of the last 170 ms, then its peaks.
    int read = (writePosition - spectrumSize) & ringMask;
    for (int i = 0, j = 0; i < spectrumSize; ++i)
    {
        spectrumRe[(size_t) j] = ring[(size_t) read] * spectrumWindow[(size_t) i];   // bit-reversed order
        spectrumIm[(size_t) j] = 0.0;
        read = (read + 1) & ringMask;
        int bit = spectrumSize >> 1;
        while ((j & bit) != 0) { j ^= bit; bit >>= 1; }
        j |= bit;
    }

    for (int size = 2; size <= spectrumSize; size <<= 1)
    {
        const int half = size / 2;
        const double turnRe = std::cos (2.0 * pi / size), turnIm = -std::sin (2.0 * pi / size);
        for (int start = 0; start < spectrumSize; start += size)
        {
            double wr = 1.0, wi = 0.0;
            for (int k = start; k < start + half; ++k)
            {
                auto& ar = spectrumRe[(size_t) k];        auto& ai = spectrumIm[(size_t) k];
                auto& br = spectrumRe[(size_t) (k + half)]; auto& bi = spectrumIm[(size_t) (k + half)];
                const double tr = br * wr - bi * wi, ti = br * wi + bi * wr;
                br = ar - tr; bi = ai - ti;
                ar += tr;     ai += ti;
                const double next = wr * turnRe - wi * turnIm;
                wi = wr * turnIm + wi * turnRe;
                wr = next;
            }
        }
    }

    const double binHz = analysisRate / spectrumSize;
    const int top = std::min (spectrumSize / 2 - 2, (int) (2400.0 / binHz));
    auto& power = spectrumRe;   // reused: |X| of each bin
    for (int k = 0; k <= top + 1; ++k)
        power[(size_t) k] = std::sqrt (spectrumRe[(size_t) k] * spectrumRe[(size_t) k] + spectrumIm[(size_t) k] * spectrumIm[(size_t) k]);

    double strongest = 0.0;
    for (int k = 2; k <= top; ++k)
        strongest = std::max (strongest, power[(size_t) k]);

    partialCount = 0;
    for (int k = (int) (0.9 * minFrequency / binHz); k <= top && partialCount < maxPartials; ++k)
    {
        const double l = power[(size_t) (k - 1)], c = power[(size_t) k], r = power[(size_t) (k + 1)];
        if (c > weakPartial * 0.3 * strongest && c >= l && c > r)
        {
            const double a = std::log (l + 1.0e-20), b = std::log (c + 1.0e-20), d = std::log (r + 1.0e-20);
            const double curve = a - 2.0 * b + d;
            const double shift = curve < -1.0e-9 ? std::clamp (0.5 * (a - d) / curve, -0.5, 0.5) : 0.0;
            partials[partialCount++] = { (k + shift) * binHz, c / strongest };
        }
    }
}

bool PitchTracker::partialNear (double hz, double cents) const noexcept
{
    for (int i = 0; i < partialCount; ++i)
        if (std::abs (1200.0 * std::log2 (partials[i].hz / hz)) < cents)
            return true;
    return false;
}

void PitchTracker::chordFrame() noexcept
{
    // Unclear for a moment is normal (a pick, a string being let go): hold the last
    // note. Unclear for as long as the long look lasts means several strings.
    ++unclearFrames;
    const int longLook = spectrumSize / hop + 1;

    if (unclearFrames < longLook || framesHeard < longLook || unclearFrames % 4 != 0)
        return;

    takeSpectrum();
    severalStrings = true;       // from here, a clear pitch has to show in the long look too

    // The note being bowed is still one of them: stay on it.
    if (frequency > 0.0f)
        for (int i = 0; i < partialCount; ++i)
            if (partials[i].level > (octaveAware ? 0.0 : weakPartial) && std::abs (1200.0 * std::log2 (partials[i].hz / frequency)) < 35.0)
            {
                voiced = true;
                ++detections;
                return;
            }

    // One string whose fundamental has died away sooner than its harmonics is still that note.
    if (octaveAware && frequency > 0.0f && partialNear (2.0 * frequency, 40.0) && partialNear (3.0 * frequency, 40.0))
    {
        voiced = true;
        ++detections;
        return;
    }

    // Otherwise the lowest note that is really there.
    for (int i = 0; i < partialCount; ++i)
        if (partials[i].level > weakPartial && partials[i].hz >= minFrequency && partials[i].hz <= maxFrequency)
        {
            historySize = 0;
            const double hz = partials[i].hz;
            const bool octaveUp = octaveAware && 0.5 * hz >= minFrequency && partialNear (0.5 * hz, 35.0) && partialNear (1.5 * hz, 35.0);
            accept ((float) (octaveUp ? 0.5 * hz : hz));
            return;
        }
}
