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

    // Sound 1.2. The recordings (University of Iowa guitar) wander far more as a note dies away;
    // a string that is kept going is steadier, so these are set by hand, not fitted.
    constexpr double driftCents = 0.15, wanderBase = 0.03, wanderPerOctave = 0.05, brightEdge = 4500.0, listenTime = 0.08, bloomDb = 15.0;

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
    harmonics.clear();

    stage = Stage::idle;
    envelope = attackPhase = 0.0;
    logFrequency = targetLogFrequency = 0.0;
    hasPitch = false;
    detectionsAtGateOpen = 0;
    inputEnvelope = noteLevel = 0.0;
    gateOpen = false;
    belowCount = 0;
    quickEnvelope = quietest[0] = quietest[1] = pickLevel = notePeak = lastPeak = slowEnvelope = hold = directGain = 0.0;
    clickLow[0] = clickLow[1] = clickQuick = clickSlow = clickPeak = rawPeak = 0.0;
    hushed = 0;
    handedOver = false;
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

double BowEngine::naturalString (double x, double frequency, double pickPosition, double brightness,
                                 double fundamentalMix, double octaveMix) noexcept
{
    auto& h = harmonics;
    constexpr int count = Harmonics::count;

    if (h.tick == 0)
    {
        const double dt = Harmonics::tickLength / sampleRate;
        h.sinceNote += dt;

        // The whole string's pitch is never quite still.
        if (--h.driftTime <= 0)
        {
            h.driftTime = (int) ((0.25 + 0.25 * std::abs (h.noise())) / dt);
            h.driftTo = driftCents * h.noise();
        }
        h.drift += (h.driftTo - h.drift) * (1.0 - std::exp (-dt / 0.25));

        // Listen to the string while it rings on its own, then hold what was heard.
        const bool listening = h.sinceNote > 0.02 && h.sinceNote < 0.4;
        const double catchUp = 1.0 - std::exp (-dt / 0.03);
        const double settled = 1.0 - std::exp (-std::max (0.0, h.sinceNote - 0.25) / 0.9);    // the pick's tone gives way to the bow's

        // Feedback: a little more comes back on every trip, so the note grows by itself, slowly
        // at first, then quickly, until the driver has no more to give. A new note
        // on a string that is already singing starts part of the way there.
        const double growth = (1.6 + 1.6 * settings.intensity) * (settings.nylon ? 0.75 : 1.0);
        if (h.sinceNote < 0.06)
            h.bloom += (std::min (h.bloom, 0.55) - h.bloom) * catchUp;
        else
            h.bloom += growth * h.bloom * (1.0 - h.bloom) * dt * 1.5;
        h.bloom = std::clamp (h.bloom, 0.03, 1.0);
        const double tilt = (settings.nylon ? 15.0 : 13.0) - 8.0 * brightness;                // dB per octave

        // Placement and Strings color the guitar's own tone too, measured from where the
        // controls start (Placement 65%, steel), which leaves that tone as it is.
        constexpr double homePlacement = 0.65;
        const double away = homePlacement - settings.placement;
        const double color = away * (away > 0.0 ? 9.0 : 14.0) - (settings.nylon ? 5.0 : 0.0);      // dB per octave
        const double homePick = 0.06 + 0.24 * homePlacement;
        const auto combAt = [] (double n, double at) { return std::max (0.3, std::abs (std::sin (pi * n * at))) / std::max (0.3, std::sin (pi * at)); };
        const bool colored = settings.nylon || std::abs (away) > 1.0e-4;
        double wanted[count] = {};
        double power = 1.0e-12;

        const double listen = std::clamp (14.0 / frequency, listenTime, 0.13);          // low notes take longer to read
        double reference = 1.0e-9, strongest = 0.0;
        int strongestIndex = -1;
        for (int k = 0; k < count; ++k)
            reference += h.one[k].level * h.one[k].level;
        reference = std::sqrt (reference);

        for (int k = 0; k < count; ++k)
        {
            auto& o = h.one[k];
            const double n = k + 1.0;
            const double real = 2.0 * std::hypot (o.zRe[2], o.zIm[2]);
            const double f = frequency * n;
            const bool fits = f < std::min (12000.0, 0.42 * sampleRate);

            if (listening)
                o.level += (real - o.level) * catchUp;

            // Fall into step with the real string before anything is heard; never after, or the
            // attack would waver. What was heard so far turns with it, so nothing jumps.
            double behind = std::atan2 (o.zIm[2], o.zRe[2]);
            const double moved = std::remainder (behind - o.lastBehind, 2.0 * pi);
            if (hold < 0.02)
            {
                const double c = std::cos (behind), d = std::sin (behind);
                const double re = o.re * c - o.im * d;
                o.im = o.re * d + o.im * c;
                o.re = re;
                for (int p = 0; p < 3; ++p)
                {
                    const double zr = o.zRe[p] * c + o.zIm[p] * d;
                    o.zIm[p] = o.zIm[p] * c - o.zRe[p] * d;
                    o.zRe[p] = zr;
                }
                behind = 0.0;
            }

            // One fine correction for the whole string, from the strongest low harmonic: how
            // fast it runs ahead of us is exactly how far out of tune we are.
            // Thick strings' harmonics disagree, so one of them leads for the whole note.
            if (k < 4 && (h.inTune ? k == h.leader : real > strongest))
            {
                strongest = real;
                strongestIndex = k;
            }
            o.ahead += (moved / dt / (2.0 * pi * f) - o.ahead) * (1.0 - std::exp (-dt / 0.02));
            o.lastBehind = behind;
            o.turned = h.sinceNote < 0.45 * listen ? 0.0 : o.turned + moved;     // over the clean part of the wait

            // What a magnet that keeps feeding the string settles on.
            const double comb = std::max (0.3, std::abs (std::sin (pi * n * pickPosition))) / std::max (0.3, std::sin (pi * pickPosition));
            const double airy = f / (brightEdge * (0.5 + brightness));
            const double steady = std::pow (10.0, -tilt * std::log2 (n) * (1.0 - 0.3 * h.bloom) / 20.0) * comb / (1.0 + airy * airy);
            // Never far more than the bow could hold, and never a harmonic the guitar didn't have.
            const double own = std::clamp (o.level / reference, steady * 0.0005, steady * 6.0);
            const double keep = 1.0 - 0.3 * settled;
            const double lost = 1.0 / (1.0 + 0.5 * settled * airy * airy);
            // The harmonics bloom after the note does, the higher the later.
            const double late = smoothStep (h.bloom * 1.6 - 0.1 * std::min (n, 7.0));
            const double open = n < 1.5 ? 1.0 : 1.0 + (0.9 + 2.2 * settings.intensity) * late;
            double a = fits ? std::pow (own, keep) * std::pow (steady, 1.0 - keep) * lost * open : 0.0;

            if (colored)
                a *= std::pow (10.0, color * std::log2 (n) / 20.0) * combAt (n, pickPosition) / combAt (n, homePick);

            if (--o.wanderTime <= 0)
            {
                o.wanderTime = (int) ((0.12 + 0.35 * std::abs (h.noise())) / dt);
                o.wanderTo = (wanderBase + wanderPerOctave * std::log2 (n)) * h.noise();
            }
            o.wander += (o.wanderTo - o.wander) * (1.0 - std::exp (-dt / 0.18));
            wanted[k] = a;

            // Next steps of the oscillator.
            const double w = 2.0 * pi * f * (1.0 + h.fine) * std::exp2 (h.drift / 1200.0) / sampleRate;
            o.stepRe = std::cos (w);
            o.stepIm = std::sin (w);
            const double size = 1.5 - 0.5 * (o.re * o.re + o.im * o.im);
            o.re *= size;
            o.im *= size;
        }

        if (strongestIndex >= 0 && strongest > 0.25 * h.one[strongestIndex].level && strongest > 0.02 * reference)
        {
            // Listen first, then set the pitch once, before the bow is heard. After the attack, vibrato comes through.
            const double ahead = h.one[strongestIndex].ahead;
            if (! h.inTune && h.sinceNote > listen)
            {
                const double seconds = h.sinceNote - 0.45 * listen;
                h.fine = std::clamp (h.fine + h.one[strongestIndex].turned / (2.0 * pi * frequency * (strongestIndex + 1) * seconds), -0.03, 0.03);
                h.settleTime = 0.09;
                h.leader = strongestIndex;
                h.inTune = true;
            }
            else if (h.inTune && (h.settleTime -= dt) < 0.0)
                h.fine = std::clamp (h.fine + ahead * (1.0 - std::exp (-dt / (h.sinceNote > 0.35 ? 0.05 : 0.1))), -0.03, 0.03);
        }

        // Harmonic: over to the string's own octave, its even harmonics.
        double mixed[count], most = 0.0;
        for (int k = 0; k < count; ++k)
        {
            const bool even = (k & 1) == 1;
            const double up = even ? octaveMix * wanted[k / 2] : 0.0;
            mixed[k] = std::hypot (fundamentalMix * wanted[k], up);
            power += 0.5 * mixed[k] * mixed[k];
            most += mixed[k];
        }

        // As loud as before, but a bright pick's harmonics, all in step, don't spike.
        const double louder = std::pow (10.0, (bloomDb * (0.6 + 0.4 * settings.intensity)) * smoothStep (h.bloom) / 20.0 - 0.2);     // starts under the pick
        const double norm = std::min (1.0 / std::sqrt (power), 2.1 / most);
        for (int k = 0; k < count; ++k)
        {
            auto& o = h.one[k];
            o.heard += (mixed[k] * norm * louder * std::pow (10.0, o.wander / 20.0) - o.heard) * catchUp;
        }
    }
    h.tick = (h.tick + 1) % Harmonics::tickLength;

    const double listenPole = 1.0 - std::exp (-2.0 * pi * std::min (18.0, 0.16 * frequency) / sampleRate);
    double y = 0.0;
    for (auto& o : h.one)
    {
        const double re = o.re * o.stepRe - o.im * o.stepIm;
        o.im = o.re * o.stepIm + o.im * o.stepRe;
        o.re = re;
        y += o.heard * o.re;

        double a = x * o.re, b = -x * o.im;
        for (int p = 0; p < 3; ++p)
        {
            o.zRe[p] += (a - o.zRe[p]) * listenPole;
            o.zIm[p] += (b - o.zIm[p]) * listenPole;
            a = o.zRe[p];
            b = o.zIm[p];
        }
    }

    // A string swings unevenly past a magnet, more the harder it is driven.
    const double bend = 0.03 + 0.07 * settings.intensity;
    const double z = y + bend * (y * y - 1.0) / (1.0 + 0.1 * y * y);

    // The amplifier runs out of room as the note grows: warmer and brighter, not just louder.
    const double room = 4.5 - 1.5 * settings.intensity;
    return room * std::tanh (z / room);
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
    const bool natural = s.sound >= 2;                               // sound 1.2
    tracker.setChordAware (expressive);
    tracker.setOctaveAware (natural);
    const double quickRelease = timeCoefficient (25.0, sampleRate);
    const double levelMove = timeCoefficient (15.0, sampleRate);
    const double slowMove = timeCoefficient (120.0, sampleRate);
    const double follow = timeCoefficient (10.0, sampleRate);
    const double clickMove = 1.0 - std::exp (-2.0 * pi * 2500.0 / sampleRate);
    const double clickRelease = timeCoefficient (8.0, sampleRate);
    const double letGo = timeCoefficient (4.0, sampleRate);
    const double takeOver = timeCoefficient (std::clamp (0.25 * (double) s.swellMs, 15.0, 400.0), sampleRate);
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
                notePeak = lastPeak = 0.0;
                slowEnvelope = 0.0;
            }
        }
        else
        {
            belowCount = inputEnvelope < closeThreshold ? belowCount + 1 : 0;

            // A string that fades by itself keeps singing for a while; one that is muted
            // drops at once, and the note ends as it always did.
            if (belowCount == 1)
                fading = natural && slowEnvelope < 2.5 * inputEnvelope;
            // A hand on strings that had already faded: a sudden drop, not one of their beats.
            hushed = fading && belowCount > 0 && quickEnvelope < 0.12 * slowEnvelope ? hushed + 1 : 0;
            if (hushed > (int) (0.04 * sampleRate))
                fading = false;
            if (belowCount > (fading ? (int) (8.0 * sampleRate) : closeDelay))
                gateOpen = false;

            if (! expressive)
                noteLevel += (inputEnvelope - noteLevel) * (inputEnvelope > noteLevel ? levelAttack : levelRelease);
        }

        if (expressive)
        {
            // Each pick sets the level the bow then holds, so a soft note after a loud
            // one stays soft. A pick is a clear rise in level (or a new pitch, below).
            quickEnvelope += (magnitude - quickEnvelope) * (magnitude > quickEnvelope ? envAttack : quickRelease);
            slowEnvelope += (quickEnvelope - slowEnvelope) * slowMove;     // strings beat: a pick has to rise over this too
            if (natural)
            {
                // The click of a pick: a burst of treble, which a ringing string doesn't make.
                const double t1 = x - clickLow[0];
                clickLow[0] += t1 * clickMove;
                const double t2 = t1 - clickLow[1];
                clickLow[1] += t2 * clickMove;
                const double treble = std::abs (t2);
                clickQuick += (treble - clickQuick) * (treble > clickQuick ? envAttack : clickRelease);
                const bool click = clickQuick > 1.9 * clickSlow + 0.02 * threshold && clickQuick > 0.05 * clickPeak && sincePick > (int) (0.06 * sampleRate);
                clickSlow += (clickQuick - clickSlow) * slowMove;
                if (click && gateOpen)
                {
                    sincePick = 0;
                    lastPeak = std::max (notePeak, 0.3 * lastPeak);
                    notePeak = quickEnvelope;
                    clickPeak = clickQuick;
                    rawPeak = 0.0;
                    mayFall = mayFall && levelSkip > 0;
                    handedOver = false;
                    levelTime = (int) (0.04 * sampleRate);
                    levelSkip = 0;
                    pickLevel = quickEnvelope;
                }
                if (sincePick < (int) (0.02 * sampleRate))
                    clickPeak = std::max (clickPeak, clickQuick);
            }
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
                const bool risen = quickEnvelope > 1.9 * slowEnvelope;
                if (risen && quickEnvelope > 0.05 * std::max (notePeak, lastPeak))
                    sinceRise = 0;

                // Only a pick nearly as loud as the last one starts the note again. Anything
                // smaller is a finger or the string itself: the bow plays on.
                if (! natural || (risen && quickEnvelope > (sincePick < (int) (0.25 * sampleRate) ? 1.5 : 0.9) * notePeak
                                  && sincePick > (int) (0.06 * sampleRate)))
                {
                    pickLevel = quickEnvelope;
                    levelTime = (int) (0.04 * sampleRate);
                    lastPeak = std::max (notePeak, 0.3 * lastPeak);
                    notePeak = quickEnvelope;
                    sincePick = 0;
                    rawPeak = 0.0;
                    mayFall = ! natural || stage == Stage::idle || (mayFall && levelSkip > 0);    // the same note, picked again, plays on
                    levelSkip = 0;
                    handedOver = false;                             // the string is the guitar's again until its pitch is known
                }
            }

            ++sinceRise;
            ++sincePick;
            if (sincePick < (int) (0.08 * sampleRate))
                rawPeak = std::max (rawPeak, magnitude);          // this pick alone, without what the followers still hold of the last
            if (sincePick < (int) (0.05 * sampleRate))
                notePeak = std::max (notePeak, quickEnvelope);

            if (levelSkip > 0)
            {
                if (--levelSkip == 0)
                {
                    pickLevel = quickEnvelope;
                    if (natural && sincePick < (int) (0.2 * sampleRate))
                        pickLevel = std::max (std::min (pickLevel, rawPeak), 0.85 * std::min (notePeak, rawPeak));     // as hard as it was picked, however fast it fades
                }
            }
            else if (levelTime > 0)
            {
                --levelTime;
                pickLevel = std::max (pickLevel, quickEnvelope);
                if (mayFall || pickLevel > noteLevel)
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

            if (natural && hasPitch && stage != Stage::idle)
            {
                // As a string dies away, one of its harmonics can outlast the note itself, and faint
                // noises can seem like notes. Neither is a new note unless it is about as loud.
                const double jump = targetLogFrequency - previousTarget;
                const double size = std::abs (jump);
                const bool harmonic = std::abs (size - 1.0) < 0.05 || std::abs (size - 1.585) < 0.05 || std::abs (size - 2.0) < 0.05;
                const bool correcting = jump < 0.0 && harmonics.sinceNote < 0.4;     // the first look can be an octave high
                const bool picked = sincePick < (int) (0.3 * sampleRate) && notePeak > 0.12 * lastPeak;
                const bool struck = picked || sinceRise < (int) (0.3 * sampleRate);
                if (size > 0.04 && ((harmonic && ! picked && ! correcting) || (size > 1.05 && ! struck) || quickEnvelope < 0.03 * notePeak || (! struck && quickEnvelope < 0.03 * lastPeak)))
                    targetLogFrequency = previousTarget;
            }

            if (expressive && hasPitch && std::abs (targetLogFrequency - previousTarget) > 0.04)
            {
                // A new note, by pick or by finger. By now the old one has mostly left the
                // input's level too; let it clear, then measure.
                glideFrom = logFrequency;
                glidePosition = 0.0;
                const bool pickedNow = std::min (sincePick, sinceRise) < (int) (0.25 * sampleRate);
                const bool slide = ! natural || ! pickedNow;                 // a picked note starts on its pitch; a slur slides to it
                if (! slide)
                {
                    logFrequency = targetLogFrequency;
                    glidePosition = 1.0;
                }
                harmonics.sinceNote = slide ? -0.001 * s.glideMs : 0.0;
                if (! pickedNow)
                    notePeak = quickEnvelope;
                harmonics.fine = 0.0;
                harmonics.inTune = false;
                mayFall = true;
                if (levelTime == 0 || natural)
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

            // Let the pick speak first, and look at the new note only, not at what is left of the old.
            if (sincePick > (int) (0.075 * sampleRate))
                handedOver = handedOver || harmonics.inTune || sincePick > (int) (0.3 * sampleRate);

            if (stage == Stage::idle || stage == Stage::release)
            {
                if (stage == Stage::idle)
                {
                    fundamental.clear();
                    octave.clear();
                    harmonics.clear();
                    harmonics.sinceNote = 0.0;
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
        {
            // Vibrato and bends come through; the few cents a tracker hunts by don't.
            double step = targetLogFrequency - logFrequency;
            if (natural)
            {
                const double still = 25.0 / 1200.0;                // finer than this is the harmonics' own tuning
                step = std::abs (step) < still ? 0.0 : step - std::copysign (still, step);
            }
            logFrequency += step * follow;
        }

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
            if (natural)
                directGain += ((gateOpen ? 1.0 : 0.0) - directGain) * letGo;
            out[i] = natural ? (float) (directGain * x) : 0.0f;
            continue;
        }

        // The string, driven by the bow and lightly by the guitar itself.
        const double frequency = std::min (std::exp2 (logFrequency), maxFrequency * 0.5);

        if (natural)
        {
            const double held = naturalString (gateOpen ? x : 0.0, frequency, pickPosition, brightness, fundamentalMix, octaveMix);
            // The pick is the guitar's own. The bow lets the old note go at once, then takes over
            // from the string as it starts to fade, as one sound, never two notes together.
            const double wantedHold = handedOver ? 1.0 : 0.0;
            hold += (wantedHold - hold) * (handedOver ? takeOver : letGo);
            const double bowed = envelope * hold;
            // On a new note after a held one, Swell starts again from the guitar's own level.
            directGain += ((gateOpen ? std::sqrt (std::max (0.0, 1.0 - bowed * bowed)) : 0.0) - directGain) * letGo;
            out[i] = (float) (held * bowed * noteLevel * level + directGain * x);
            continue;
        }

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

    displayFrequency = hasPitch ? (float) (std::exp2 (logFrequency) * (natural ? 1.0 + harmonics.fine : 1.0)) : 0.0f;
    displayEnvelope = (float) envelope;
    displaySounding = stage != Stage::idle;
}
