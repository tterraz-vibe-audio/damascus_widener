/*
 * Damascus Widener - the last output samples, for the SCOPE view of the interface.
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * One writer (the audio thread, after each block) and one reader (the interface, at most 30 times a
 * second), without lock: a ring of kSize frames and the count of frames written (wrapping).  The
 * samples are relaxed atomics (a plain move on x86): a frame overwritten while it is read only shows
 * one wrong point.  The interface reaches it by the direct access of DPF (the plugin is a
 * ScopeSource), so it needs the plugin and its interface in one process (LV2: instance-access).
 * Off unless the SCOPE view is shown (setActive by the interface): push then returns at once.
 */
#ifndef DAMASCUS_SCOPE_BUFFER_HPP_INCLUDED
#define DAMASCUS_SCOPE_BUFFER_HPP_INCLUDED

#include <atomic>
#include <cstdint>

namespace damascus {

class ScopeBuffer
{
public:
    static const uint32_t kSize = 8192;   // a power of 2: 170 ms at 48 kHz

    ScopeBuffer()
    {
        for (uint32_t i = 0; i < kSize; ++i)
        {
            fL[i].store(0.0f, std::memory_order_relaxed);
            fR[i].store(0.0f, std::memory_order_relaxed);
        }
    }

    // interface: the SCOPE view shown (or not)
    void setActive(const bool on) { fActive.store(on, std::memory_order_relaxed); }

    // audio thread: a block of output frames (only the last kSize of a longer block); nothing when off
    void push(const float* const l, const float* const r, uint32_t n)
    {
        if (!fActive.load(std::memory_order_relaxed))
            return;
        uint32_t w = fWritten.load(std::memory_order_relaxed);
        uint32_t from = 0;
        if (n > kSize)
        {
            from = n - kSize;
            w += from;
        }
        for (uint32_t i = from; i < n; ++i, ++w)
        {
            fL[w & (kSize - 1)].store(l[i], std::memory_order_relaxed);
            fR[w & (kSize - 1)].store(r[i], std::memory_order_relaxed);
        }
        fWritten.store(w, std::memory_order_release);
    }

    // interface: the last n frames (n <= kSize / 2), oldest first; returns the count written so far
    // (it changes when new audio came)
    uint32_t last(float* const l, float* const r, const uint32_t n) const
    {
        const uint32_t w = fWritten.load(std::memory_order_acquire);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t k = (w - n + i) & (kSize - 1);
            l[i] = fL[k].load(std::memory_order_relaxed);
            r[i] = fR[k].load(std::memory_order_relaxed);
        }
        return w;
    }

private:
    std::atomic<float> fL[kSize], fR[kSize];
    std::atomic<uint32_t> fWritten { 0 };
    std::atomic<bool> fActive { false };
};

// what the interface looks for behind the plugin pointer of DPF (dynamic_cast)
struct ScopeSource
{
    virtual ~ScopeSource() = default;
    ScopeBuffer scope;
};

}   // namespace damascus

#endif
