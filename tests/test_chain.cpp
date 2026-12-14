#include "../Source/dsp/Chain.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

static int failures = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++failures; }

static float rnd() { return 2.0f * (float) std::rand() / (float) RAND_MAX - 1.0f; }

// peak of the last half second of a sine after it has gone through the chain
static float tonePeak (double sr, double freq, float amp, const fl::Params& p)
{
    fl::Chain c; c.setParams (p); c.prepare (sr);
    std::vector<float> x ((size_t) sr);
    for (size_t i = 0; i < x.size(); ++i) x[i] = amp * (float) std::sin (2 * fl::kPi * freq * i / sr);
    c.process (x.data(), x.data(), (int) x.size());
    float pk = 0;
    for (size_t i = x.size() / 2; i < x.size(); ++i) pk = std::max (pk, std::abs (x[i]));
    return pk;
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        fl::Chain c; c.prepare (sr);
        std::vector<float> l ((size_t) sr / 2, 0.0f), r = l;
        c.process (l.data(), r.data(), (int) l.size());
        bool silent = true;
        for (float v : l) silent = silent && std::abs (v) < 1.0e-6f;
        check (silent, "silence in, silence out");

        // long stress run with every control jumping
        bool finite = true; float pk = 0;
        for (int block = 0; block < 2000; ++block)
        {
            fl::Params p;
            auto u = [] { return 0.5f * (rnd() + 1.0f); };
            p.inputDb = 24 * rnd(); p.outputDb = 24 * rnd();
            p.clean = 10 * u(); p.bite = 10 * u(); p.squeeze = 10 * u(); p.grit = 10 * u();
            p.slapMs = 60 + 120 * u(); p.slapLevel = u(); p.plateSec = 0.5f + 2.5f * u(); p.plateLevel = u();
            c.setParams (p);
            float a[256], b[256];
            for (int i = 0; i < 256; ++i) { a[i] = rnd(); b[i] = rnd(); }
            c.process (a, b, 256);
            for (int i = 0; i < 256; ++i)
            {
                finite = finite && std::isfinite (a[i]) && std::isfinite (b[i]);
                pk = std::max ({ pk, std::abs (a[i]), std::abs (b[i]) });
            }
        }
        check (finite, "stress run stays finite");
        check (pk <= 0.8913f, "limiter holds -1 dBFS");
    }

    fl::Params p;
    check (tonePeak (48000, 40, 0.1f, p) < 0.4f * tonePeak (48000, 1000, 0.1f, p), "low cut removes rumble");

    fl::Params by; by.bypass = true;
    check (std::abs (tonePeak (48000, 1000, 0.5f, by) - 0.5f) < 1.0e-4f, "bypass passes the input unchanged");

    fl::Params hard = p, soft = p; hard.squeeze = 10; soft.squeeze = 0;
    const float rHard = tonePeak (48000, 1000, 0.5f, hard) / tonePeak (48000, 1000, 0.05f, hard);
    const float rSoft = tonePeak (48000, 1000, 0.5f, soft) / tonePeak (48000, 1000, 0.05f, soft);
    check (rHard < 0.6f * rSoft, "Squeeze reduces dynamic range");

    for (const auto& pr : fl::kPresets)
    {
        fl::Params q { 0, pr.clean, pr.bite, pr.squeeze, pr.grit, pr.slapMs, pr.slapLevel, pr.plateSec, pr.plateLevel, 0, false };
        const float out = tonePeak (48000, 440, 0.25f, q);
        std::printf ("      %-11s -12 dBFS tone comes out at %.1f dBFS\n", pr.name, fl::gainToDb (out));
        check (out > 0.05f && out <= 0.8913f, "preset level is sensible");
    }
    return failures == 0 ? 0 : 1;
}
