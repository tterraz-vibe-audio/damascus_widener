/*
 * Damascus Widener - applies the widener to a WAV file outside the plugin (WidenCore.hpp, as the plugin).
 *
 *   render [options] in.wav out.wav
 * Options (the parameters of the plugin; defaults: those of the plugin):
 *   -w PERCENT   Width, 0 .. 100 (default 50)
 *   -a HZ        Above, 100 .. 2000 (default 300)
 *   -i PERCENT   Input width, 0 (mono) .. 100 (default 100)
 *   -b HZ        Input mono bass, 20 (off) .. 20000 (default 20)
 *   -o DB        Output, -24 .. 12 (default 0)
 *   -m           Mono check: the mono sum on both channels
 * Output: 32-bit float WAV, stereo; prints the peaks and the correlation of the output (last 300 ms).
 * Input: WAV PCM 16, 24, 32 bits or float 32, 64 bits, one or two channels (mono: both the same).
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "WidenCore.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static uint32_t u32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
static unsigned u16(const uint8_t* p) { return p[0] | (p[1] << 8); }

// left and right channels (a mono file: both the same); false with a message if unreadable
static bool readWav(const char* const path, std::vector<float>& l, std::vector<float>& r, double& fs)
{
    FILE* const f = std::fopen(path, "rb");
    if (!f)
    {
        std::fprintf(stderr, "cannot open %s\n", path);
        return false;
    }
    std::vector<uint8_t> d;
    uint8_t buf[65536];
    size_t got;
    while ((got = std::fread(buf, 1, sizeof buf, f)) > 0)
        d.insert(d.end(), buf, buf + got);
    std::fclose(f);
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0)
    {
        std::fprintf(stderr, "%s: not a WAV file\n", path);
        return false;
    }
    unsigned format = 0, channels = 0, bits = 0, align = 0;
    const uint8_t* data = nullptr;
    size_t bytes = 0;
    for (size_t at = 12; at + 8 <= d.size();)
    {
        const uint8_t* const body = d.data() + at + 8;
        const size_t length = std::min<size_t>(u32(d.data() + at + 4), d.size() - at - 8);
        if (std::memcmp(d.data() + at, "fmt ", 4) == 0 && length >= 16)
        {
            format = u16(body);
            channels = u16(body + 2);
            fs = u32(body + 4);
            align = u16(body + 12);
            bits = u16(body + 14);
            if (format == 0xFFFE && length >= 26)
                format = u16(body + 24);
        }
        else if (std::memcmp(d.data() + at, "data", 4) == 0)
        {
            data = body;
            bytes = length;
            break;
        }
        at += 8 + length + (length & 1);
    }
    const bool pcm = format == 1 && (bits == 16 || bits == 24 || bits == 32);
    const bool real = format == 3 && (bits == 32 || bits == 64);
    if (data == nullptr || channels < 1 || channels > 2 || (!pcm && !real) || align != channels * bits / 8)
    {
        std::fprintf(stderr, "%s: unsupported WAV format\n", path);
        return false;
    }
    const size_t frames = bytes / align, w = bits / 8;
    l.resize(frames);
    r.resize(frames);
    for (size_t i = 0; i < frames; ++i)
        for (unsigned c = 0; c < 2; ++c)
        {
            const uint8_t* const p = data + i * align + (c < channels ? c : 0) * w;
            double v;
            if (real && bits == 32)
            {
                float x;
                std::memcpy(&x, p, 4);
                v = x;
            }
            else if (real)
                std::memcpy(&v, p, 8);
            else if (bits == 16)
                v = static_cast<int16_t>(u16(p)) / 32768.0;
            else if (bits == 24)
                v = static_cast<int32_t>((p[0] << 8) | (p[1] << 16) | (static_cast<uint32_t>(p[2]) << 24)) / 2147483648.0;
            else
                v = static_cast<int32_t>(u32(p)) / 2147483648.0;
            (c ? r : l)[i] = static_cast<float>(v);
        }
    return true;
}

static bool writeWav(const char* const path, const std::vector<float>& x, const unsigned rate, const unsigned channels)
{
    FILE* const f = std::fopen(path, "wb");
    if (!f)
        return false;
    const uint32_t data = static_cast<uint32_t>(x.size() * 4);
    auto w32 = [f](uint32_t v) { unsigned char b[4] = { (unsigned char)v, (unsigned char)(v >> 8),
                                 (unsigned char)(v >> 16), (unsigned char)(v >> 24) }; std::fwrite(b, 1, 4, f); };
    auto w16 = [f](unsigned v) { unsigned char b[2] = { (unsigned char)v, (unsigned char)(v >> 8) };
                                 std::fwrite(b, 1, 2, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + data); std::fwrite("WAVE", 1, 4, f);
    std::fwrite("fmt ", 1, 4, f); w32(16); w16(3); w16(channels); w32(rate);
    w32(rate * 4 * channels); w16(4 * channels); w16(32);
    std::fwrite("data", 1, 4, f); w32(data);
    for (const float v : x)
    {
        uint32_t b;
        std::memcpy(&b, &v, 4);
        w32(b);
    }
    return std::fclose(f) == 0;
}

static void usage()
{
    std::fprintf(stderr, "usage: render [-i PERCENT] [-b HZ] [-w PERCENT] [-a HZ] [-o DB] [-m] in.wav out.wav\n");
}

int main(int argc, char** argv)
{
    damascus::Widener w;
    std::vector<const char*> files;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        const bool value = i + 1 < argc;
        if (a == "-w" && value)
            w.setParameter(kParamWidth, std::strtof(argv[++i], nullptr));
        else if (a == "-a" && value)
            w.setParameter(kParamAbove, std::strtof(argv[++i], nullptr));
        else if (a == "-i" && value)
            w.setParameter(kParamInputWidth, std::strtof(argv[++i], nullptr));
        else if (a == "-b" && value)
            w.setParameter(kParamMonoBass, std::strtof(argv[++i], nullptr));
        else if (a == "-o" && value)
            w.setParameter(kParamOutput, std::strtof(argv[++i], nullptr));
        else if (a == "-m")
            w.setParameter(kParamMonoCheck, 1.0f);
        else if (a[0] == '-')
        {
            usage();
            return 2;
        }
        else
            files.push_back(argv[i]);
    }
    if (files.size() != 2)
    {
        usage();
        return 2;
    }
    for (int p = 0; p < kPresetParamCount; ++p)
    {
        const float v = w.parameter(p);
        if (!(v >= kDamascusRanges[p].min && v <= kDamascusRanges[p].max))
        {
            std::fprintf(stderr, "parameter %d out of its range: %g\n", p, v);
            return 2;
        }
    }
    std::vector<float> l, r;
    double fs = 0.0;
    if (!readWav(files[0], l, r, fs))
        return 1;
    w.setSampleRate(fs);
    const size_t n = l.size();
    std::vector<float> ol(n), orr(n), out(2 * n);
    damascus::Meters m;
    float peakL = 0.0f, peakR = 0.0f;
    for (size_t i = 0; i < n; i += 512)
    {
        const uint32_t k = static_cast<uint32_t>(std::min<size_t>(512, n - i));
        w.process(l.data() + i, r.data() + i, ol.data() + i, orr.data() + i, k, m);
        peakL = std::fmax(peakL, m.peakL);
        peakR = std::fmax(peakR, m.peakR);
    }
    for (size_t i = 0; i < n; ++i)
    {
        out[2 * i] = ol[i];
        out[2 * i + 1] = orr[i];
    }
    if (!writeWav(files[1], out, static_cast<unsigned>(fs), 2))
    {
        std::fprintf(stderr, "cannot write %s\n", files[1]);
        return 1;
    }
    std::printf("peak L %.2f dBFS, R %.2f dBFS, correlation %.3f\n", 20.0 * std::log10(std::fmax(peakL, 1e-10f)),
                20.0 * std::log10(std::fmax(peakR, 1e-10f)), m.correlation);
    return 0;
}
