/*
 * Damascus Widener - writes the background pattern (DamascusPattern.hpp) as a PPM image, to look at it
 * outside the plugin.
 *
 *   pattern_preview out.ppm [scale [dark r g b light r g b]]
 * Default: scale 1 (900 x 440), the colours of the Etched theme.
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "DamascusPattern.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: pattern_preview out.ppm [scale [dark r g b light r g b]]\n");
        return 2;
    }
    const double scale = argc > 2 ? std::atof(argv[2]) : 1.0;
    damascus::Rgb dark = { 20, 18, 17 }, light = { 92, 86, 82 };
    if (argc > 8)
    {
        dark = { std::atof(argv[3]), std::atof(argv[4]), std::atof(argv[5]) };
        light = { std::atof(argv[6]), std::atof(argv[7]), std::atof(argv[8]) };
    }
    const int w = static_cast<int>(900 * scale), h = static_cast<int>(440 * scale);
    std::vector<uint8_t> rgba;
    const auto t0 = std::chrono::steady_clock::now();
    damascus::makePattern(w, h, scale, dark, light, rgba);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::FILE* const f = std::fopen(argv[1], "wb");
    if (!f)
        return 1;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (size_t i = 0; i < rgba.size(); i += 4)
        std::fwrite(&rgba[i], 1, 3, f);
    std::fclose(f);
    std::printf("%d x %d in %.0f ms\n", w, h, ms);
    return 0;
}
