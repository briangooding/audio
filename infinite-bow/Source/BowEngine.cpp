#include "BowEngine.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace
{
    constexpr double pi = 3.14159265358979323846;

    double timeCoefficient (double milliseconds, double sampleRate)
    {
        if (milliseconds <= 0.0)
            return 1.0;

        return 1.0 - std::exp (-1000.0 / (milliseconds * sampleRate));
    }

    double smoothStep (double x)
    {
        x = std::clamp (x, 0.0, 1.0);
        return x * x * (3.0 - 2.0 * x);
    }

    /** Phase of the attack that gives this envelope level, so a note picked
        again during its release swells on from where it is. */
    double inverseSmoothStep (double y)
    {
        double low = 0.0, high = 1.0;
        for (int i = 0; i < 20; ++i)
        {
            const double mid = 0.5 * (low + high);
            (smoothStep (mid) < y ? low : high) = mid;
        }
        return 0.5 * (low + high);
    }

    /** How bright the string is, 0..1: brighter towards the bridge and when driven harder. */
    double brightnessFor (const BowSettings& s)
    {
        return std::clamp (0.1 + 0.45 * (1.0 - s.placement) + 0.45 * s.intensity, 0.0, 1.0);
    }
}

//==============================================================================
void BowEngine::Biquad::setPeak (double sampleRate, double frequency, double q, double gainDb)
{
    // RBJ cookbook peaking filter.
    const double a = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * frequency / sampleRate;
    const double alpha = std::sin (w) / (2.0 * q);
    const double c = std::cos (w);
    const double a0 = 1.0 + alpha / a;

    b0 = (1.0 + alpha * a) / a0;
    b1 = -2.0 * c / a0;
    b2 = (1.0 - alpha * a) / a0;
    a1 = -2.0 * c / a0;
    a2 = (1.0 - alpha / a) / a0;
}

void BowEngine::Biquad::setHighShelf (double sampleRate, double frequency, double gainDb)
{
    // RBJ cookbook high shelf, slope 1.
    const double a = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * frequency / sampleRate;
    const double c = std::cos (w);
    const double alpha = std::sin (w) / 2.0 * std::sqrt (2.0);
    const double root = 2.0 * std::sqrt (a) * alpha;
    const double a0 = (a + 1.0) - (a - 1.0) * c + root;

    b0 = a * ((a + 1.0) + (a - 1.0) * c + root) / a0;
    b1 = -2.0 * a * ((a - 1.0) + (a + 1.0) * c) / a0;
    b2 = a * ((a + 1.0) + (a - 1.0) * c - root) / a0;
    a1 = 2.0 * ((a - 1.0) - (a + 1.0) * c) / a0;
    a2 = ((a + 1.0) - (a - 1.0) * c - root) / a0;
}

//==============================================================================
void BowEngine::StringLoop::prepare (int maxDelay)
{
    int size = 1;
    while (size < maxDelay + 8)
        size <<= 1;

    buffer.assign ((size_t) size, 0.0f);
    mask = size - 1;
    clear();
}

void BowEngine::StringLoop::clear() noexcept
{
    std::fill (buffer.begin(), buffer.end(), 0.0f);
    writePosition = 0;
    lowPass = dcIn = dcOut = 0.0;
    meanSquare = 0.0;
    normGain = 1.0;
}

float BowEngine::StringLoop::read (double delay) const noexcept
{
    delay = std::max (2.0, delay);
    const int whole = (int) delay;
    const double d = delay - (whole - 1);   // position between the four points, in [1, 2)

    const auto at = [this] (int samplesBack) { return buffer[(size_t) ((writePosition - samplesBack) & mask)]; };
    const double x0 = at (whole - 1), x1 = at (whole), x2 = at (whole + 1), x3 = at (whole + 2);

    const double h0 = -(d - 1.0) * (d - 2.0) * (d - 3.0) / 6.0;
    const double h1 = d * (d - 2.0) * (d - 3.0) * 0.5;
    const double h2 = -d * (d - 1.0) * (d - 3.0) * 0.5;
    const double h3 = d * (d - 1.0) * (d - 2.0) / 6.0;

    return (float) (h0 * x0 + h1 * x1 + h2 * x2 + h3 * x3);
}

float BowEngine::StringLoop::tick (float excitation, double delay, double damping, double dcCoefficient,
                                   double gain, double drive) noexcept
{
    const double fromString = read (delay);

    // Energy lost along the string: more at high frequencies.
    lowPass = (1.0 - damping) * fromString + damping * lowPass;

    // Keeps the loop centred.
    const double centred = lowPass - dcIn + dcCoefficient * dcOut;
    dcIn = lowPass;
    dcOut = centred;

    // The driver gives back a little more than was lost; the limiter stops the
    // growth at a steady level, as the real device's amplifier does.
    const double driven = std::tanh (drive * gain * centred) / drive;

    const float written = (float) driven + excitation;
    buffer[(size_t) writePosition] = written;
    writePosition = (writePosition + 1) & mask;
    return written;
}

//==============================================================================
void BowEngine::prepare (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    tracker.prepare (sampleRate);

    // Longest loop: the lowest note the tracker accepts.
    const int maxDelay = (int) std::ceil (sampleRate / (PitchTracker::minFrequency * 0.9)) + 8;
    fundamental.prepare (maxDelay);
    octave.prepare (maxDelay);

    dcCoefficient = std::exp (-2.0 * pi * 15.0 / sampleRate);

    // A classical guitar body: air resonance, two top-plate modes, and the
    // treble the wood soaks up.
    body[0].setPeak (sampleRate, 98.0, 3.0, 6.0);
    body[1].setPeak (sampleRate, 205.0, 2.5, 4.5);
    body[2].setPeak (sampleRate, 410.0, 2.0, 3.0);
    body[3].setHighShelf (sampleRate, 1600.0, -12.0);

    reset();
}

void BowEngine::reset()
{
    tracker.reset();
    fundamental.clear();
    octave.clear();

    stage = Stage::idle;
    envelope = attackPhase = 0.0;
    logFrequency = targetLogFrequency = 0.0;
    hasPitch = false;
    detectionsAtGateOpen = 0;
    inputEnvelope = noteLevel = 0.0;
    gateOpen = false;
    belowCount = 0;
    quickEnvelope = quietest[0] = quietest[1] = pickLevel = 0.0;
    quietTime = 0;
    levelTime = levelSkip = 0;
    glideFrom = 0.0;
    glidePosition = 1.0;

    for (auto& f : body)
        f.reset();
    nylonAmount = settings.nylon ? 1.0 : 0.0;
    breath = breathTarget = 0.0;
    breathCounter = 0;

    displayFrequency = 0.0f;
    displayEnvelope = 0.0f;
    displaySounding = false;
}

BowEngine::LoopTuning BowEngine::tuneLoop (double frequency, double damping) const noexcept
{
    // The loop's filters delay (low-pass) and advance (DC blocker) the signal a
    // little; the delay line is shortened or lengthened by exactly that so the
    // string plays in tune, and the gain is set to make up their loss.
    const double w = 2.0 * pi * frequency / sampleRate;
    const std::complex<double> z1 = std::polar (1.0, -w);
    const auto lowPass = (1.0 - damping) / (1.0 - damping * z1);
    const auto dcBlock = (1.0 - z1) / (1.0 - dcCoefficient * z1);
    const auto response = lowPass * dcBlock;

    LoopTuning t;
    t.delay = (2.0 * pi + std::arg (response)) / w;
    t.gain = 1.0 / std::max (1.0e-6, std::abs (response));
    return t;
}

float BowEngine::renderString (StringLoop& s, float excitation, double frequency, double damping,
                               double growth, double drive, double pickPosition) noexcept
{
    const auto tuning = tuneLoop (frequency, damping);
    const float written = s.tick (excitation, tuning.delay, damping, dcCoefficient,
                                  tuning.gain * (1.0 + growth), drive);

    // Where along the string the sound is taken from: the string's motion at
    // that point is the travelling wave minus its reflection one fraction of
    // a period later, which cancels the harmonics that have a node there.
    const double period = sampleRate / frequency;
    const float picked = written - s.read (pickPosition * period + 1.0);

    // Hold the string at a steady loudness so Placement changes only the tone.
    const double msCoefficient = timeCoefficient (40.0, sampleRate);
    s.meanSquare += ((double) picked * picked - s.meanSquare) * msCoefficient;
    const double wantedGain = std::min (300.0, 1.0 / std::sqrt (s.meanSquare + 1.0e-12));
    s.normGain += (wantedGain - s.normGain) * timeCoefficient (15.0, sampleRate);

    return (float) (picked * s.normGain);
}

void BowEngine::process (const float* in, float* out, int numSamples) noexcept
{
    const BowSettings s = settings;

    const double threshold = std::pow (10.0, s.sensitivityDb / 20.0);
    const double closeThreshold = threshold * 0.5;                    // 6 dB of hysteresis
    const int closeDelay = (int) (0.12 * sampleRate);

    const double envAttack = timeCoefficient (1.0, sampleRate);
    const double envRelease = timeCoefficient (60.0, sampleRate);
    const double levelAttack = timeCoefficient (5.0, sampleRate);
    const double levelRelease = timeCoefficient (60000.0, sampleRate);   // the bow holds the level
    const double glide = timeCoefficient (s.glideMs, sampleRate);
    const double attackStep = 1.0 / std::max (1.0, s.swellMs * 0.001 * sampleRate);
    const double releaseMultiplier = std::exp (std::log (0.001) / std::max (1.0, s.releaseMs * 0.001 * sampleRate));

    // Nylon strings: darker and driven more gently.
    const double brightness = brightnessFor (s);
    const double harmonicsKept = (2.0 + 10.0 * brightness) * (s.nylon ? 0.3 : 1.0);    // damping cutoff, in harmonics
    const double growth = (0.01 + 0.05 * s.intensity) * (s.nylon ? 0.6 : 1.0);          // extra gain per trip round the loop
    const double drive = s.nylon ? 1.0 + 1.5 * s.intensity : 1.0 + 3.0 * s.intensity;
    const double nylonTarget = s.nylon ? 1.0 : 0.0;
    const double nylonStep = timeCoefficient (30.0, sampleRate);
    const double breathSmoothing = timeCoefficient (90.0, sampleRate);
    const int breathInterval = std::max (1, (int) (sampleRate / 8.0));
    const double breathDepth = 0.12 - 0.06 * s.intensity;           // a firmer drive is steadier
    const double pickPosition = 0.06 + 0.24 * s.placement;           // fraction of the string from the bridge
    const double injection = 0.02 + 0.06 * s.intensity;
    const double level = (0.6 + 0.8 * s.intensity) * 0.70710678;    // unit-RMS string -> note's peak level
    const double fundamentalMix = std::cos (s.harmonic * pi * 0.5);
    const double octaveMix = std::sin (s.harmonic * pi * 0.5);
    const double maxFrequency = sampleRate * 0.2;

    // Sound 1.1.
    const bool expressive = s.sound >= 1;
    tracker.setChordAware (expressive);
    const double quickRelease = timeCoefficient (25.0, sampleRate);
    const double levelMove = timeCoefficient (15.0, sampleRate);
    const double follow = timeCoefficient (10.0, sampleRate);
    const double glideStep = s.glideMs > 0.0f ? 1000.0 / (s.glideMs * sampleRate) : 1.0;

    for (int i = 0; i < numSamples; ++i)
    {
        const float x = in[i];
        const double magnitude = std::abs ((double) x);

        // Input level and the gate that starts and ends notes.
        inputEnvelope += (magnitude - inputEnvelope) * (magnitude > inputEnvelope ? envAttack : envRelease);

        if (! gateOpen)
        {
            if (inputEnvelope > threshold)
            {
                gateOpen = true;
                belowCount = 0;
                detectionsAtGateOpen = tracker.getDetectionCount();
                noteLevel = inputEnvelope;
            }
        }
        else
        {
            belowCount = inputEnvelope < closeThreshold ? belowCount + 1 : 0;

            if (belowCount > closeDelay)
                gateOpen = false;

            if (! expressive)
                noteLevel += (inputEnvelope - noteLevel) * (inputEnvelope > noteLevel ? levelAttack : levelRelease);
        }

        if (expressive)
        {
            // Each pick sets the level the bow then holds, so a soft note after a loud
            // one stays soft. A pick is a clear rise in level (or a new pitch, below).
            quickEnvelope += (magnitude - quickEnvelope) * (magnitude > quickEnvelope ? envAttack : quickRelease);
            quietest[0] = std::min (quietest[0], quickEnvelope);
            if (--quietTime <= 0)
            {
                quietTime = (int) (0.012 * sampleRate);
                quietest[1] = quietest[0];
                quietest[0] = quickEnvelope;
            }

            if (gateOpen && quickEnvelope > threshold && quickEnvelope > 2.0 * std::min (quietest[0], quietest[1]))
            {
                quietest[0] = quietest[1] = quickEnvelope;
                pickLevel = quickEnvelope;
                levelTime = (int) (0.04 * sampleRate);
                levelSkip = 0;
            }

            if (levelSkip > 0)
            {
                if (--levelSkip == 0)
                    pickLevel = quickEnvelope;
            }
            else if (levelTime > 0)
            {
                --levelTime;
                pickLevel = std::max (pickLevel, quickEnvelope);
                noteLevel += (pickLevel - noteLevel) * levelMove;
            }
            else if (gateOpen)
                noteLevel += (quickEnvelope - noteLevel) * (quickEnvelope > noteLevel ? levelAttack : levelRelease);
        }

        // Pitch.
        if (tracker.push (x) && tracker.isVoiced() && gateOpen
             && tracker.getDetectionCount() > detectionsAtGateOpen)
        {
            const double previousTarget = targetLogFrequency;
            targetLogFrequency = std::log2 (tracker.getFrequency());

            if (expressive && hasPitch && std::abs (targetLogFrequency - previousTarget) > 0.04)
            {
                // A new note, by pick or by finger. By now the old one has mostly left the
                // input's level too; let it clear, then measure.
                glideFrom = logFrequency;
                glidePosition = 0.0;
                if (levelTime == 0)
                {
                    levelSkip = (int) (0.03 * sampleRate);
                    levelTime = (int) (0.04 * sampleRate);
                }
            }

            if (stage == Stage::idle || ! hasPitch)
            {
                logFrequency = targetLogFrequency;
                glidePosition = 1.0;
            }

            hasPitch = true;

            if (stage == Stage::idle || stage == Stage::release)
            {
                if (stage == Stage::idle)
                {
                    fundamental.clear();
                    octave.clear();
                    envelope = 0.0;
                }

                attackPhase = inverseSmoothStep (envelope);
                stage = Stage::attack;
            }
        }

        if (! expressive)
            logFrequency += (targetLogFrequency - logFrequency) * glide;
        else if (glidePosition < 1.0)
        {
            // Glide is the whole time the slide takes, not a time constant.
            glidePosition = std::min (1.0, glidePosition + glideStep);
            logFrequency = glideFrom + (targetLogFrequency - glideFrom) * smoothStep (glidePosition);
        }
        else
            logFrequency += (targetLogFrequency - logFrequency) * follow;   // vibrato and bends

        // Envelope.
        switch (stage)
        {
            case Stage::attack:
                attackPhase += attackStep;
                envelope = smoothStep (attackPhase);
                if (attackPhase >= 1.0)
                    stage = Stage::sustain;
                if (! gateOpen)
                    stage = Stage::release;
                break;

            case Stage::sustain:
                if (! gateOpen)
                    stage = Stage::release;
                break;

            case Stage::release:
                envelope *= releaseMultiplier;
                if (envelope < 1.0e-4)
                {
                    envelope = 0.0;
                    stage = Stage::idle;
                    hasPitch = false;
                    fundamental.clear();
                    octave.clear();
                }
                break;

            case Stage::idle:
                break;
        }

        nylonAmount += (nylonTarget - nylonAmount) * nylonStep;

        if (stage == Stage::idle)
        {
            out[i] = 0.0f;
            continue;
        }

        // The string, driven by the bow and lightly by the guitar itself.
        const double frequency = std::min (std::exp2 (logFrequency), maxFrequency * 0.5);
        const double octaveFrequency = std::min (frequency * 2.0, maxFrequency);
        const float excitation = gateOpen ? (float) (x / std::max (inputEnvelope, 1.0e-4) * injection) : 0.0f;

        const double damping = std::exp (-2.0 * pi * std::min (frequency * harmonicsKept, sampleRate * 0.45) / sampleRate);
        const double octaveDamping = std::exp (-2.0 * pi * std::min (octaveFrequency * harmonicsKept, sampleRate * 0.45) / sampleRate);

        const float low = renderString (fundamental, excitation, frequency, damping, growth, drive, pickPosition);
        const float high = renderString (octave, excitation, octaveFrequency, octaveDamping, growth, drive, pickPosition);

        double voice = fundamentalMix * low + octaveMix * high;

        // Nylon: through the body, with a gently breathing level. The filters
        // always run, so switching mid-note only crossfades.
        double throughBody = voice;
        for (auto& f : body)
            throughBody = f.process (throughBody);

        if (--breathCounter <= 0)
        {
            breathCounter = breathInterval;
            randomState = randomState * 1664525u + 1013904223u;
            breathTarget = ((double) (randomState >> 8) / 16777216.0) * 2.0 - 1.0;
        }
        breath += (breathTarget - breath) * breathSmoothing;

        const double nylonVoice = throughBody * 0.62 * (1.0 + breathDepth * breath);
        voice += (nylonVoice - voice) * nylonAmount;

        out[i] = (float) (voice * envelope * noteLevel * level);
    }

    displayFrequency = hasPitch ? (float) std::exp2 (logFrequency) : 0.0f;
    displayEnvelope = (float) envelope;
    displaySounding = stage != Stage::idle;
}
