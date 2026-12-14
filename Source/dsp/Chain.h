// Frontline vocal chain. Plain C++17, no framework, so it can be tested alone.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace fl {

constexpr double kPi = 3.14159265358979323846;
inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }
inline float timeCoeff (double seconds, double sr) { return (float) std::exp (-1.0 / (seconds * sr)); }

struct Params {
    float inputDb = 0, clean = 4, bite = 5.5f, squeeze = 6, grit = 3.5f;   // knobs are 0..10
    float slapMs = 105, slapLevel = 0.22f, plateSec = 1.3f, plateLevel = 0.18f;
    float outputDb = 0;
    bool  bypass = false;
};

// RBJ cookbook biquad, transposed direct form II
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float process (float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set (double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = float (B0 / A0); b1 = float (B1 / A0); b2 = float (B2 / A0);
        a1 = float (A1 / A0); a2 = float (A2 / A0);
    }
    void highPass (double sr, double f, double q = 0.707) {
        const double w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak (double sr, double f, double q, double db) {
        const double A = std::pow (10.0, db / 40), w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void highShelf (double sr, double f, double db) {
        const double A = std::pow (10.0, db / 40), w = 2 * kPi * f / sr, c = std::cos (w),
                     k = 2 * std::sqrt (A) * std::sin (w) / std::sqrt (2.0);
        set (A * ((A + 1) + (A - 1) * c + k), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - k),
             (A + 1) - (A - 1) * c + k, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - k);
    }
};

// Tanh saturation with antiderivative anti-aliasing (adds no block latency)
struct Saturator {
    double prevX = 0;
    static double integral (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2 * a)) - std::log (2.0); }
    float process (float in, float drive) {
        const double x = (double) in * drive, d = x - prevX;
        const double y = std::abs (d) < 1.0e-4 ? std::tanh (0.5 * (x + prevX)) : (integral (x) - integral (prevX)) / d;
        prevX = x;
        return float (y / drive);   // unity gain for quiet signals
    }
    void reset() { prevX = 0; }
};

struct Delay {
    std::vector<float> buf; size_t pos = 0;
    void prepare (size_t n) { buf.assign (std::max<size_t> (n, 2), 0.0f); pos = 0; }
    float read (float samples) const {
        const float n = (float) buf.size();
        float r = (float) pos - std::clamp (samples, 1.0f, n - 2);
        if (r < 0) r += n;
        const size_t i = (size_t) r % buf.size();
        const float frac = r - std::floor (r);
        return buf[i] + frac * (buf[(i + 1) % buf.size()] - buf[i]);
    }
    void write (float x) { buf[pos] = x; pos = (pos + 1) % buf.size(); }
};

// Four-line feedback delay network with input diffusion, voiced as a short plate
struct Plate {
    static constexpr int N = 4;
    std::array<Delay, N> line; std::array<Delay, 2> diff;
    std::array<float, N> len {}, gain {}, lp {};
    std::array<float, 2> diffLen {};
    double sr = 48000;
    void prepare (double s) {
        sr = s;
        const double ms[N] = { 29.7, 37.1, 41.1, 43.7 }, dms[2] = { 5.0, 1.7 };
        for (int i = 0; i < N; ++i) { len[i] = float (ms[i] * sr / 1000); line[i].prepare ((size_t) len[i] + 4); }
        for (int i = 0; i < 2; ++i) { diffLen[i] = float (dms[i] * sr / 1000); diff[i].prepare ((size_t) diffLen[i] + 4); }
        lp.fill (0); setDecay (1.3f);
    }
    void setDecay (float rt60) {
        for (int i = 0; i < N; ++i) gain[i] = (float) std::pow (10.0, -3.0 * len[i] / (sr * rt60));
    }
    void process (float in, float& left, float& right) {
        for (int i = 0; i < 2; ++i) {
            const float d = diff[i].read (diffLen[i]), v = in + 0.6f * d;
            diff[i].write (v); in = d - 0.6f * v;
        }
        std::array<float, N> o;
        for (int i = 0; i < N; ++i) { lp[i] += 0.55f * (line[i].read (len[i]) - lp[i]); o[i] = lp[i] * gain[i]; }
        const float s = 0.5f * (o[0] + o[1] + o[2] + o[3]);   // Householder feedback
        for (int i = 0; i < N; ++i) line[i].write (in + o[i] - s);
        left  = 0.5f * (o[0] + o[2]);
        right = 0.5f * (o[1] + o[3]);
    }
};

class Chain {
public:
    void prepare (double sampleRate) {
        sr = sampleRate;
        for (auto& c : ch) { c = Channel(); }
        slap.prepare ((size_t) (0.2 * sr) + 4);
        plate.prepare (sr);
        slapHp.highPass (sr, 200); slapHp.reset(); slapLp = 0;
        envGate = envComp = envEss = 0; gateGain = 1; limGain = 1;
        cur = target; wet = target.bypass ? 0.0f : 1.0f;
        counter = 0; update();
    }
    void setParams (const Params& p) { target = p; }

    // r may equal l for mono
    void process (float* l, float* r, int numSamples) {
        const bool stereo = l != r;
        const float smooth = 1.0f - timeCoeff (0.02, sr);
        for (int n = 0; n < numSamples; ++n) {
            if (counter == 0) { glide(); update(); }
            counter = (counter + 1) % 32;

            const float dryL = l[n], dryR = r[n];
            float x[2] = { dryL * inGain, dryR * inGain };

            // 1. character first
            for (int c = 0; c < 2; ++c) {
                const float s = ch[c].sat.process (x[c], drive);
                x[c] += gritMix * (s - x[c]);
            }
            // 2. gentle expander, before the compressor can lift the noise floor
            const float level = std::max (std::abs (x[0]), std::abs (x[1]));
            follow (envGate, level, aGate, rGate);
            const float under = std::min (0.0f, gainToDb (envGate) + 55.0f);   // threshold -55 dBFS
            gateGain += smooth * (dbToGain (std::max (under, -12.0f)) - gateGain);
            // 3. corrective EQ and de-esser
            float ess[2];
            for (int c = 0; c < 2; ++c) {
                x[c] = ch[c].mud.process (ch[c].hp.process (x[c] * gateGain));
                ess[c] = ch[c].essBand.process (x[c]);
            }
            follow (envEss, std::max (std::abs (ess[0]), std::abs (ess[1])), aEss, rEss);
            const float essOver = std::max (0.0f, gainToDb (envEss) + 28.0f);
            const float essCut = 1.0f - dbToGain (-std::min (6.0f, essOver * 0.6f));
            for (int c = 0; c < 2; ++c) x[c] -= essCut * ess[c];
            // 4. compressor
            follow (envComp, std::max (std::abs (x[0]), std::abs (x[1])), aComp, rComp);
            const float over = std::max (0.0f, gainToDb (envComp) - threshDb);
            const float g = dbToGain (-over * (1.0f - 1.0f / ratio)) * makeup;
            // 5. tonal EQ
            for (int c = 0; c < 2; ++c)
                x[c] = ch[c].air.process (ch[c].presence.process (ch[c].body.process (x[c] * g)));
            // 6. space, in parallel so the dry voice stays intact
            const float mono = 0.5f * (x[0] + x[1]);
            slapLp += 0.45f * (slapHp.process (slap.read (slapSamples)) - slapLp);
            slap.write (mono);
            float pl = 0, pr = 0;
            plate.process (mono, pl, pr);
            x[0] += cur.slapLevel * slapLp + cur.plateLevel * pl;
            x[1] += cur.slapLevel * slapLp + cur.plateLevel * (stereo ? pr : pl);
            // 7. output and sample-peak limiter at -1 dBFS
            x[0] *= outGain; x[1] *= outGain;
            const float pk = std::max (std::abs (x[0]), std::abs (x[1]));
            const float need = pk > ceiling ? ceiling / pk : 1.0f;
            limGain = need < limGain ? need : need + rLim * (limGain - need);
            x[0] *= limGain; x[1] *= limGain;

            wet += smooth * ((target.bypass ? 0.0f : 1.0f) - wet);
            l[n] = dryL + wet * (x[0] - dryL);
            if (stereo) r[n] = dryR + wet * (x[1] - dryR);
        }
    }

private:
    struct Channel { Saturator sat; Biquad hp, mud, essBand, body, presence, air; };

    static void follow (float& env, float in, float a, float r) { env = in + (in > env ? a : r) * (env - in); }

    void glide() {
        const float k = 0.06f;   // about 10 ms at 48 kHz
        auto g = [k] (float& c, float t) { c += k * (t - c); };
        g (cur.inputDb, target.inputDb); g (cur.clean, target.clean); g (cur.bite, target.bite);
        g (cur.squeeze, target.squeeze); g (cur.grit, target.grit); g (cur.slapMs, target.slapMs);
        g (cur.slapLevel, target.slapLevel); g (cur.plateSec, target.plateSec);
        g (cur.plateLevel, target.plateLevel); g (cur.outputDb, target.outputDb);
    }

    void update() {
        const float clean = cur.clean / 10, bite = cur.bite / 10, sq = cur.squeeze / 10, grit = cur.grit / 10;
        inGain = dbToGain (cur.inputDb); outGain = dbToGain (cur.outputDb);
        drive = 1.0f + 5.0f * grit; gritMix = grit;
        const double nyq = 0.45 * sr;
        for (auto& c : ch) {
            c.hp.highPass (sr, 80.0 + 50.0 * clean);
            c.mud.peak (sr, 300, 1.2, -6.0 * clean);
            const double w = 2 * kPi * 6500 / sr, al = std::sin (w) / (2 * 1.4);
            c.essBand.set (al, 0, -al, 1 + al, -2 * std::cos (w), 1 - al);
            c.body.peak (sr, 150, 0.8, 1.5);
            c.presence.peak (sr, 4000, 0.9, 5.0 * bite);
            c.air.highShelf (sr, std::min (11000.0, nyq), 3.0 * bite);
        }
        threshDb = -10.0f - 18.0f * sq; ratio = 1.0f + 3.5f * sq; makeup = dbToGain (7.0f * sq);
        aComp = timeCoeff (0.008, sr); rComp = timeCoeff (0.12, sr);
        aGate = timeCoeff (0.001, sr); rGate = timeCoeff (0.15, sr);
        aEss  = timeCoeff (0.001, sr); rEss  = timeCoeff (0.06, sr);
        rLim  = timeCoeff (0.08, sr);
        slapSamples = float (cur.slapMs * sr / 1000);
        plate.setDecay (cur.plateSec);
    }

    double sr = 48000;
    Params target, cur;
    std::array<Channel, 2> ch;
    Delay slap; Plate plate; Biquad slapHp;
    float slapLp = 0, slapSamples = 0, inGain = 1, outGain = 1, drive = 1, gritMix = 0;
    float envGate = 0, envComp = 0, envEss = 0, gateGain = 1, limGain = 1, wet = 1;
    float threshDb = -20, ratio = 4, makeup = 1;
    float aComp = 0, rComp = 0, aGate = 0, rGate = 0, aEss = 0, rEss = 0, rLim = 0;
    const float ceiling = 0.891251f;
    int counter = 0;
};

struct Preset { const char* name; float clean, bite, squeeze, grit, slapMs, slapLevel, plateSec, plateLevel; };
inline constexpr std::array<Preset, 4> kPresets {{
    { "Verse Grit", 4.0f, 5.5f, 6.0f, 3.5f, 105, 0.22f, 1.3f, 0.18f },
    { "Big Chorus", 4.0f, 6.0f, 7.0f, 4.5f, 130, 0.28f, 2.0f, 0.30f },
    { "Clean Lead", 3.5f, 4.5f, 4.5f, 1.0f,  95, 0.12f, 1.4f, 0.16f },
    { "Live Safe",  5.0f, 2.5f, 3.0f, 2.0f,  90, 0.10f, 0.9f, 0.08f },
}};

} // namespace fl
