// Writes raw float demo files: g++ -O2 -std=c++17 demo.cpp -o demo && ./demo <folder>
#include "../Source/PercEngine.h"
#include <cstdio>
#include <string>

static const double sr = 48000.0;
static double hzOf (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

static void save (const std::string& path, std::vector<float>& x)
{
    float peak = 1e-6f;
    for (float v : x) peak = std::max (peak, std::fabs (v));
    for (float& v : x) v *= 0.89f / peak;
    if (FILE* f = std::fopen (path.c_str(), "wb")) { std::fwrite (x.data(), 4, x.size(), f); std::fclose (f); }
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const int steps[] = { 0, 0, 4, 7, 0, 7 };
    const float vel[] = { .9f, .4f, .65f, .8f, .4f, 1.f };
    const double when[] = { 0, .25, .5, .75, 1.0, 1.25 };

    for (bool east : { false, true })
    {
        std::vector<float> out;
        double t = 0.1;
        for (const auto& in : pw::library())
        {
            if (in.eastern != east) continue;
            // Each instrument is set to the same loudness before it plays.
            std::vector<float> one;
            for (int i = 0; i < 6; ++i)
                pw::strike (one, (size_t) (when[i] * sr), sr, in, hzOf (in.note + steps[i]), vel[i]);
            float peak = 1e-6f;
            for (float v : one) peak = std::max (peak, std::fabs (v));
            const size_t at = (size_t) (t * sr);
            if (out.size() < at + one.size()) out.resize (at + one.size(), 0.0f);
            for (size_t n = 0; n < one.size(); ++n) out[at + n] += one[n] * 0.7f / peak;
            t += 3.0;
        }
        save (dir + (east ? "/eastern.f32" : "/western.f32"), out);
    }

    auto find = [] (const std::string& n) -> const pw::Instrument&
    {
        for (const auto& in : pw::library()) if (n == in.name) return in;
        return pw::library().front();
    };
    const char* pairs[][2] = { { "Marimba", "Saron" }, { "Timpani", "Tabla" }, { "Woodblock", "Taiko" } };
    std::vector<float> out;
    double t = 0.1;
    for (auto& p : pairs)
    {
        const auto& a = find (p[0]);
        const auto& b = find (p[1]);
        for (int i = 0; i < 5; ++i, t += 0.8)
        {
            const float m = i / 4.0f;
            pw::strike (out, (size_t) (t * sr), sr, pw::morph (a, b, m),
                        hzOf (a.note + (b.note - a.note) * m), 0.85f);
        }
        t += 2.0;
    }
    save (dir + "/morph.f32", out);
}
