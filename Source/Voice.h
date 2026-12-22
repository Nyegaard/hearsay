#pragma once
// One throat. Every creature has the same few parts in its own sizes: something that buzzes, whistles or rings, breath,
// and a mouth (four resonances) that moves from vowel to vowel. Rendered at twice the sample rate.
#include "Village.h"
#include "Dsp.h"

namespace hs
{
constexpr double kPi = 3.14159265358979323846, kTwoPi = 2.0 * kPi;

struct Tone   // the knobs that shape every voice
{
    float breath = 0.4f, vibrato = 0.5f, glide = 0.4f, bright = 0.55f, human = 0.4f;
};

struct Formant { float f[4], a[4]; };
// a e i o u, then a closed mouth. Hz for a middle-sized throat; how strong each is
inline constexpr Formant kMouth[kVowels + 1] = {
    { { 730, 1150, 2550, 3500 }, { 1.f, 0.62f, 0.22f, 0.13f } }, { { 480, 1850, 2550, 3500 }, { 1.f, 0.42f, 0.26f, 0.14f } }, { { 300, 2250, 2950, 3600 }, { 1.f, 0.30f, 0.26f, 0.15f } },
    { { 480, 860, 2450, 3400 }, { 1.f, 0.56f, 0.12f, 0.08f } }, { { 330, 720, 2300, 3300 }, { 1.f, 0.40f, 0.08f, 0.06f } }, { { 250, 1050, 2200, 3200 }, { 1.f, 0.09f, 0.05f, 0.02f } } };

class Voice
{
public:
    Rng r;   // its own, so a song renders the same whatever the block size
    void prepare (double sampleRate) { sr = sampleRate * 2.0; kill(); for (auto& h : half) h.reset(); }

    void body (const Creature& c)   // who this throat belongs to
    {
        kind = c.kind; size = c.size; breath = c.breath; wobble = c.wobble; slide = c.slide; sharp = c.boldness;
        youth = std::clamp (1.f - c.age / 0.16f, 0.f, 1.f); elder = std::clamp ((c.age - 0.75f) / 0.25f, 0.f, 1.f);
    }
    void you() { kind = Singer; size = 0.5f; breath = 0.35f; wobble = 0.35f; slide = 0.25f; sharp = 0.5f; youth = elder = 0; }

    void noteOn (double midi, float velocity, const Note& n, bool first, const Tone& t)
    {
        target = midi; level = 0.25f + 0.75f * velocity * velocity;
        effort = velocity;
        const bool quiet = env < 0.02f;
        if (first || quiet) { pitch = midi - (kind == Whistler ? r.f (0.5f, 3.f) : r.f (0.f, 0.9f)) * (0.3f + slide) * t.glide * 1.6f; if (quiet) { vibFade = 0; } }
        glideCoef = coef (0.006 + 0.13 * slide * t.glide * (kind == Chimer ? 0.2 : 1.0));
        mouthTo = kind == Hummer ? kVowels : n.vowel; cons = kind == Hummer ? 0 : n.cons; consLeft = cons == 0 ? 0 : (int) (sr * (cons == 5 || cons == 6 ? 0.045 : cons == 7 ? 0.05 : 0.07));
        consLen = std::max (1, consLeft);
        held = true;
        attack = coef (kind == Croaker ? 0.006 : kind == Hummer ? 0.035 : 0.014 + 0.02 * (1.f - sharp)); release = coef (kind == Hummer ? 0.12 : kind == Whistler ? 0.045 : 0.07);
        if (kind == Chimer)
        {
            static constexpr double part[4] = { 1.0, 1.0031, 2.756, 5.404 }, much[4] = { 1.0, 0.45, 0.30, 0.16 };   // the second beats slowly against the first
            for (int k = 0; k < 4; ++k) { bell[(size_t) k] = std::min (1.5f, bell[(size_t) k] * 0.4f + (float) (level * much[k] * (k < 2 ? 1.0 : 0.3 + 0.7 * effort))); bellF[(size_t) k] = part[k]; }
        }
        vibRate = 4.6 + 1.6 * (1.0 - size) + r.f (-0.3f, 0.3f); wander = r.f (-1.f, 1.f) * 0.18f * t.human;
    }
    void noteOff() { held = false; }
    void kill() { env = env2 = 0; held = false; bell.fill (0); bellNow.fill (0); for (auto& x : ic1) x.fill (0); for (auto& x : ic2) x.fill (0); tilt = tilt2 = hiss = 0; loud = 0; }
    bool active() const { return held || env2 > 1e-4f || (kind == Chimer && bell[0] > 1e-4f); }
    float loudness() const { return loud; }
    double pitchNow() const { return pitch; }
    float mouthOpen() const { return std::clamp (loud * 2.5f, 0.f, 1.f); }

    // one sample at the ordinary rate. `bend`: semitones
    float process (const Tone& t, double bend)
    {
        const double a = step (t, bend), b = step (t, bend);
        const float y = half[0].process (a, b);
        loud += (std::abs (y) - loud) * (std::abs (y) > loud ? 0.004f : 0.0004f);
        return y;
    }

private:
    double coef (double seconds) const { return 1.0 - std::exp (-1.0 / (std::max (0.0005, seconds) * sr)); }

    double step (const Tone& t, double bend)
    {
        if ((count++ & 15) == 0) control (t, bend);
        env += (float) (((held ? 1.f : 0.f) - env) * (held ? attack : release));
        env2 += (env - env2) * (float) soft;                     // twice, so nothing starts or stops with a corner
        inc += incStep;
        phase += inc; if (phase >= 1.0) phase -= std::floor (phase);
        noise = (float) ((double) (r.next() >> 40) * (1.0 / 8388608.0) - 1.0);

        double y = 0;
        if (kind == Chimer)
        {
            for (size_t k = 0; k < 4; ++k)
            {
                const double w = inc * bellF[k];
                if (w > 0.45) continue;
                bellPh[k] += w; bellPh[k] -= std::floor (bellPh[k]);
                bellNow[k] += (bell[k] - bellNow[k]) * (float) soft * 1.5f;     // struck with something soft
                y += bellNow[k] * std::sin (kTwoPi * bellPh[k]); bell[k] *= bellDie[k];
            }
            return y * 0.32;
        }
        const float air = noise * breathNow;
        if (kind == Whistler)
        {
            hiss += (air - hiss) * 0.35f;
            const double s = std::sin (kTwoPi * phase);
            y = 0.62 * s + 0.07 * std::sin (2 * kTwoPi * phase) * effort + 0.05 * hiss * (1.0 + s);
            return y * env2 * level * 0.62;
        }
        // the buzz: a saw with its corner rounded off, dulled by how gently it is sung
        double saw = 2.0 * phase - 1.0 - blep (phase, inc);
        if (kind == Reed) { double p2 = phase + 0.31; p2 -= std::floor (p2); saw = 0.75 * (saw - (2.0 * p2 - 1.0 - blep (p2, inc))); }
        if (kind == Croaker)
        {
            flutter += flutterInc; flutter -= std::floor (flutter);
            const double open = 0.5 - 0.5 * std::cos (kTwoPi * flutter); saw *= 0.25 + 1.15 * open * open;
        }
        tilt += (float) ((saw - tilt) * tiltCoef); tilt2 += (float) ((tilt - tilt2) * tiltCoef2);
        const double pulse = 0.5 + 0.5 * std::cos (kTwoPi * phase);
        const double source = tilt2 * 1.25 + air * (0.35 + 0.65 * pulse) * 0.55 + burst();
        // the mouth
        for (size_t k = 0; k < 4; ++k)
        {
            g[k] += gStep[k]; amp[k] += ampStep[k];
            const double a1 = 1.0 / (1.0 + g[k] * (g[k] + damp[k])), a2 = g[k] * a1;
            const double v3 = source - ic2[0][k], v1 = a1 * ic1[0][k] + a2 * v3, v2 = ic2[0][k] + g[k] * v1;
            ic1[0][k] = 2 * v1 - ic1[0][k]; ic2[0][k] = 2 * v2 - ic2[0][k];
            y += v1 * damp[k] * amp[k] * (k & 1 ? -1.0 : 1.0);
        }
        y += tilt2 * chest;
        // some notes fall right on a resonance and others between two: a singer evens that out, and so does this
        size2 += (y * y - size2) * even;
        return y * env2 * level * gainFor * std::pow (size2 + 1e-5, -0.32);
    }

    double burst()   // b and d: a small pop as the lips open. h: breath first
    {
        if (consLeft <= 0) return 0;
        --consLeft;
        const double x = 1.0 - (double) consLeft / consLen;
        if (cons == 7) return noise * 0.5 * (1.0 - x) * x * 4.0;
        if (cons == 5 || cons == 6) return x > 0.5 ? noise * 0.45 * std::exp (-(x - 0.5) * 14.0) * std::min (1.0, (x - 0.5) * 30.0) : 0.0;
        return 0;
    }

    static double blep (double ph, double dt)
    {
        if (ph < dt) { const double x = ph / dt; return x + x - x * x - 1.0; }
        if (ph > 1.0 - dt) { const double x = (ph - 1.0) / dt; return x * x + x + x + 1.0; }
        return 0;
    }

    void control (const Tone& t, double bend)   // 16 samples at a time: everything that moves slowly
    {
        const double dt = 16.0 / sr;
        pitch += (target - pitch) * (1.0 - std::pow (1.0 - glideCoef, 16.0));
        vibPh += vibRate * dt; vibPh -= std::floor (vibPh);
        vibFade += (float) (((held ? 1.0 : 0.0) - vibFade) * std::min (1.0, dt * 3.2));
        shake += (r.f (-1.f, 1.f) - shake) * (float) std::min (1.0, dt * 40.0);
        drift += (r.f (-1.f, 1.f) - drift) * (float) std::min (1.0, dt * 3.0);
        const double deep = t.vibrato * (0.12 + 0.85 * wobble) * vibFade * vibFade * (kind == Chimer ? 0.15 : kind == Hummer ? 0.5 : 0.75);
        const double off = deep * std::sin (kTwoPi * vibPh) + t.human * (0.7 * drift + 1.6 * elder * shake) + wander * (1.0 - 0.6 * vibFade) + bend;
        const double hz = 440.0 * std::exp2 ((pitch + off - 69.0) / 12.0), want = std::min (0.45, hz / sr);
        if (inc <= 0) inc = want;
        incStep = (want - inc) / 16.0;
        even = 1.0 - std::exp (-1.0 / (0.04 * sr));
        soft = 1.0 - std::exp (-1.0 / (0.003 * sr));
        breathNow = std::clamp (t.breath * (0.15f + 0.9f * breath + 0.7f * elder) * (kind == Hummer ? 0.35f : kind == Reed ? 0.6f : 1.f), 0.f, 1.5f);
        flutterInc = (21.0 + 12.0 * (1.0 - size)) / sr;
        const double force = std::clamp (0.25 + 0.75 * effort, 0.0, 1.0) * (0.5 + 1.0 * t.bright);
        tiltCoef = 1.0 - std::exp (-kTwoPi * std::min (0.4 * sr, (kind == Hummer ? 500.0 : kind == Reed ? 5200.0 : 2600.0) * force * std::exp2 (std::max (0.0, (pitch - 60.0) / 24.0))) / sr);
        tiltCoef2 = 1.0 - std::exp (-kTwoPi * std::min (0.4 * sr, (1500.0 + 9000.0 * t.bright) * (0.5 + 0.7 * effort)) / sr);
        // the mouth: smaller throats have higher resonances; the first one is never below the note (as high singers do)
        const double tract = std::exp2 (0.42 * (0.5 - size) + 0.32 * youth) * (kind == Croaker ? 0.72 : kind == Reed ? 1.12 : 1.0);
        const bool shut = consLeft > 0 && (cons == 1 || cons == 2 || cons == 5 || cons == 6);   // m n b d begin with the way out closed
        const auto& to = kMouth[(size_t) (shut ? kVowels : cons == 4 && consLeft > 0 ? 4 : cons == 3 && consLeft > 0 ? 2 : mouthTo)];
        const double move = 1.0 - std::exp (-dt / (shut ? 0.008 : kind == Hummer ? 0.06 : 0.026));
        static constexpr double wide[4] = { 80, 110, 170, 260 };
        for (size_t k = 0; k < 4; ++k)
        {
            if (mouthF[k] <= 0) { mouthF[k] = to.f[k]; mouthA[k] = to.a[k]; }
            mouthF[k] += (to.f[k] - mouthF[k]) * move; mouthA[k] += (to.a[k] - mouthA[k]) * move;
            double f = mouthF[k] * tract; if (k == 0) f = std::max (f, hz * 1.02); if (k == 1) f = std::max (f, hz * 1.9);
            f = std::min (f, 0.2 * sr);
            const double gg = std::tan (kPi * f / sr);
            if (g[k] <= 0) { g[k] = gg; amp[k] = mouthA[k]; }
            gStep[k] = (gg - g[k]) / 16.0; ampStep[k] = (mouthA[k] - amp[k]) / 16.0;
            damp[k] = std::max (0.02, wide[k] * (k == 0 ? 1.0 + hz / 700.0 : 1.0) / f);
        }
        chest = kind == Hummer ? 0.50 : kind == Croaker ? 0.10 : 0.16;
        gainFor = kind == Hummer ? 0.30 : kind == Croaker ? 0.42 : kind == Reed ? 0.29 : 0.33;
        for (size_t k = 0; k < 4; ++k)   // glass: low notes ring longer, and the top dies first
            bellDie[k] = (float) std::exp (-1.0 / (sr * (held ? 1.0 : 0.45) * std::clamp (1.5 * std::exp2 ((72.0 - pitch) / 24.0), 0.3, 3.0) / (1.0 + (k < 2 ? 0.0 : 1.7 * (double) k))));
    }

    double sr = 96000;
    int kind = Singer; float size = 0.5f, breath = 0.3f, wobble = 0.4f, slide = 0.4f, sharp = 0.5f, youth = 0, elder = 0;
    double target = 60, pitch = 60, glideCoef = 0.01, inc = 0, incStep = 0, phase = 0, attack = 0.01, release = 0.01, soft = 0.01;
    float env = 0, env2 = 0, level = 0, effort = 0.7f, vibFade = 0, shake = 0, drift = 0, wander = 0, breathNow = 0, noise = 0, hiss = 0, tilt = 0, tilt2 = 0, loud = 0;
    double size2 = 0.02, even = 0.001, vibRate = 5, vibPh = 0, flutter = 0, flutterInc = 0, tiltCoef = 0.1, tiltCoef2 = 0.1, chest = 0.1, gainFor = 1;
    bool held = false;
    int mouthTo = 0, cons = 0, consLeft = 0, consLen = 1, count = 0;
    std::array<double, 4> mouthF {}, mouthA {}, g {}, gStep {}, amp {}, ampStep {}, damp { { 0.1, 0.1, 0.1, 0.1 } }, bellPh {}, bellF {};
    std::array<float, 4> bell {}, bellNow {}, bellDie { { 0.99f, 0.99f, 0.99f, 0.99f } };
    std::array<std::array<double, 4>, 1> ic1 {}, ic2 {};
    std::array<Halver, 1> half;
};
} // namespace hs
