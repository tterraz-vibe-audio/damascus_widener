/*
 * Damascus Widener - the pattern of Damascus steel drawn behind the interface: layers of two steels,
 * folded and twisted, then etched (the layers show as light and dark lines).  Computed once per theme
 * into an RGBA image (no dependency: the interface and tools/pattern_preview.cpp use it).
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Method: a coordinate across the layers, v = y + bends(x) + warp(x, y), where the bends are two slow
 * sines (the forging) and the warp a fractal value noise, itself warped (the twists and the "rain
 * drops" of a real blade); the layers are v / period plus a slow noise (layers of unequal thickness);
 * each layer has a thin light line (nickel steel) on a dark ground (carbon steel), softened; a fine
 * grain is added.  Fixed seed: the same pattern every time.
 */
#ifndef DAMASCUS_PATTERN_HPP_INCLUDED
#define DAMASCUS_PATTERN_HPP_INCLUDED

#include <cmath>
#include <cstdint>
#include <vector>

namespace damascus {

namespace pattern_detail {

static inline uint32_t hash(int x, int y, const uint32_t seed)
{
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// value noise in [0, 1], smooth (quintic)
static inline double noise(const double x, const double y, const uint32_t seed)
{
    const double fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    const double tx = x - fx, ty = y - fy;
    const double sx = tx * tx * tx * (tx * (tx * 6.0 - 15.0) + 10.0);
    const double sy = ty * ty * ty * (ty * (ty * 6.0 - 15.0) + 10.0);
    const double k = 1.0 / 4294967295.0;
    const double a = hash(ix, iy, seed) * k, b = hash(ix + 1, iy, seed) * k;
    const double c = hash(ix, iy + 1, seed) * k, d = hash(ix + 1, iy + 1, seed) * k;
    return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy;
}

// fractal sum of some octaves, about [-1, 1]
static inline double fbm(double x, double y, const uint32_t seed, const int octaves = 3)
{
    double s = 0.0, amp = 0.5;
    for (int o = 0; o < octaves; ++o)
    {
        s += amp * (2.0 * noise(x, y, seed + o) - 1.0);
        x = x * 2.03 + 17.1;
        y = y * 2.03 - 9.7;
        amp *= 0.5;
    }
    return s;
}

}   // namespace pattern_detail

struct Rgb { double r, g, b; };   // 0 .. 255

// w x h pixels for a logical width x height (scale = pixels per logical unit); dark: the ground,
// light: the lines; rgba: w * h * 4 bytes, opaque
static inline void makePattern(const int w, const int h, const double scale, const Rgb& dark, const Rgb& light,
                               std::vector<uint8_t>& rgba)
{
    using namespace pattern_detail;
    rgba.assign(static_cast<size_t>(w) * h * 4, 255);
    const double period = 12.0;   // logical units between two layers
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
        {
            const double x = i / scale, y = j / scale;
            // forging: slow bends; twists: warped fractal noise
            const double bends = 26.0 * std::sin(x / 110.0 + 0.6) + 10.0 * std::sin(x / 47.0 + 1.5 * std::sin(y / 170.0));
            const double qx = fbm(x / 220.0, y / 220.0, 11, 2), qy = fbm(x / 220.0 + 5.2, y / 220.0 + 1.3, 23, 2);
            const double warp = 34.0 * fbm(x / 170.0 + 1.4 * qx, y / 90.0 + 1.4 * qy, 37, 3);
            const double v = (y + bends + warp) / period + 0.8 * fbm(x / 400.0, y / 400.0, 51, 2);
            const double t = v - std::floor(v);            // position inside the layer
            const double d = std::fabs(t - 0.5);           // distance to the light band
            double line = std::exp(-(d * d) / (2.0 * 0.11 * 0.11));
            // a thin dark seam at the weld, and a fainter light line beside it
            const double e = std::fmin(t, 1.0 - t);
            line *= 0.25 + 0.75 * (1.0 - std::exp(-(e * e) / (2.0 * 0.03 * 0.03)));
            const double d2 = std::fabs(t - 0.14);
            line += 0.22 * std::exp(-(d2 * d2) / (2.0 * 0.025 * 0.025));
            const double grain = 0.06 * (noise(x * 1.7, y * 1.7, 71) - 0.5);
            const double f = std::fmin(std::fmax(line * 0.9 + grain, 0.0), 1.0);
            uint8_t* const p = &rgba[(static_cast<size_t>(j) * w + i) * 4];
            p[0] = static_cast<uint8_t>(std::lround(dark.r + (light.r - dark.r) * f));
            p[1] = static_cast<uint8_t>(std::lround(dark.g + (light.g - dark.g) * f));
            p[2] = static_cast<uint8_t>(std::lround(dark.b + (light.b - dark.b) * f));
        }
}

}   // namespace damascus

#endif
