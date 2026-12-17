/*
 * Damascus Widener - DSP of the plugin (DPF); the processing itself is in WidenCore.hpp.
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software; you can redistribute it and/or modify it under the terms of
 * the GNU General Public License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.  See COPYING.
 *
 * Meters: peaks held and falling by 1/e in 250 ms (as Tinplate), correlation of the output
 * smoothed over 300 ms (WidenCore.hpp).
 */

#include "DistrhoPlugin.hpp"
#include "WidenCore.hpp"
#include "ScopeBuffer.hpp"

#include <cmath>
#include <cstring>

#if defined(__SSE__) || defined(_M_X64)
# include <xmmintrin.h>
#endif

START_NAMESPACE_DISTRHO

// Flush-to-zero and denormals-are-zero (SSE) for the lifetime of the object, then the previous
// state (it belongs to the host thread).  Nothing on other processors.  (Tinplate's)
class ScopedNoDenormals
{
public:
#if defined(__SSE__) || defined(_M_X64)
    ScopedNoDenormals() : fSaved(_mm_getcsr()) { _mm_setcsr(fSaved | 0x8040u); }   // FTZ bit 15, DAZ bit 6
    ~ScopedNoDenormals() { _mm_setcsr(fSaved); }

private:
    const unsigned fSaved;
#endif
};

static inline float gainToDb(const float g, const float floorDb)
{
    return g > 0.0f ? std::fmax(20.0f * std::log10(g), floorDb) : floorDb;
}

// a ScopeSource: the interface reads the last output samples (SCOPE view) by the direct access of DPF
class DamascusPlugin : public Plugin, public damascus::ScopeSource
{
public:
    DamascusPlugin()
        : Plugin(kParamCount, kDamascusPresetCount, kStateCount)
    {
        for (uint32_t i = 0; i < kParamCount; ++i)
            fParams[i] = kDamascusRanges[i].def;
        fCore.setSampleRate(getSampleRate());
    }

protected:
    const char* getLabel() const override { return "DamascusWidener"; }
    const char* getDescription() const override
    {
        return "Stereo widener: the mids and highs of the mono sum spread between left and right by allpass "
               "filters (Thumpsten's Width), the lows in the centre, the mono sum unchanged; width and mono bass of the input.";
    }
    const char* getMaker() const override { return "Damascus"; }
    const char* getLicense() const override { return "GPL-3.0-or-later"; }
    uint32_t getVersion() const override { return d_version(1, 1, 0); }

    void initParameter(const uint32_t index, Parameter& p) override
    {
        if (index == kParamBypass)
        {
            p.initDesignation(kParameterDesignationBypass);
            return;
        }
        p.ranges.min = kDamascusRanges[index].min;
        p.ranges.max = kDamascusRanges[index].max;
        p.ranges.def = kDamascusRanges[index].def;
        p.hints = kParameterIsAutomatable;
        switch (index)
        {
        case kParamInputWidth: set(p, "Input width", "input_width", "%"); break;
        case kParamWidth:    set(p, "Width", "width", "%"); break;
        case kParamAbove:
            set(p, "Above", "above", "Hz");
            p.hints |= kParameterIsLogarithmic;
            break;
        case kParamMonoBass:
            set(p, "Input mono bass", "input_mono_bass", "Hz");
            p.hints |= kParameterIsLogarithmic;
            break;
        case kParamOutput:   set(p, "Output", "output", "dB"); break;
        case kParamMonoCheck:
            set(p, "Mono check", "mono_check", "");
            p.hints |= kParameterIsBoolean | kParameterIsInteger;
            break;
        case kParamSideCheck:
            set(p, "Side check", "side_check", "");
            p.hints |= kParameterIsBoolean | kParameterIsInteger;
            break;
        case kParamMeterIn:  output(p, "Input peak", "meter_in", "dB"); break;
        case kParamMeterL:   output(p, "Output peak L", "meter_l", "dB"); break;
        case kParamMeterR:   output(p, "Output peak R", "meter_r", "dB"); break;
        case kParamCorrelation:
            output(p, "Correlation", "correlation", "");
            p.ranges.min = -1.0f;
            p.ranges.max = 1.0f;
            p.ranges.def = 0.0f;
            break;
        }
    }

    // state of the interface (A/B comparison), saved with the project; nothing for the DSP
    void initState(const uint32_t index, State& state) override
    {
        if (index >= static_cast<uint32_t>(kStateCount))
            return;
        state.key = kStateKeys[index];
        state.defaultValue = "";
        state.label = kStateLabels[index];
        state.hints = kStateIsOnlyForUI;
    }

    void setState(const char* const key, const char* const value) override
    {
        for (int i = 0; i < kStateCount; ++i)
            if (std::strcmp(key, kStateKeys[i]) == 0)
                fStates[i] = value;
    }

    String getState(const char* const key) const override
    {
        for (int i = 0; i < kStateCount; ++i)
            if (std::strcmp(key, kStateKeys[i]) == 0)
                return fStates[i];
        return String();
    }

    void initProgramName(const uint32_t index, String& name) override
    {
        name = kDamascusPresets[index].name;
    }

    void loadProgram(const uint32_t index) override
    {
        if (index >= static_cast<uint32_t>(kDamascusPresetCount))
            return;
        for (int i = 0; i < kPresetParamCount; ++i)
            setParameterValue(i, kDamascusPresets[index].values[i]);
    }

    float getParameterValue(const uint32_t index) const override
    {
        return fParams[index];
    }

    void setParameterValue(const uint32_t index, const float value) override
    {
        if (index >= static_cast<uint32_t>(kParamFirstOutput))
            return;
        fParams[index] = value;
        fCore.setParameter(static_cast<int>(index), value);
    }

    void activate() override
    {
        fCore.reset();
        fMeterIn = fMeterL = fMeterR = 0.0f;
    }

    void sampleRateChanged(const double rate) override
    {
        fCore.setSampleRate(rate);
    }

    void run(const float** inputs, float** outputs, const uint32_t frames) override
    {
        const ScopedNoDenormals noDenormals;
        if (frames == 0)
            return;
        damascus::Meters m;
        fCore.process(inputs[0], inputs[1], outputs[0], outputs[1], frames, m);
        const float fall = std::exp(-static_cast<float>(frames) / (0.25f * static_cast<float>(getSampleRate())));
        fMeterIn = std::fmax(m.peakIn, fMeterIn * fall);
        fMeterL = std::fmax(m.peakL, fMeterL * fall);
        fMeterR = std::fmax(m.peakR, fMeterR * fall);
        fParams[kParamMeterIn] = gainToDb(fMeterIn, -60.0f);
        fParams[kParamMeterL] = gainToDb(fMeterL, -60.0f);
        fParams[kParamMeterR] = gainToDb(fMeterR, -60.0f);
        fParams[kParamCorrelation] = static_cast<float>(m.correlation);
        scope.push(outputs[0], outputs[1], frames);
    }

private:
    static void set(Parameter& p, const char* name, const char* symbol, const char* unit)
    {
        p.name = name;
        p.symbol = symbol;
        p.unit = unit;
    }

    static void output(Parameter& p, const char* name, const char* symbol, const char* unit)
    {
        p.hints = kParameterIsOutput;
        p.name = name;
        p.symbol = symbol;
        p.unit = unit;
        p.ranges.min = -60.0f;
        p.ranges.max = 6.0f;
        p.ranges.def = -60.0f;
    }

    float fParams[kParamCount];
    damascus::Widener fCore;
    String fStates[kStateCount];   // strings of the interface, only kept for the host
    float fMeterIn = 0.0f, fMeterL = 0.0f, fMeterR = 0.0f;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DamascusPlugin)
};

Plugin* createPlugin()
{
    return new DamascusPlugin();
}

END_NAMESPACE_DISTRHO
