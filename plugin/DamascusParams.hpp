/*
 * Damascus Widener - parameters and factory presets, shared by the DSP, the UI and the tests.
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef DAMASCUS_PARAMS_HPP_INCLUDED
#define DAMASCUS_PARAMS_HPP_INCLUDED

// order of 1.1.0 (no project used 1.0.0, whose order was width, above, mono bass, output, ...)
enum DamascusParam {
    // 1 INPUT: the side of the input
    kParamInputWidth = 0,  // the side of the input is scaled by this, % (0 = input made mono, 100 = untouched)
    kParamMonoBass,        // input mono bass: the side of the input is high-passed at this frequency, Hz (min = off)
    // 2 WIDEN: the side added from the mid
    kParamWidth,       // side added from the mid, % (0 = off; Thumpsten's law: gain 0.01 x width / sqrt 2)
    kParamAbove,       // the mid is spread above this frequency, Hz (high-pass of the added side)
    kParamOutput,      // output gain, dB
    kParamMonoCheck,   // listen to the mono sum (L + R) / 2 on both channels (0/1)
    kParamSideCheck,   // listen to the side (L - R) / 2 on both channels (0/1; wins over the mono check)
    kParamBypass,      // host bypass
    // outputs
    kParamMeterIn,     // input peak, dBFS
    kParamMeterL,      // output peak, left, dBFS
    kParamMeterR,      // output peak, right, dBFS
    kParamCorrelation, // correlation of the output channels, -1 .. 1 (0 when silent)
    kParamCount
};

static const int kParamFirstOutput = kParamMeterIn;
static const int kPresetParamCount = kParamOutput + 1;   // the settings a preset holds

struct DamascusRange { float min, max, def; };

static const DamascusRange kDamascusRanges[kParamCount] = {
    {    0.0f,  100.0f,  100.0f },   // input width, %
    {   20.0f, 20000.0f,  20.0f },   // input mono bass, Hz (20 = off)
    {    0.0f,  100.0f,   50.0f },   // width, %
    {  100.0f, 2000.0f,  300.0f },   // above, Hz (Thumpsten: 100 .. 2000, default 300)
    {  -24.0f,   12.0f,    0.0f },   // output, dB
    {    0.0f,    1.0f,    0.0f },   // mono check
    {    0.0f,    1.0f,    0.0f },   // side check
    {    0.0f,    1.0f,    0.0f },   // bypass
    {  -60.0f,    6.0f,  -60.0f },   // meter in
    {  -60.0f,    6.0f,  -60.0f },   // meter L
    {  -60.0f,    6.0f,  -60.0f },   // meter R
    {   -1.0f,    1.0f,    0.0f },   // correlation
};

// states saved with the project (interface only): the A/B comparison, the view of section 3
enum { kStateAB = 0, kStateView, kStateCount };
static const char* const kStateKeys[kStateCount] = { "ab", "view" };
static const char* const kStateLabels[kStateCount] = { "A/B comparison", "View" };

static const float kMonoBassOff = 20.0f;   // mono bass at its minimum: no filter

struct DamascusPreset {
    const char* name;
    float values[kPresetParamCount];   // input width, input mono bass, width, above, output
};

static const DamascusPreset kDamascusPresets[] = {
    { "Default",          { 100.0f,  20.0f,  50.0f,  300.0f, 0.0f } },
    { "Subtle",           { 100.0f,  20.0f,  25.0f,  500.0f, 0.0f } },
    { "Wide",             { 100.0f,  20.0f, 100.0f,  200.0f, 0.0f } },
    { "Highs only",       { 100.0f,  20.0f, 100.0f, 1500.0f, 0.0f } },
    { "Wide, mono bass",  { 100.0f, 120.0f, 100.0f,  300.0f, 0.0f } },
    { "Mono bass only",   { 100.0f, 150.0f,   0.0f,  300.0f, 0.0f } },
    { "Club bass",        { 100.0f, 150.0f,  50.0f,  100.0f, 0.0f } },
};

static const int kDamascusPresetCount = static_cast<int>(sizeof(kDamascusPresets) / sizeof(kDamascusPresets[0]));

#endif
