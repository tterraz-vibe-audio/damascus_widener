/*
 * Damascus Widener - tests of the DSP (WidenCore.hpp).
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "WidenCore.hpp"

#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

static int gFailed = 0, gPassed = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        if (cond)                                                          \
            ++gPassed;                                                     \
        else                                                               \
        {                                                                  \
            ++gFailed;                                                     \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);               \
            std::printf(__VA_ARGS__);                                      \
            std::printf("\n");                                             \
        }                                                                  \
    } while (0)

using damascus::Widener;
using damascus::Meters;

// Thumpsten's Width, as in KickEngine.hpp (setupWidth, widen) for one channel: -1 left, 1 right
struct ThumpstenWidth
{
    damascus::Biquad high[2], spread[12];
    double side = 0.0;

    ThumpstenWidth(const int channel, const float width, const float above, const double fs)
    {
        side = width > 1e-3f ? -channel * M_SQRT1_2 * 0.01 * width : 0.0;
        for (damascus::Biquad& b : high)
        {
            b = damascus::Biquad();
            b.highPass(above, M_SQRT1_2, fs);
        }
        for (int k = 0; k < 12; ++k)
        {
            spread[k] = damascus::Biquad();
            spread[k].allPass(200.0 * std::exp2(0.5 * (k + 0.5)), 2.0, fs);
        }
    }

    double widen(const double x)
    {
        double s = high[1].process(high[0].process(x));
        for (damascus::Biquad& b : spread)
            s = b.process(s);
        return x + side * s;
    }
};

static std::vector<float> noise(const size_t n, const unsigned seed, const float amp = 0.5f)
{
    std::mt19937 g(seed);
    std::uniform_real_distribution<float> d(-amp, amp);
    std::vector<float> x(n);
    for (float& v : x)
        v = d(g);
    return x;
}

static std::vector<float> sine(const size_t n, const double hz, const double fs, const double amp = 0.5)
{
    std::vector<float> x(n);
    for (size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(amp * std::sin(2.0 * M_PI * hz * i / fs));
    return x;
}

// runs the widener on whole buffers, in blocks of `block`
static void run(Widener& w, const std::vector<float>& l, const std::vector<float>& r, std::vector<float>& ol,
                std::vector<float>& orr, const size_t block = 256, Meters* last = nullptr)
{
    ol.assign(l.size(), 0.0f);
    orr.assign(l.size(), 0.0f);
    Meters m;
    for (size_t i = 0; i < l.size(); i += block)
    {
        const uint32_t n = static_cast<uint32_t>(std::min(block, l.size() - i));
        w.process(l.data() + i, r.data() + i, ol.data() + i, orr.data() + i, n, m);
    }
    if (last)
        *last = m;
}

static Widener make(const double fs, const float width, const float above, const float bass = kMonoBassOff,
                    const float out = 0.0f, const float inWidth = 100.0f)
{
    Widener w;
    w.setParameter(kParamInputWidth, inWidth);
    w.setParameter(kParamWidth, width);
    w.setParameter(kParamAbove, above);
    w.setParameter(kParamMonoBass, bass);
    w.setParameter(kParamOutput, out);
    w.setSampleRate(fs);
    return w;
}

static double rms(const std::vector<float>& x, const size_t from = 0)
{
    double s = 0.0;
    for (size_t i = from; i < x.size(); ++i)
        s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / std::max<size_t>(1, x.size() - from));
}

static void testThumpsten()
{
    // a mono input: the output of Thumpsten's widen() at the same rate, to the bit, whatever the input
    // mono bass (it filters the side of the input only, nothing here)
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    const float widths[] = { 0.0f, 0.5f, 18.0f, 50.0f, 100.0f };
    const float aboves[] = { 100.0f, 300.0f, 1234.5f, 2000.0f };
    const float basses[] = { kMonoBassOff, 500.0f };
    const std::vector<float> x = noise(20000, 1);
    for (const double fs : rates)
        for (const float wd : widths)
            for (const float ab : aboves)
                for (const float bs : basses)
                {
                    Widener w = make(fs, wd, ab, bs);
                    std::vector<float> ol, orr;
                    run(w, x, x, ol, orr, 100);
                    ThumpstenWidth tl(-1, wd, ab, fs), tr(1, wd, ab, fs);
                    size_t bad = 0;
                    for (size_t i = 0; i < x.size(); ++i)
                    {
                        const float el = static_cast<float>(tl.widen(x[i]));
                        const float er = static_cast<float>(tr.widen(x[i]));
#ifdef __FAST_MATH__
                        // -ffast-math (the options of the plugin): two places of the code may round differently
                        if (std::fabs(el - ol[i]) > 1e-6f || std::fabs(er - orr[i]) > 1e-6f)
#else
                        if (std::memcmp(&el, &ol[i], sizeof(float)) != 0
                            || std::memcmp(&er, &orr[i], sizeof(float)) != 0)
#endif
                            ++bad;
                    }
                    CHECK(bad == 0, "Thumpsten's widen, fs %.0f width %g above %g mono bass %g: %zu samples differ",
                          fs, wd, ab, bs, bad);
                }
}

static void testIdentity()
{
    // width 0, input width 100 %, mono bass off, output 0 dB: the input, to the bit (stereo input)
    const std::vector<float> l = noise(10000, 2), r = noise(10000, 3);
    Widener w = make(48000.0, 0.0f, 300.0f);
    std::vector<float> ol, orr;
    run(w, l, r, ol, orr, 77);
    CHECK(std::memcmp(l.data(), ol.data(), l.size() * sizeof(float)) == 0, "identity: left differs");
    CHECK(std::memcmp(r.data(), orr.data(), r.size() * sizeof(float)) == 0, "identity: right differs");

    // the same after a turn of width up and down: once the ramp is over, the input again
    Widener v = make(48000.0, 0.0f, 300.0f);
    std::vector<float> a(4800), b(4800);
    Meters m;
    v.setParameter(kParamWidth, 100.0f);
    v.process(l.data(), r.data(), a.data(), b.data(), 4800, m);
    v.setParameter(kParamWidth, 0.0f);
    v.process(l.data() + 4800, r.data() + 4800, a.data(), b.data(), 4800, m);   // ramp: 960 samples
    v.process(l.data() + 9600 - 400, r.data() + 9600 - 400, a.data(), b.data(), 400, m);
    CHECK(std::memcmp(l.data() + 9200, a.data(), 400 * sizeof(float)) == 0
              && std::memcmp(r.data() + 9200, b.data(), 400 * sizeof(float)) == 0,
          "identity after width back to 0");

    // bypass: the input, to the bit, after the crossfade
    Widener byp = make(48000.0, 100.0f, 300.0f, 200.0f, 6.0f);
    byp.setParameter(kParamBypass, 1.0f);
    byp.reset();
    run(byp, l, r, ol, orr, 64);
    CHECK(std::memcmp(l.data(), ol.data(), l.size() * sizeof(float)) == 0
              && std::memcmp(r.data(), orr.data(), r.size() * sizeof(float)) == 0,
          "bypass: not the input");
}

static void testMonoSum()
{
    // L + R = the input's L + R, whatever the settings (stereo input, settings moving)
    const size_t n = 48000;
    const std::vector<float> l = noise(n, 4), r = noise(n, 5);
    Widener w = make(48000.0, 100.0f, 150.0f, 300.0f);
    std::vector<float> ol(n), orr(n);
    Meters m;
    double worst = 0.0;
    for (size_t i = 0; i < n; i += 480)
    {
        // settings changed every block
        w.setParameter(kParamWidth, static_cast<float>((i / 480) % 101));
        w.setParameter(kParamAbove, 100.0f + static_cast<float>((i * 7) % 1900));
        w.setParameter(kParamMonoBass, (i / 480) % 3 == 0 ? kMonoBassOff : 60.0f + static_cast<float>(i % 19000));
        w.setParameter(kParamInputWidth, static_cast<float>((i / 480 * 37) % 101));
        w.process(l.data() + i, r.data() + i, ol.data() + i, orr.data() + i, 480, m);
    }
    for (size_t i = 0; i < n; ++i)
        worst = std::fmax(worst, std::fabs((static_cast<double>(ol[i]) + orr[i]) - (static_cast<double>(l[i]) + r[i])));
    CHECK(worst < 2e-7, "mono sum kept: worst error %.3g", worst);
}

static void testSpectrum()
{
    const double fs = 48000.0;
    const size_t n = 48000;
    // the lows stay in the centre: 50 Hz with Above 300 Hz, width 100: side < -60 dB of the input
    {
        const std::vector<float> x = sine(n, 50.0, fs);
        Widener w = make(fs, 100.0f, 300.0f);
        std::vector<float> ol, orr;
        run(w, x, x, ol, orr);
        std::vector<float> side(n);
        for (size_t i = 0; i < n; ++i)
            side[i] = 0.5f * (ol[i] - orr[i]);
        const double ratio = 20.0 * std::log10(rms(side, n / 2) / rms(x, n / 2));
        CHECK(ratio < -60.0, "side at 50 Hz, above 300 Hz: %.1f dB", ratio);
    }
    // above: side at 3 kHz = width / 100 / sqrt 2 of the input (allpasses: same level)
    {
        const std::vector<float> x = sine(n, 3000.0, fs);
        Widener w = make(fs, 100.0f, 300.0f);
        std::vector<float> ol, orr;
        run(w, x, x, ol, orr);
        std::vector<float> side(n);
        for (size_t i = 0; i < n; ++i)
            side[i] = 0.5f * (ol[i] - orr[i]);
        const double ratio = rms(side, n / 2) / rms(x, n / 2);
        CHECK(std::fabs(ratio - M_SQRT1_2) < 0.01, "side at 3 kHz, width 100: %.4f (expected 0.7071)", ratio);
    }
    // mono bass at 150 Hz: the side of the input at 30 Hz cut by more than 20 dB, its mid untouched
    {
        const std::vector<float> a = sine(n, 30.0, fs);
        std::vector<float> neg(n);
        for (size_t i = 0; i < n; ++i)
            neg[i] = -a[i];
        Widener w = make(fs, 0.0f, 300.0f, 150.0f);
        std::vector<float> ol, orr;
        run(w, a, neg, ol, orr);   // pure side
        const double cut = 20.0 * std::log10(rms(ol, n / 2) / rms(a, n / 2));
        CHECK(cut < -20.0, "mono bass 150 Hz on a side at 30 Hz: %.1f dB", cut);
        Widener v = make(fs, 0.0f, 300.0f, 150.0f);
        run(v, a, a, ol, orr);     // pure mid
        CHECK(std::memcmp(a.data(), ol.data(), n * sizeof(float)) == 0, "mono bass: the mid changed");
    }
    // input mono bass: the side added by WIDTH is not filtered (1.1.0).  The output is linear in the
    // input: (width 100, bass b) - (width 0, bass b) is the added side, the same for b = 500 Hz and off
    {
        const std::vector<float> l = noise(n, 7), r = noise(n, 8);
        std::vector<float> o[4][2];
        const float wd[4] = { 100.0f, 0.0f, 100.0f, 0.0f }, bs[4] = { 500.0f, 500.0f, kMonoBassOff, kMonoBassOff };
        for (int k = 0; k < 4; ++k)
        {
            Widener w = make(fs, wd[k], 100.0f, bs[k]);
            run(w, l, r, o[k][0], o[k][1]);
        }
        double worst = 0.0, added = 0.0;
        for (size_t i = 0; i < n; ++i)
            for (int c = 0; c < 2; ++c)
            {
                const double d1 = static_cast<double>(o[0][c][i]) - o[1][c][i];
                const double d2 = static_cast<double>(o[2][c][i]) - o[3][c][i];
                worst = std::fmax(worst, std::fabs(d1 - d2));
                added = std::fmax(added, std::fabs(d2));
            }
        CHECK(added > 0.1 && worst < 1e-6, "input mono bass 500 Hz changed the added side: %.2e (added %.2f)",
              worst, added);
    }
}

static void testMeters()
{
    const size_t n = 48000;
    const std::vector<float> x = noise(n, 6);
    std::vector<float> neg(n);
    for (size_t i = 0; i < n; ++i)
        neg[i] = -x[i];
    Meters m;
    std::vector<float> ol, orr;
    Widener a = make(48000.0, 0.0f, 300.0f);
    run(a, x, x, ol, orr, 256, &m);
    CHECK(std::fabs(m.correlation - 1.0) < 1e-9, "correlation of a mono signal: %g", m.correlation);
    Widener b = make(48000.0, 0.0f, 300.0f);
    run(b, x, neg, ol, orr, 256, &m);
    CHECK(std::fabs(m.correlation + 1.0) < 1e-9, "correlation of opposite channels: %g", m.correlation);
    Widener c = make(48000.0, 100.0f, 300.0f);
    run(c, x, x, ol, orr, 256, &m);
    CHECK(m.correlation > 0.2 && m.correlation < 0.9, "correlation of white noise widened at 100 %%: %g", m.correlation);
    std::vector<float> zero(10 * n, 0.0f);   // the smoothing (300 ms) falls under -90 dB
    run(c, zero, zero, ol, orr, 256, &m);
    CHECK(m.correlation == 0.0 && m.peakL == 0.0f, "silence: correlation %g, peak %g", m.correlation, m.peakL);
    // peaks: the block's
    Widener d = make(48000.0, 0.0f, 300.0f, kMonoBassOff, -6.0f);
    std::vector<float> one(256, 0.0f), o2(256);
    one[100] = 1.0f;
    std::vector<float> z(256, 0.0f), a1(256), b1(256);
    d.process(one.data(), z.data(), a1.data(), b1.data(), 256, m);
    CHECK(m.peakIn == 1.0f && std::fabs(m.peakL - 0.5012f) < 1e-3 && std::fabs(m.peakR) < 1e-9,
          "peaks: in %g, L %g, R %g", m.peakIn, m.peakL, m.peakR);
}

static void testMonoCheck()
{
    const std::vector<float> l = noise(4800, 7), r = noise(4800, 8);
    Widener w = make(48000.0, 80.0f, 300.0f);
    w.setParameter(kParamMonoCheck, 1.0f);
    w.reset();
    std::vector<float> ol, orr;
    run(w, l, r, ol, orr);
    double worst = 0.0;
    for (size_t i = 0; i < l.size(); ++i)
    {
        worst = std::fmax(worst, std::fabs(ol[i] - orr[i]));
        worst = std::fmax(worst, std::fabs(ol[i] - 0.5 * (static_cast<double>(l[i]) + r[i])));
    }
    CHECK(worst < 1e-7, "mono check: L = R = (L + R) / 2 of the input, worst %.3g", worst);
}

static void testSideCheck()
{
    // SIDE: L = R = (L' - R') / 2 of the output without it; with MONO on too, SIDE wins
    const std::vector<float> l = noise(4800, 14), r = noise(4800, 15);
    std::vector<float> ol, orr, sl, sr;
    Widener ref = make(48000.0, 80.0f, 300.0f, 150.0f, -3.0f, 60.0f);
    run(ref, l, r, ol, orr);
    for (int both = 0; both < 2; ++both)
    {
        Widener w = make(48000.0, 80.0f, 300.0f, 150.0f, -3.0f, 60.0f);
        w.setParameter(kParamSideCheck, 1.0f);
        w.setParameter(kParamMonoCheck, both ? 1.0f : 0.0f);
        w.reset();
        run(w, l, r, sl, sr);
        double worst = 0.0;
        for (size_t i = 0; i < l.size(); ++i)
        {
            const double d = 0.5 * (static_cast<double>(ol[i]) - orr[i]);
            worst = std::fmax(worst, std::fmax(std::fabs(sl[i] - d), std::fabs(sr[i] - d)));
        }
        CHECK(worst < 1e-7, "side check%s: L = R = side of the output, worst %.3g", both ? " (mono on too)" : "",
              worst);
    }
}

static void testStability()
{
    // every rate, settings at their ends and jumping: finite output, bounded
    const double rates[] = { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
    for (const double fs : rates)
    {
        Widener w = make(fs, 100.0f, 100.0f, 500.0f, 12.0f);
        const size_t n = static_cast<size_t>(fs);
        const std::vector<float> l = noise(n, 9, 1.0f), r = noise(n, 10, 1.0f);
        std::vector<float> ol(n), orr(n);
        Meters m;
        bool finite = true;
        float peak = 0.0f;
        for (size_t i = 0; i < n; i += 300)
        {
            const uint32_t k = static_cast<uint32_t>(std::min<size_t>(300, n - i));
            const bool hi = (i / 300) % 2 == 0;
            w.setParameter(kParamAbove, hi ? 2000.0f : 100.0f);
            w.setParameter(kParamMonoBass, hi ? kMonoBassOff : 20000.0f);
            w.setParameter(kParamInputWidth, hi ? 100.0f : 0.0f);
            w.setParameter(kParamWidth, hi ? 0.0f : 100.0f);
            w.process(l.data() + i, r.data() + i, ol.data() + i, orr.data() + i, k, m);
        }
        for (size_t i = 0; i < n; ++i)
        {
            finite = finite && std::isfinite(ol[i]) && std::isfinite(orr[i]);
            peak = std::fmax(peak, std::fmax(std::fabs(ol[i]), std::fabs(orr[i])));
        }
        CHECK(finite && peak < 40.0f, "stability at %.0f Hz: finite %d, peak %g", fs, finite, peak);
    }
}

static void testInputWidth()
{
    const double fs = 48000.0;
    const size_t n = 9600;
    const std::vector<float> l = noise(n, 12), r = noise(n, 13);
    std::vector<float> ol, orr;
    // input width 0, width 0: L' = R' = (L + R) / 2, to the bit
    Widener a = make(fs, 0.0f, 300.0f, kMonoBassOff, 0.0f, 0.0f);
    run(a, l, r, ol, orr, 100);
    size_t bad = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const float m = static_cast<float>(0.5 * (static_cast<double>(l[i]) + r[i]));
        if (std::memcmp(&m, &ol[i], sizeof(float)) != 0 || std::memcmp(&m, &orr[i], sizeof(float)) != 0)
            ++bad;
    }
    CHECK(bad == 0, "input width 0: the output is not the mono sum, %zu samples", bad);
    // input width 50, width 0: the side of the output is half the input's
    Widener b = make(fs, 0.0f, 300.0f, kMonoBassOff, 0.0f, 50.0f);
    run(b, l, r, ol, orr, 100);
    double worst = 0.0;
    for (size_t i = 0; i < n; ++i)
        worst = std::fmax(worst, std::fabs(0.5 * (static_cast<double>(ol[i]) - orr[i])
                                           - 0.25 * (static_cast<double>(l[i]) - r[i])));
    CHECK(worst < 1e-7, "input width 50: side of the output, worst %.3g", worst);
    // input width 0, width 100: the output of a mono input (the mono sum on both channels)
    std::vector<float> m(n);
    for (size_t i = 0; i < n; ++i)
        m[i] = static_cast<float>(0.5 * (static_cast<double>(l[i]) + r[i]));
    Widener c = make(fs, 100.0f, 300.0f, 2000.0f, 0.0f, 0.0f), d = make(fs, 100.0f, 300.0f);
    std::vector<float> ml, mr;
    run(c, l, r, ol, orr, 100);
    run(d, m, m, ml, mr, 100);
    worst = 0.0;
    for (size_t i = 0; i < n; ++i)
        worst = std::fmax(worst, std::fmax(std::fabs(ol[i] - ml[i]), std::fabs(orr[i] - mr[i])));
    CHECK(worst < 1e-6, "input width 0, width 100: not the widened mono sum, worst %.3g", worst);
}

static void testGlide()
{
    // Above moved: it glides, then gives exactly the output of the new setting
    const double fs = 48000.0;
    const std::vector<float> x = noise(48000, 11);
    Widener w = make(fs, 70.0f, 300.0f);
    std::vector<float> a(24000), b(24000);
    Meters m;
    w.process(x.data(), x.data(), a.data(), b.data(), 24000, m);
    w.setParameter(kParamAbove, 1000.0f);
    w.process(x.data() + 24000, x.data() + 24000, a.data(), b.data(), 24000, m);
    // reference: the same chain set at 1000 Hz from the start; after 0.5 s both have forgotten the past
    ThumpstenWidth tl(-1, 70.0f, 1000.0f, fs);
    float worst = 0.0f;
    for (size_t i = 0; i < 48000; ++i)
    {
        const float e = static_cast<float>(tl.widen(x[i]));
        if (i >= 24000 + 12000)
            worst = std::fmax(worst, std::fabs(e - a[i - 24000]));
    }
    CHECK(worst < 1e-6f, "Above glided to 1000 Hz: worst %.3g against the fixed setting", worst);
}

int main()
{
    testThumpsten();
    testIdentity();
    testMonoSum();
    testSpectrum();
    testMeters();
    testMonoCheck();
    testSideCheck();
    testStability();
    testInputWidth();
    testGlide();
    std::printf("%d passed, %d failed\n", gPassed, gFailed);
    return gFailed == 0 ? 0 : 1;
}
