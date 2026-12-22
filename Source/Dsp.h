#pragma once
// Building blocks for the sound: a halving filter, smooth delay reads and the hall.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace hs
{
// Halves the sample rate: two chains of allpass filters that cancel each other above the new limit.
// The notes are made at twice the rate, so what would fold down out of tune is removed here instead.
class Halver
{
public:
    static constexpr int kN = 10;
    Halver()   // elliptic half-band design (Valenzuela & Constantinides), passband up to 0.46 of the low rate
    {
        const double pi = 3.14159265358979323846, transition = 0.02;
        const double k = std::pow (std::tan ((1.0 - transition * 2.0) * pi / 4.0), 2.0), kk = std::pow (1.0 - k * k, 0.25);
        const double e = 0.5 * (1.0 - kk) / (1.0 + kk), e4 = e * e * e * e, q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
        const int order = kN * 2 + 1;
        for (int c = 1; c <= kN; ++c)
        {
            double num = 0, den = 0.5;
            for (int i = 0; i < 12; ++i) num += std::pow (q, i * (i + 1)) * std::sin ((i * 2 + 1) * c * pi / order) * (i & 1 ? -1 : 1);
            for (int i = 1; i < 12; ++i) den += std::pow (q, i * i) * std::cos (i * 2 * c * pi / order) * (i & 1 ? -1 : 1);
            const double w = num * std::pow (q, 0.25) / den, ww = w * w;
            const double x = std::sqrt ((1.0 - ww * k) * (1.0 - ww / k)) / (1.0 + ww);
            coef[(size_t) c - 1] = (1.0 - x) / (1.0 + x);
        }
    }
    void reset() { px.fill (0); py.fill (0); }
    float process (double first, double second)
    {
        double a = second, b = first;
        for (size_t i = 0; i < kN; i += 2)
        {
            const double ya = (a - py[i]) * coef[i] + px[i], yb = (b - py[i + 1]) * coef[i + 1] + px[i + 1];
            px[i] = a; py[i] = a = ya; px[i + 1] = b; py[i + 1] = b = yb;
        }
        return (float) (0.5 * (a + b));
    }

private:
    std::array<double, kN> coef {}, px {}, py {};
};

// Two one-pole high-passes in a row: keeps the bass out of the effects
struct LowCut
{
    float a = 0, z1 = 0, z2 = 0;
    void set (double hz, double sr) { a = (float) (1.0 - std::exp (-2.0 * 3.14159265358979323846 * hz / sr)); }
    void reset() { z1 = z2 = 0; }
    float process (float x) { z1 += (x - z1) * a; x -= z1; z2 += (x - z2) * a; return x - z2; }
};

// A delay line read between samples with a four-point curve (a straight line between them dulls the treble)
class DelayLine
{
public:
    void prepare (int longest) { size_t n = 16; while (n < (size_t) longest + 8) n <<= 1; buf.assign (n, 0.f); mask = (int) n - 1; w = 0; }
    void write (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }   // after this, read (1) is the sample just written
    float read (double d) const
    {
        d = std::max (2.0, d);
        const int i = (int) d; const float f = (float) (d - i);
        const float a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
    float at (int d) const { return buf[(size_t) ((w - d) & mask)]; }

private:
    std::vector<float> buf { std::vector<float> (16, 0.f) };
    int mask = 15, w = 0;
};

// The hall: each side is smeared by four short echoes, then eight long delays feed each other. They drift slowly and
// separately, so the tail stays smooth instead of ringing at fixed pitches.
class Hall
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        static const double ms[8] = { 41.71, 48.13, 55.93, 63.29, 71.87, 80.31, 89.47, 101.31 };
        static const double dms[4] = { 4.77, 3.59, 12.73, 9.31 };
        const double seconds = 3.9;   // for the low notes; the treble dies away sooner
        for (size_t i = 0; i < 8; ++i)
        {
            len[i] = ms[i] * 0.001 * sr; line[i].prepare ((int) len[i] + 64); lp[i] = 0;
            gain[i] = (float) std::pow (10.0, -3.0 * ms[i] * 0.001 / seconds);
            phase[i] = (double) i / 8.0; rate[i] = (0.31 + 0.083 * (double) i) / sr;
        }
        for (size_t c = 0; c < 2; ++c)
        {
            pre[c].prepare ((int) (0.03 * sr));
            for (size_t i = 0; i < 4; ++i) { dlen[c][i] = std::max (1, (int) (dms[i] * (c ? 1.07 : 1.0) * 0.001 * sr)); diff[c][i].prepare (dlen[c][i]); }
        }
        damp = (float) std::exp (-2.0 * 3.14159265358979323846 * std::min (6500.0, 0.4 * sr) / sr);
        wob = 0.00016 * sr;
        preLen = std::max (1, (int) (0.014 * sr));
        tick = 0; off.fill (0); step.fill (0);
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        if (tick-- == 0)   // the slow drift, worked out now and then and joined up with straight lines
        {
            tick = 31;
            for (size_t i = 0; i < 8; ++i)
            {
                phase[i] += rate[i] * 32; phase[i] -= std::floor (phase[i]);
                step[i] = (wob * std::sin (2.0 * 3.14159265358979323846 * phase[i]) - off[i]) / 32.0;
            }
        }
        float in[2] = { inL, inR };
        for (size_t c = 0; c < 2; ++c)
        {
            pre[c].write (in[c]); in[c] = pre[c].at (preLen);
            for (size_t i = 0; i < 4; ++i)
            {
                const float g = i < 2 ? 0.7f : 0.6f, z = diff[c][i].at (dlen[c][i]), v = in[c] - g * z;
                diff[c][i].write (v); in[c] = z + g * v;
            }
        }
        float x[8];
        for (size_t i = 0; i < 8; ++i)
        {
            off[i] += step[i];
            const float y = line[i].read (len[i] + off[i]) * gain[i];
            lp[i] = y + (lp[i] - y) * damp;
            x[i] = lp[i];
        }
        outL = x[0] + x[2] - x[4] + x[6]; outR = x[1] - x[3] + x[5] + x[7];
        for (int h = 1; h < 8; h <<= 1)
            for (int k = 0; k < 8; ++k)
                if (! (k & h)) { const float a = x[k], b = x[k + h]; x[k] = a + b; x[k + h] = a - b; }
        for (int k = 0; k < 8; ++k) line[(size_t) k].write (in[k & 1] * 0.5f + x[k] * 0.35355339f);
    }

private:
    double sr = 44100, wob = 0;
    int preLen = 1, tick = 0;
    float damp = 0;
    std::array<DelayLine, 8> line;
    std::array<double, 8> len {}, phase {}, rate {}, off {}, step {};
    std::array<float, 8> gain {}, lp {};
    std::array<std::array<DelayLine, 4>, 2> diff;
    std::array<std::array<int, 4>, 2> dlen {};
    std::array<DelayLine, 2> pre;
};
} // namespace hs
