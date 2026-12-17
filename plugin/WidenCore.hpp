/*
 * Damascus Widener - the DSP, without DPF (the plugin, the tests and the render tool use it).
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The algorithm is the Width of Thumpsten (KickEngine.hpp, setupWidth and widen), applied to the
 * mid of a stereo input:
 *   m = (L + R) / 2, s = (L - R) / 2                       (exact in double for float inputs)
 *   a = allpasses(high-pass(m))                             the mid above Above, its phase spread
 *   side = B(k s) + g a,  g = width / 100 / sqrt 2          (Thumpsten's law, 0 .. 0.707)
 *   k: input width / 100 (0: the input made mono, 1: untouched)
 *   B: input mono bass, a 2nd-order Butterworth high-pass on the side of the input only (Tinplate's
 *      Mono bass; off at its minimum, up to 20 kHz, at most 0.45 fs): the lows of the input made mono,
 *      the added side untouched (1.1.0; in 1.0.0 it filtered the whole side, and k did not exist)
 *   L' = m + side, R' = m - side
 * so L' + R' = 2 m: the mono sum is the input's, whatever the settings (only the side changes): the
 * added side, lows included, vanishes in the mono sum and takes nothing from it (club subwoofers fed
 * with the mono sum get the mid of the input).
 * High-pass: two RBJ high-passes at Above, Q 1/sqrt 2 (Butterworth squared, 24 dB/octave);
 * allpasses: 12 RBJ allpasses, Q 2, at 200 x 2^((k + 1/2) / 2) Hz (238 Hz .. 10.8 kHz: two turns of
 * phase per octave), as Thumpsten.  For a mono input (L = R = x) and settings that stay still, the
 * output is that of Thumpsten's widen() at the same sample rate, to the bit, whatever the input mono
 * bass (tests/test_dsp.cpp; under -ffast-math, the options of the plugin, to the rounding).
 * Width 0, input width 100 % and input mono bass off: the output is the input, to the bit (the filters still run, so that
 * turning Width up finds them in step).
 *
 * Changes: the side gains (input and added) and the output gain go linearly to their new value in 20 ms, mono check,
 * side check and bypass crossfade in 10 ms; Above and input mono bass glide in log frequency (time constant 20 ms, the
 * coefficients computed every 16 samples, the states kept), then take their value exactly.
 */
#ifndef DAMASCUS_WIDEN_CORE_HPP_INCLUDED
#define DAMASCUS_WIDEN_CORE_HPP_INCLUDED

#include "DamascusParams.hpp"

#include <cmath>
#include <cstdint>

#ifndef M_PI
# define M_PI 3.14159265358979323846
#endif
#ifndef M_SQRT1_2
# define M_SQRT1_2 0.70710678118654752440
#endif

namespace damascus {

// RBJ biquads (Audio EQ Cookbook), transposed direct form II, double: Thumpsten's, the same
// arithmetic (its output to the bit)
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    double process(const double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set(const double nb0, const double nb1, const double nb2,
             const double a0, const double na1, const double na2)
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }

    void highPass(const double f, const double q, const double fs)
    {
        const double w = 2.0 * M_PI * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
        set((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
    }

    void allPass(const double f, const double q, const double fs)
    {
        const double w = 2.0 * M_PI * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
        set(1.0 - al, -2.0 * c, 1.0 + al, 1.0 + al, -2.0 * c, 1.0 - al);
    }

    void clear() { z1 = z2 = 0.0; }
};

// linear ramp to a target in a given number of samples, then exactly the target
struct Ramp
{
    double cur = 0.0, target = 0.0, step = 0.0;
    int left = 0;

    void reset(const double v)
    {
        cur = target = v;
        left = 0;
    }

    void set(const double v, const int n)
    {
        if (v == target)
            return;
        target = v;
        if (n <= 0)
        {
            cur = v;
            left = 0;
            return;
        }
        step = (v - cur) / n;
        left = n;
    }

    bool moving() const { return left > 0; }

    double next()
    {
        if (left > 0)
        {
            if (--left == 0)
                cur = target;
            else
                cur += step;
        }
        return cur;
    }
};

// frequency gliding in log frequency to its target, then exactly the target
struct Glide
{
    double cur = 1000.0, target = 1000.0;

    void reset(const double v) { cur = target = v; }
    bool moving() const { return cur != target; }

    // one step of n samples, time constant tau samples
    void step(const int n, const double tau)
    {
        const double r = std::log(target / cur);
        if (std::fabs(r) < 1e-3)
            cur = target;
        else
            cur *= std::exp(r * (1.0 - std::exp(-n / tau)));
    }
};

// side gain of Thumpsten's Width (its fSide for the left channel)
static inline double sideGain(const float width)
{
    return width > 1e-3f ? M_SQRT1_2 * 0.01 * width : 0.0;
}

struct Meters
{
    float peakIn = 0.0f, peakL = 0.0f, peakR = 0.0f;
    double correlation = 0.0;   // of the output, smoothed (300 ms)
};

class Widener
{
public:
    static const int kSpread = 12;
    static const int kChunk = 16;   // samples between two computations of gliding coefficients

    Widener()
    {
        for (int i = 0; i < kParamCount; ++i)
            fP[i] = kDamascusRanges[i].def;
        setSampleRate(48000.0);
    }

    // new rate: every coefficient computed again, the states emptied
    void setSampleRate(const double fs)
    {
        fFs = fs;
        for (int k = 0; k < kSpread; ++k)   // two turns of phase per octave (Thumpsten)
            fSpread[k].allPass(200.0 * std::exp2(0.5 * (k + 0.5)), 2.0, fFs);
        fCorrA = std::exp(-1.0 / (0.3 * fFs));
        reset();
    }

    void setParameter(const int index, const float value)
    {
        if (index >= 0 && index < kParamFirstOutput)
            fP[index] = value;
    }

    float parameter(const int index) const { return fP[index]; }

    // states emptied, every setting at its value now (no ramp)
    void reset()
    {
        for (Biquad& b : fHigh)
            b.clear();
        for (Biquad& b : fSpread)
            b.clear();
        fMonoBass.clear();
        fAbove.reset(fP[kParamAbove]);
        fBass.reset(fP[kParamMonoBass]);
        setAbove();
        setMonoBass();
        fGain.reset(sideGain(fP[kParamWidth]));
        fInWidth.reset(0.01 * fP[kParamInputWidth]);
        fOut.reset(std::pow(10.0, fP[kParamOutput] / 20.0));
        fMono.reset(fP[kParamMonoCheck] > 0.5f ? 1.0 : 0.0);
        fSide.reset(fP[kParamSideCheck] > 0.5f ? 1.0 : 0.0);
        fBypass.reset(fP[kParamBypass] > 0.5f ? 1.0 : 0.0);
        fChunkLeft = 0;
        fLL = fRR = fLR = 0.0;
    }

    void process(const float* const inL, const float* const inR, float* const outL, float* const outR,
                 const uint32_t frames, Meters& meters)
    {
        const int ramp = static_cast<int>(0.02 * fFs), fade = static_cast<int>(0.01 * fFs);
        fGain.set(sideGain(fP[kParamWidth]), ramp);
        fInWidth.set(0.01 * fP[kParamInputWidth], ramp);
        fOut.set(std::pow(10.0, fP[kParamOutput] / 20.0), ramp);
        fMono.set(fP[kParamMonoCheck] > 0.5f ? 1.0 : 0.0, fade);
        fSide.set(fP[kParamSideCheck] > 0.5f ? 1.0 : 0.0, fade);
        fBypass.set(fP[kParamBypass] > 0.5f ? 1.0 : 0.0, fade);
        fAbove.target = fP[kParamAbove];
        fBass.target = fP[kParamMonoBass];
        const double tau = 0.02 * fFs;

        float peakIn = 0.0f, peakL = 0.0f, peakR = 0.0f;
        for (uint32_t i = 0; i < frames; ++i)
        {
            if (fChunkLeft == 0)
            {
                fChunkLeft = kChunk;
                if (fAbove.moving())
                {
                    fAbove.step(kChunk, tau);
                    setAbove();
                }
                if (fBass.moving())
                {
                    fBass.step(kChunk, tau);
                    setMonoBass();
                }
            }
            --fChunkLeft;

            const float sl = inL[i], sr = inR[i];
            const double l = sl, r = sr;
            const double m = 0.5 * (l + r), sIn = 0.5 * (l - r);
            double a = fHigh[1].process(fHigh[0].process(m));
            for (Biquad& b : fSpread)
                a = b.process(a);
            double sb = fInWidth.next() * sIn;   // 1 x sIn = sIn, to the bit
            if (fBassOn || fMonoBass.z1 != 0.0 || fMonoBass.z2 != 0.0)
                sb = fMonoBass.process(sb);
            const double side = sb + fGain.next() * a;
            double yl = m + side, yr = m - side;

            const double g = fOut.next();
            if (g != 1.0)
            {
                yl *= g;
                yr *= g;
            }
            // listening aids: the mono sum or the side, on both channels (the side wins if both are on)
            const double mono = fMono.next(), sideCheck = fSide.next();
            if (mono != 0.0 || sideCheck != 0.0)
            {
                const double c = 0.5 * (yl + yr), d = 0.5 * (yl - yr);
                yl += (c - yl) * mono;
                yr += (c - yr) * mono;
                yl += (d - yl) * sideCheck;
                yr += (d - yr) * sideCheck;
            }
            const double b = fBypass.next();
            if (b == 1.0)
            {
                yl = l;
                yr = r;
            }
            else if (b != 0.0)
            {
                yl += (l - yl) * b;
                yr += (r - yr) * b;
            }
            const float ol = static_cast<float>(yl), orr = static_cast<float>(yr);
            outL[i] = ol;
            outR[i] = orr;

            fLL = fCorrA * fLL + (1.0 - fCorrA) * yl * yl;
            fRR = fCorrA * fRR + (1.0 - fCorrA) * yr * yr;
            fLR = fCorrA * fLR + (1.0 - fCorrA) * yl * yr;
            peakIn = std::fmax(peakIn, std::fmax(std::fabs(sl), std::fabs(sr)));
            peakL = std::fmax(peakL, std::fabs(ol));
            peakR = std::fmax(peakR, std::fabs(orr));
        }
        if (fLL < 1e-30)
            fLL = 0.0;   // silence: no denormals in the smoothing
        if (fRR < 1e-30)
            fRR = 0.0;
        if (std::fabs(fLR) < 1e-30)
            fLR = 0.0;
        meters.peakIn = peakIn;
        meters.peakL = peakL;
        meters.peakR = peakR;
        const double e = fLL * fRR;   // 0 when a channel is under -90 dB
        meters.correlation = e > 1e-18 ? std::fmax(-1.0, std::fmin(1.0, fLR / std::sqrt(e))) : 0.0;
    }

private:
    void setAbove()
    {
        for (Biquad& b : fHigh)
            b.highPass(fAbove.cur, M_SQRT1_2, fFs);
    }

    void setMonoBass()
    {
        fBassOn = fBass.cur > kMonoBassOff + 1e-3;
        if (fBassOn)
            fMonoBass.highPass(std::fmin(fBass.cur, 0.45 * fFs), M_SQRT1_2, fFs);
        else
        {
            fMonoBass.b0 = 1.0;   // identity: the state empties in two samples
            fMonoBass.b1 = fMonoBass.b2 = fMonoBass.a1 = fMonoBass.a2 = 0.0;
        }
    }

    float fP[kParamCount];
    double fFs = 48000.0;
    Biquad fHigh[2], fSpread[kSpread], fMonoBass;
    bool fBassOn = false;
    Glide fAbove, fBass;
    Ramp fGain, fInWidth, fOut, fMono, fSide, fBypass;
    int fChunkLeft = 0;
    double fCorrA = 0.0, fLL = 0.0, fRR = 0.0, fLR = 0.0;
};

}   // namespace damascus

#endif
