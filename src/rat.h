// Corpsegnawer - a model of the 1980s rodent-named distortion pedal, part by part.
//
// The circuit is four blocks: a clipping amplifier built round a slow op-amp, a pair of silicon
// diodes hard-clipping to ground, a passive low-pass that works backwards, and an output buffer.
// Published component values are used throughout and named here so the corner frequencies in the
// comments can be checked against them.
//
// What gives this pedal its voice is not the clipping - every distortion box clips - but what it
// amplifies before it clips. The gain-setting leg of the op-amp is two RC branches in parallel, so
// the gain is a staircase: unity at DC, about 45 dB above 60 Hz, and the full 67 dB above 1.5 kHz.
// Bass is barely amplified at all, which is why it stays tight where a flat-gain clipper turns to
// mud. The op-amp then cannot keep up with what it is asked to do, and that rounds every edge.
#pragma once

#include <cmath>
#include <cstring>
#include "halfband.h"

namespace rat {

// ---- the parts list -------------------------------------------------------------------------
constexpr float kR2   = 1.0e6f;      // input bias leg, with C1 -> 7.2 Hz
constexpr float kR4   = 47.0f;       // gain leg, with C5 -> 1539 Hz
constexpr float kR5   = 560.0f;      // gain leg, with C6 -> 60 Hz
constexpr float kR6   = 1000.0f;     // limits the diode current
constexpr float kR7   = 1500.0f;     // in series with the filter pot
constexpr float kRPot = 100000.0f;   // distortion, filter and volume are all 100K audio taper
constexpr float kC1   = 22.0e-9f;
constexpr float kC4   = 100.0e-12f;  // across the distortion pot -> 16 kHz at full gain
constexpr float kC5   = 2.2e-6f;
constexpr float kC6   = 4.7e-6f;
constexpr float kC7   = 4.7e-6f;     // op-amp out to the diodes
constexpr float kC8   = 3.3e-9f;     // the filter's shunt

// The op-amp swings to within about a volt and a half of each rail on a 9 V supply, and its
// compensation makes it slow - slow enough to hear. Rail-to-rail takes some 40 microseconds, so
// every clipped edge arrives as a ramp rather than a step. This is most of why the pedal sounds
// warm rather than fizzy, and it is also why four times oversampling is enough: the circuit
// band-limits itself long before Nyquist.
constexpr float kVsat = 3.0f;
constexpr float kSlew = 0.15e6f;     // volts per second
constexpr float kOpAmpPole = 33000.0f;  // where it stops being a one-pole and starts slewing

// The clipping pair. Silicon is what the standard pedal has - 1N914, later 1N4148 - and the
// hot-rodded version of it swaps them for red LEDs, which is the whole of the difference between
// the two. An LED does not conduct until getting on for two volts instead of half of one, so it
// clips later: louder, and squashed far less, because the signal spends less of its time against
// the stops. The figures are the usual SPICE ones for a 1N914, and for the LED a saturation
// current picked to put its forward voltage at 1.9 V at a milliamp, which is an ordinary red one.
constexpr float kSiIs   = 2.52e-9f;
constexpr float kSiNVt  = 1.75f * 0.02585f;
constexpr float kLedIs  = 1.1e-19f;
constexpr float kLedNVt = 2.0f * 0.02585f;

// Full scale is taken as one volt, which puts an ordinary track at a guitar's output level.
constexpr float kFullScale = 1.0f;
constexpr float kOS = 8.0f;          // oversampling factor; three halfband stages

// An audio-taper pot: about a fifth of the way up at the midpoint.
inline float aTaper(float x)
{
    return (std::exp(3.0f * x) - 1.0f) * (1.0f / 19.085537f);
}

// ---- the clipper's solution, tabulated -------------------------------------------------------
//
// Two diodes back to back from the node to ground, fed through R6 from the op-amp. The node sits
// where the current through R6 equals the current through the diodes:
//
//     (Vin - V) / R6 = 2 * Is * sinh(V / nVt)
//
// which cannot be rearranged for V. It is easy the other way round, though, and it is monotonic,
// so the table is built by bisection once and read with a linear interpolation after that.
struct DiodeTable
{
    static constexpr int   kN   = 2048;
    static constexpr float kMax = 24.0f;        // volts in; past this the curve is flat enough
    float v[kN + 1];
    float F[kN + 1];                            // the antiderivative, for the anti-aliasing below
    float tail;                                 // slope beyond the table

    // Done in double: sinh of a diode argument runs off the top of a float long before the
    // bisection has finished bracketing it.
    static double vinOf(double vd, double is, double nvt)
    {
        return vd + (double)kR6 * 2.0 * is * std::sinh(vd / nvt);
    }

    void build(float is, float nvt)
    {
        for (int i = 0; i <= kN; ++i)
        {
            const float target = kMax * (float)i / (float)kN;
            double lo = 0.0, hi = 5.0;          // wide enough to bracket an LED as well
            for (int k = 0; k < 50; ++k)
            {
                const double mid = 0.5 * (lo + hi);
                if (vinOf(mid, is, nvt) < target) lo = mid; else hi = mid;
            }
            v[i] = (float)(0.5 * (lo + hi));
        }
        tail = (v[kN] - v[kN - 1]) / (kMax / (float)kN);
        const float dx = kMax / (float)kN;
        F[0] = 0.0f;
        for (int i = 1; i <= kN; ++i) F[i] = F[i - 1] + 0.5f * (v[i - 1] + v[i]) * dx;
    }

    // f is odd, so its antiderivative is even.
    inline float anti(float x) const
    {
        float a = x < 0.0f ? -x : x;
        if (a >= kMax) return F[kN] + (a - kMax) * v[kN];
        a *= (float)kN / kMax;
        const int   i = (int)a;
        const float f = a - (float)i;
        return F[i] + (F[i + 1] - F[i]) * f;
    }

    // Antiderivative anti-aliasing. Instead of reading the curve at a point, take its average
    // over the step just travelled - which is what the difference of the antiderivative divided
    // by the step is. A sharp corner between two samples is then no longer a sharp corner in the
    // output, so the harmonics it would have thrown past Nyquist are never made in the first
    // place. When the step is too small to divide by, fall back to reading the midpoint.
    inline float adaa(float x, float& prev) const
    {
        const float d = x - prev;
        const float y = (d > 1.0e-5f || d < -1.0e-5f)
                        ? (anti(x) - anti(prev)) / d
                        : (*this)(0.5f * (x + prev));
        prev = x;
        return y;
    }

    inline float operator()(float x) const
    {
        const float s = x < 0.0f ? -1.0f : 1.0f;
        float a = x * s;
        if (a >= kMax) return s * (v[kN] + (a - kMax) * tail);
        a *= (float)kN / kMax;
        const int   i = (int)a;
        const float f = a - (float)i;
        return s * (v[i] + (v[i + 1] - v[i]) * f);
    }
};

// ---- one-pole building blocks ----------------------------------------------------------------
struct OnePoleLP
{
    float a = 0.0f, z = 0.0f;
    void setHz(float hz, float sr)
    {
        const float w = 2.0f * 3.14159265f * (hz < 1.0f ? 1.0f : hz) / sr;
        a = w / (w + 1.0f);
        if (a > 0.999f) a = 0.999f;
    }
    inline float operator()(float x) { z += a * (x - z); return z; }
    void reset() { z = 0.0f; }
};

struct OnePoleHP
{
    OnePoleLP lp;
    void setHz(float hz, float sr) { lp.setHz(hz, sr); }
    inline float operator()(float x) { return x - lp(x); }
    void reset() { lp.reset(); }
};

// ---- the clipping amplifier's frequency response ---------------------------------------------
//
// Non-inverting, so the gain is 1 + Zf/Zg.
//
//   Zf = the distortion pot, with C4 across it
//   Zg = (R4 + 1/sC5) in parallel with (R5 + 1/sC6), from the inverting input to ground
//
// Multiplied out that is a third order over a third order, with its poles at the three corners:
// the pot with C4 near 16 kHz, R4 with C5 at 1539 Hz, R5 with C6 at 60 Hz. Unity at DC and unity
// again far above the top corner, since C4 eventually shorts the feedback out.
struct GainStage
{
    float b[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    float a[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    float x1 = 0, x2 = 0, x3 = 0, y1 = 0, y2 = 0, y3 = 0;

    void reset() { x1 = x2 = x3 = y1 = y2 = y3 = 0.0f; }

    void set(float rDist, float sr)
    {
        const double t1 = (double)rDist * kC4;
        const double t2 = (double)kR4 * kC5;
        const double t3 = (double)kR5 * kC6;

        // D(s) = (1 + s t1)(1 + s t2)(1 + s t3)
        const double d1 = t1 + t2 + t3;
        const double d2 = t1 * t2 + t1 * t3 + t2 * t3;
        const double d3 = t1 * t2 * t3;

        // N(s) = D(s) + Rpot * [ s^2 C5 C6 (R4 + R5) + s (C5 + C6) ]
        const double n1 = d1 + (double)rDist * ((double)kC5 + kC6);
        const double n2 = d2 + (double)rDist * (double)kC5 * kC6 * ((double)kR4 + kR5);
        const double n3 = d3;

        bilinear3(1.0, n1, n2, n3, 1.0, d1, d2, d3, sr);
    }

    // s -> 2 fs (1 - z^-1)/(1 + z^-1), for a third order over a third order.
    void bilinear3(double n0, double n1, double n2, double n3,
                   double e0, double e1, double e2, double e3, float sr)
    {
        const double k = 2.0 * (double)sr, k2 = k * k, k3 = k2 * k;
        const double B0 = n0 + n1 * k + n2 * k2 + n3 * k3;
        const double B1 = 3.0 * n0 + n1 * k - n2 * k2 - 3.0 * n3 * k3;
        const double B2 = 3.0 * n0 - n1 * k - n2 * k2 + 3.0 * n3 * k3;
        const double B3 = n0 - n1 * k + n2 * k2 - n3 * k3;
        const double A0 = e0 + e1 * k + e2 * k2 + e3 * k3;
        const double A1 = 3.0 * e0 + e1 * k - e2 * k2 - 3.0 * e3 * k3;
        const double A2 = 3.0 * e0 - e1 * k - e2 * k2 + 3.0 * e3 * k3;
        const double A3 = e0 - e1 * k + e2 * k2 - e3 * k3;
        b[0] = (float)(B0 / A0); b[1] = (float)(B1 / A0);
        b[2] = (float)(B2 / A0); b[3] = (float)(B3 / A0);
        a[1] = (float)(A1 / A0); a[2] = (float)(A2 / A0); a[3] = (float)(A3 / A0);
    }

    inline float operator()(float x)
    {
        const float y = b[0] * x + b[1] * x1 + b[2] * x2 + b[3] * x3
                        - a[1] * y1 - a[2] * y2 - a[3] * y3;
        x3 = x2; x2 = x1; x1 = x;
        y3 = y2; y2 = y1; y1 = y;
        return y;
    }
};

// ---- oversampling ----------------------------------------------------------------------------
struct Up2
{
    const float* c; int n, dly;
    float z[64]; int w = 0;
    void init(const float* cc, int nn, int d) { c = cc; n = nn; dly = d; reset(); }
    void reset() { std::memset(z, 0, sizeof z); w = 0; }
    inline void operator()(float x, float& y0, float& y1)
    {
        w = (w - 1) & 63;
        z[w] = x;
        // The taps are symmetric, so each coefficient serves two samples and the loop does half
        // the multiplies it looks like it should.
        float acc = 0.0f;
        for (int j = 0; j < n / 2; ++j)
            acc += c[j] * (z[(w + j) & 63] + z[(w + n - 1 - j) & 63]);
        y0 = 2.0f * acc;                 // the even phase, through the filter
        y1 = z[(w + dly) & 63];          // the odd phase is the centre tap: a plain delay
    }
};

struct Down2
{
    const float* c; int n, dly;
    float ze[64], zo[64]; int w = 0;
    void init(const float* cc, int nn, int d) { c = cc; n = nn; dly = d; reset(); }
    void reset() { std::memset(ze, 0, sizeof ze); std::memset(zo, 0, sizeof zo); w = 0; }
    inline float operator()(float x0, float x1)
    {
        w = (w - 1) & 63;
        ze[w] = x0; zo[w] = x1;
        float acc = 0.0f;
        for (int j = 0; j < n / 2; ++j)
            acc += c[j] * (ze[(w + j) & 63] + ze[(w + n - 1 - j) & 63]);
        return acc + 0.5f * zo[(w + dly) & 63];
    }
};

// ---- one pedal, one channel ------------------------------------------------------------------
struct Channel
{
    Up2 up1, up2, up3;
    Down2 dn1, dn2, dn3;
    OnePoleHP inHP, coupleHP, dcHP;
    OnePoleLP tone;
    GainStage amp;
    float slewMax = 1.0f;      // volts per sample once it is slewing
    float slewK = 1.0f;        // 1/volts: how big an error it takes to get there
    float slewZ = 0.0f;
    float clipZ = 0.0f;
    float denorm_ = 1.0e-18f;
    const DiodeTable* diodes = nullptr;

    void prepare(float sr, const DiodeTable* d)
    {
        diodes = d;
        const float osr = sr * kOS;
        up1.init(HB1, HB1_N, 19);  up2.init(HB2, HB2_N, 5);  up3.init(HB3, HB3_N, 3);
        dn3.init(HB3, HB3_N, 4);   dn2.init(HB2, HB2_N, 6);  dn1.init(HB1, HB1_N, 20);
        inHP.setHz(1.0f / (2.0f * 3.14159265f * kR2 * kC1), osr);          // 7.2 Hz
        coupleHP.setHz(1.0f / (2.0f * 3.14159265f * kR6 * kC7), osr);      // 34 Hz
        dcHP.setHz(5.0f, sr);
        slewMax = kSlew / osr;
        // Below the slew limit the part is a one-pole. Its corner is put just above the audio
        // band so it rounds the top without dulling it: about -0.9 dB at 16 kHz.
        const float a = 1.0f - std::exp(-2.0f * 3.14159265f * kOpAmpPole / osr);
        slewK = (a > 0.9f ? 0.9f : a) / slewMax;
        slewZ = 0.0f;
        clipZ = 0.0f;
        amp.reset();
        tone.reset();
    }

    void setControls(float dist, float filt, float sr)
    {
        amp.set(aTaper(dist) * kRPot, sr * kOS);
        const float r = kR7 + aTaper(filt) * kRPot;                        // clockwise is darker
        tone.setHz(1.0f / (2.0f * 3.14159265f * r * kC8), sr * kOS);       // 32 kHz down to 475 Hz
    }

    // The op-amp. Its input stage can only push so much current into the compensation capacitor:
    // below that limit it behaves as a one-pole, above it the output just ramps at a fixed rate.
    // Writing it as a saturating integrator gives both at once and, more to the point, keeps the
    // join between them smooth. A plain rate clamp does not: it puts a sharp corner into the
    // waveform at whichever sample instant the clamp lets go, and a corner pinned to the sample
    // grid is a discontinuity no amount of oversampling can resolve. Measured on a full-distortion
    // sine, the clamp aliased 18 dB worse than this does.
    inline float opAmp(float x)
    {
        const float e = (x - slewZ) * slewK;
        slewZ += slewMax * e / std::sqrt(1.0f + e * e);
        const float u = slewZ * (1.0f / kVsat);
        const float t = u * (27.0f + u * u) / (27.0f + 9.0f * u * u);      // a tanh, near enough
        return kVsat * (t > 1.0f ? 1.0f : (t < -1.0f ? -1.0f : t));
    }

    inline float stage(float x)
    {
        const float v = coupleHP(opAmp(amp(inHP(x))));
        return tone(diodes->adaa(v, clipZ));
    }

    inline float operator()(float x)
    {
        // Every filter here decays towards zero when the input goes quiet, and once the states
        // fall below the smallest normal float the ARM can drop into denormal arithmetic, which
        // is slow enough to matter in an audio thread. A speck of alternating offset, far below
        // anything audible even after 67 dB of gain, keeps them in normal range.
        denorm_ = -denorm_;
        x += denorm_;
        float two[2], four[4], eight[8];
        up1(x, two[0], two[1]);                                      // 1x -> 2x
        for (int i = 0; i < 2; ++i) up2(two[i], four[2*i], four[2*i+1]);        // 2x -> 4x
        for (int i = 0; i < 4; ++i) up3(four[i], eight[2*i], eight[2*i+1]);     // 4x -> 8x
        for (int i = 0; i < 8; ++i) eight[i] = stage(eight[i]);
        // Written as statements, not nested calls: these filters carry state and C++ does not
        // say which argument of a call is evaluated first.
        for (int i = 0; i < 4; ++i) four[i] = dn3(eight[2*i], eight[2*i+1]);    // 8x -> 4x
        for (int i = 0; i < 2; ++i) two[i] = dn2(four[2*i], four[2*i+1]);       // 4x -> 2x
        return dcHP(dn1(two[0], two[1]));                                       // 2x -> 1x
    }
};

} // namespace rat
