/*
 * Damascus Widener - user interface (DPF / NanoVG).
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Everything is drawn in a logical 900 x 440 space, scaled to the window size (resizable, aspect
 * ratio kept).  Header: name, factory presets (box: click or wheel for the next one, arrows on both
 * sides), theme ETCHED | POLISHED (a preference of the user, DamascusPrefs.hpp), Bypass.  Below, left to right:
 *   1 WIDTH: Width (big knob), Above, Mono bass;
 *   2 RESPONSE: for a mono input, the level of the left and right outputs and of the side against
 *     frequency (computed from the filters of WidenCore.hpp at the rate of the host), the mono sum
 *     (always 0 dB), Above and Mono bass marked;
 *   3 OUTPUT: Output, MONO (listen to the mono sum), peak meters IN, L, R, correlation of the output.
 * Knobs (as Tinplate): drag vertically (Shift = fine), mouse wheel, double-click or Ctrl+click =
 * default, right-click = type a value (Enter / Escape).  Every control has a tooltip.  The styles of
 * the knobs, buttons, panels and tooltips are those of Tinplate.
 * Background: the pattern of Damascus steel (DamascusPattern.hpp), computed into an image when the window
 * opens, when the theme changes and when the window grows past the image; seen fully around the
 * panels, through the header, faintly in the panels.
 */

#include "DistrhoUI.hpp"
#include "DamascusParams.hpp"
#include "DamascusPattern.hpp"
#include "DamascusPrefs.hpp"
#include "WidenCore.hpp"

#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::Color;

static const float kW = 900.0f;
static const float kH = 440.0f;
static const float kPi = 3.14159265358979f;
static const float kArcStart = 0.75f * kPi;
static const float kArcSweep = 1.5f * kPi;

// ------------------------------------------------------------------------------------------------
// Themes, in the temper colours of steel (straw-bronze and violet).  Etched (dark: an etched Damascus
// blade, smoky brown) and Polished (light: the same accents on pale metal).

struct Theme {
    Color bg0, bg1, bgGlow, header0, header1, headerLine, panel0, panel1, panelEdge, panelShadow, divider;
    Color text, dim, faint, onAccent;
    Color hot, gold, deep, brandGlow;
    Color btnOn0, btnOn1, btnOff0, btnOff1, btnOnEdge, ledGlow, ledGlowEnd, ledOn, ledOff;
    Color well, plot, deepWell, hoverEdge, sel0, sel1;
    Color knobShadow, knob0, knob1, knobIn0, knobIn1, knobEdge, arcGlow, arcGlowActive, pointerGlow, pointer;
    Color grid, gridZero, sideFill, meterEdge;
    Color tipBg, tipEdge, bypassText, warn;
    // the pattern: ground and light layers (RGB 0..255), its alpha in the panels, alpha of the header over it
    damascus::Rgb steelDark, steelLight;
    float panelSteel, headerAlpha;
};

static Color withAlpha(const Color& c, const float alpha)
{
    Color t(c);
    t.alpha = alpha;
    return t;
}

static Color transparent(const Color& c)
{
    return withAlpha(c, 0.0f);
}

static const Theme kThemes[DamascusPrefs::kThemeCount] = {
    {   // Etched
        Color(14, 12, 12), Color(30, 27, 26), Color(178, 160, 236, 0.14f), Color(34, 30, 29), Color(17, 15, 14),
        Color(178, 160, 236, 0.40f),
        Color(33, 30, 29), Color(24, 22, 21), Color(68, 62, 58), Color(0, 0, 0, 0.55f), Color(68, 62, 58, 0.7f),
        Color(234, 228, 220), Color(152, 143, 134), Color(98, 92, 86), Color(250, 246, 240),
        Color(178, 160, 236), Color(230, 180, 112), Color(78, 64, 128), Color(178, 160, 236, 0.55f),
        Color(112, 96, 176), Color(70, 58, 124), Color(40, 36, 34), Color(27, 24, 23), Color(178, 160, 236, 0.8f),
        Color(196, 184, 246, 0.8f), Color(196, 184, 246, 0.0f), Color(236, 230, 255), Color(56, 50, 48),
        Color(16, 14, 13), Color(13, 11, 11), Color(10, 9, 9), Color(178, 160, 236, 0.6f),
        Color(122, 104, 190), Color(76, 62, 132),
        Color(0, 0, 0, 0.7f), Color(98, 90, 86), Color(32, 29, 28), Color(84, 77, 73), Color(27, 25, 24),
        Color(0, 0, 0, 0.6f), Color(178, 160, 236, 0.18f), Color(178, 160, 236, 0.30f), Color(178, 160, 236, 0.35f),
        Color(232, 224, 255),
        Color(84, 77, 72, 0.55f), Color(130, 120, 112, 0.8f), Color(178, 160, 236, 0.14f), Color(58, 53, 50),
        Color(10, 9, 9, 0.95f), Color(178, 160, 236, 0.6f), Color(230, 180, 112), Color(232, 96, 80),
        { 17, 15, 14 }, { 84, 78, 74 }, 0.10f, 0.72f,
    },
    {   // Polished
        Color(212, 207, 204), Color(226, 222, 219), Color(100, 80, 180, 0.07f), Color(233, 229, 226),
        Color(220, 215, 212), Color(100, 80, 180, 0.50f),
        Color(238, 234, 231), Color(229, 225, 222), Color(196, 188, 184), Color(50, 40, 60, 0.16f),
        Color(196, 188, 184, 0.8f),
        Color(36, 30, 34), Color(104, 96, 102), Color(150, 142, 146), Color(244, 240, 248),
        Color(98, 76, 182), Color(160, 104, 34), Color(58, 40, 128), Color(98, 76, 182, 0.22f),
        Color(116, 94, 196), Color(80, 60, 160), Color(240, 236, 233), Color(224, 219, 216),
        Color(98, 76, 182, 0.9f),
        Color(130, 104, 230, 0.55f), Color(130, 104, 230, 0.0f), Color(112, 84, 220), Color(196, 188, 186),
        Color(226, 221, 218), Color(240, 236, 233), Color(208, 202, 199), Color(98, 76, 182, 0.7f),
        Color(116, 94, 196), Color(80, 60, 160),
        Color(50, 40, 60, 0.30f), Color(242, 238, 235), Color(208, 202, 199), Color(238, 234, 231),
        Color(216, 211, 208),
        Color(100, 92, 110, 0.45f), Color(98, 76, 182, 0.12f), Color(98, 76, 182, 0.22f), Color(98, 76, 182, 0.18f),
        Color(80, 60, 160),
        Color(150, 140, 150, 0.35f), Color(120, 110, 118, 0.7f), Color(98, 76, 182, 0.10f), Color(190, 182, 180),
        Color(242, 238, 235, 0.97f), Color(98, 76, 182, 0.6f), Color(255, 238, 205), Color(190, 60, 40),
        { 178, 172, 168 }, { 242, 239, 236 }, 0.16f, 0.70f,
    },
};

static const char* const kThemeNames[DamascusPrefs::kThemeCount] = { "ETCHED", "POLISHED" };

// ------------------------------------------------------------------------------------------------
// Layout

struct Rect {
    float x, y, w, h;
    bool contains(const float px, const float py) const
    {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

static const Rect kSecWidth = { 16, 70, 250, 354 };
static const Rect kSecPlot  = { 278, 70, 416, 354 };
static const Rect kSecOut   = { 706, 70, 178, 354 };
static const Rect kPlot     = { 314, 112, 364, 256 };   // the response
static const Rect kPrev     = { 300, 16, 24, 26 };
static const Rect kPreset   = { 328, 16, 190, 26 };
static const Rect kNext     = { 522, 16, 24, 26 };
static const Rect kTheme    = { 592, 17, 140, 24 };
static const Rect kBypass   = { 782, 14, 98, 30 };
static const Rect kMono     = { 800, 132, 68, 32 };
static const Rect kCorr     = { 722, 396, 146, 10 };
static const float kMeterX[3] = { 752.0f, 788.0f, 824.0f };
static const float kMeterW = 12.0f, kMeterTop = 228.0f, kMeterBottom = 340.0f;
static const float kPlotDbTop = 6.0f, kPlotDbBottom = -18.0f;   // dB scale of the response

struct KnobDef {
    int param;
    float cx, cy, r;
    const char* label;
    const char* help;
};

enum { kKnobWidth = 0, kKnobAbove, kKnobBass, kKnobOutput, kNumKnobs };

static const KnobDef kKnobs[kNumKnobs] = {
    { kParamWidth, 141.0f, 182.0f, 38.0f, "WIDTH",
      "Side added from the mono sum: the mids and highs, their phase turned by allpass filters, go to "
      "the left and, inverted, to the right. The mono sum does not change. 0: off." },
    { kParamAbove, 81.0f, 330.0f, 22.0f, "ABOVE",
      "WIDTH spreads the sound above this frequency (24 dB/octave); below it, the added side is "
      "nothing and the lows stay as they come." },
    { kParamMonoBass, 201.0f, 330.0f, 22.0f, "MONO BASS",
      "High-pass on the whole side (the input's too), 12 dB/octave: the lows in mono, the mid "
      "untouched. Minimum: off." },
    { kParamOutput, 748.0f, 148.0f, 22.0f, "OUTPUT",
      "Output gain." },
};

enum Zone { kZoneIn = 0, kZoneL, kZoneR, kZoneCorr, kZonePlot, kZoneMono, kZonePreset, kZonePrev, kZoneNext,
            kZoneTheme, kZoneBypass, kNumZones };

struct ZoneDef {
    Rect r;
    const char* title;
    const char* help;
};

static const ZoneDef kZones[kNumZones] = {
    { { kMeterX[0] - 4, kMeterTop, kMeterW + 8, kMeterBottom - kMeterTop + 26 }, "INPUT",
      "Peak of the input (both channels), dBFS." },
    { { kMeterX[1] - 4, kMeterTop, kMeterW + 8, kMeterBottom - kMeterTop + 26 }, "LEFT",
      "Peak of the left output, dBFS." },
    { { kMeterX[2] - 4, kMeterTop, kMeterW + 8, kMeterBottom - kMeterTop + 26 }, "RIGHT",
      "Peak of the right output, dBFS." },
    { { 718, 380, 154, 30 }, "CORRELATION",
      "Correlation of the left and right outputs over the last 300 ms: +1 mono, 0 unrelated, -1 opposite "
      "(cancels in mono). WIDTH lowers it without cancelling: the mono sum stays the input's." },
    { kPlot, "RESPONSE",
      "For a mono input: level of the left (bronze) and right (violet) outputs, and of the side (shaded), "
      "against frequency. Their sum, the mono sum, stays at 0 dB everywhere. Dashed: ABOVE and MONO BASS." },
    { kMono, "MONO",
      "Listen to the mono sum (L + R) / 2 on both channels, to check the sound in mono." },
    { kPreset, "PRESET",
      "Factory presets: click or mouse wheel for the next one. A star: settings changed since." },
    { kPrev, "PREVIOUS PRESET", "The previous factory preset." },
    { kNext, "NEXT PRESET", "The next factory preset." },
    { kTheme, "THEME", "Colours of the window, for every project (saved as a preference)." },
    { kBypass, "BYPASS", "The input passes unchanged (crossfaded in 10 ms)." },
};

static const int kHoverZoneBase = 100;

// ------------------------------------------------------------------------------------------------

class DamascusUI : public UI
{
public:
    DamascusUI()
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT, true)
    {
        for (int i = 0; i < kParamCount; ++i)
            fValues[i] = kDamascusRanges[i].def;
        loadSharedResources();
        fFont = findFont(NANOVG_DEJAVU_SANS_TTF);
#ifdef DAMASCUS_UI_DEMO_THEME
        fTheme = DAMASCUS_UI_DEMO_THEME;   // screenshots: forced, never saved
#else
        fTheme = DamascusPrefs::loadTheme();
#endif
        fT = &kThemes[fTheme];
        fLastPaint = std::chrono::steady_clock::now();
        setGeometryConstraints(static_cast<uint>(kW * 0.6f), static_cast<uint>(kH * 0.6f), true, false, false);
#ifdef DAMASCUS_UI_DEMO
        // screenshots only (-DDAMASCUS_UI_DEMO=<hover id>): a tooltip and meters, since there is no audio
        fHover = DAMASCUS_UI_DEMO;
        fValues[kParamMeterIn] = -9.5f;
        fValues[kParamMeterL] = -8.1f;
        fValues[kParamMeterR] = -8.9f;
        fValues[kParamCorrelation] = 0.46f;
#endif
#ifdef DAMASCUS_UI_DEMO_PRESET
        fPreset = DAMASCUS_UI_DEMO_PRESET;   // screenshots: shown only (the DSP keeps its values)
        for (int i = 0; i < kPresetParamCount; ++i)
            fValues[i] = kDamascusPresets[fPreset].values[i];
#endif
    }

protected:
    // ------------------------------------------------------------------ host -> UI

    void parameterChanged(const uint32_t index, const float value) override
    {
        if (index >= kParamCount || fValues[index] == value)
            return;
#ifdef DAMASCUS_UI_DEMO
        if (index >= static_cast<uint32_t>(kParamFirstOutput))
            return;   // keep the meters of the screenshot
#endif
#ifdef DAMASCUS_UI_DEMO_PRESET
        if (index < static_cast<uint32_t>(kPresetParamCount))
            return;   // keep the preset of the screenshot
#endif
        fValues[index] = value;
        if (index < static_cast<uint32_t>(kParamFirstOutput))
            repaint();
        else
            fMetersChanged = true;
    }

    void programLoaded(const uint32_t index) override
    {
#ifdef DAMASCUS_UI_DEMO_PRESET
        return;   // keep the preset of the screenshot
#endif
        if (index >= static_cast<uint32_t>(kDamascusPresetCount))
            return;
        fPreset = static_cast<int>(index);
        for (int i = 0; i < kPresetParamCount; ++i)
            fValues[i] = kDamascusPresets[index].values[i];
        repaint();
    }

    void uiIdle() override
    {
        // meters: at most 40 repaints per second
        const auto now = std::chrono::steady_clock::now();
        if (!fMetersChanged || now - fLastPaint < std::chrono::milliseconds(24))
            return;
        fMetersChanged = false;
        fLastPaint = now;
        repaint();
    }

    // ------------------------------------------------------------------ drawing

    void onNanoDisplay() override
    {
        const float s = scaleFactor();
        ensurePattern(s);
        save();
        scale(s, s);
        drawBackground();
        drawHeader();
        drawWidthSection();
        drawPlot();
        drawOutputSection();
        for (int i = 0; i < kNumKnobs; ++i)
            drawKnob(i);
        if (fHover >= 0 && fDrag < 0 && fEdit < 0)
            drawTooltip(fHover);
        restore();
    }

    // ------------------------------------------------------------------ mouse

    bool onMouse(const MouseEvent& ev) override
    {
        const float s = scaleFactor();
        const float x = static_cast<float>(ev.pos.getX()) / s;
        const float y = static_cast<float>(ev.pos.getY()) / s;

        if (!ev.press)
        {
            if (ev.button == kMouseButtonLeft && fDrag >= 0)
            {
                editParameter(kKnobs[fDrag].param, false);
                fDrag = -1;
                repaint();
                return true;
            }
            return false;
        }
        if (fEdit >= 0)
            commitEdit(true);

        const int k = knobAt(x, y);
        if (ev.button == kMouseButtonRight)
        {
            if (k < 0)
                return false;
            fEdit = k;
            formatNumber(kKnobs[k].param, fEditText, sizeof(fEditText));
            fEditFresh = true;
            repaint();
            return true;
        }
        if (ev.button != kMouseButtonLeft)
            return false;
        if (clickButton(x, y))
            return true;
        if (k < 0)
            return false;

        const int p = kKnobs[k].param;
        const bool doubleClick = k == fLastClickTarget && ev.time - fLastClickTime < 350;
        fLastClickTarget = k;
        fLastClickTime = ev.time;
        if (doubleClick || (ev.mod & kModifierControl))
        {
            setOnce(p, kDamascusRanges[p].def);
            fLastClickTarget = -1;
            return true;
        }
        fDrag = k;
        fLastY = y;
        editParameter(p, true);
        repaint();
        return true;
    }

    bool onMotion(const MotionEvent& ev) override
    {
        const float s = scaleFactor();
        const float x = static_cast<float>(ev.pos.getX()) / s;
        const float y = static_cast<float>(ev.pos.getY()) / s;
        if (fDrag >= 0)
        {
            const int p = kKnobs[fDrag].param;
            const float pixels = (ev.mod & kModifierShift) ? 900.0f : 220.0f;
            const float norm = toNorm(p, fValues[p]) + (fLastY - y) / pixels;
            fLastY = y;
            changeValue(p, fromNorm(p, norm));
            return true;
        }
        int h = knobAt(x, y);
        if (h < 0)
            for (int z = 0; z < kNumZones; ++z)
                if (kZones[z].r.contains(x, y))
                {
                    h = kHoverZoneBase + z;
                    break;
                }
        if (h != fHover)
        {
            fHover = h;
            repaint();
        }
        return false;
    }

    bool onScroll(const ScrollEvent& ev) override
    {
        const float s = scaleFactor();
        const float x = static_cast<float>(ev.pos.getX()) / s, y = static_cast<float>(ev.pos.getY()) / s;
        const float d = static_cast<float>(ev.delta.getY());
        if (kPreset.contains(x, y))
        {
            if (d != 0.0f)
                stepPreset(d > 0.0f ? -1 : 1);
            return true;
        }
        const int k = knobAt(x, y);
        if (k < 0)
            return false;
        const int p = kKnobs[k].param;
        const float step = (ev.mod & kModifierShift) ? 0.005f : 0.025f;
        setOnce(p, fromNorm(p, toNorm(p, fValues[p]) + d * step));
        return true;
    }

    bool onKeyboard(const KeyboardEvent& ev) override
    {
        if (fEdit < 0 || !ev.press)
            return fEdit >= 0;
        if (ev.key == kKeyEnter)
            commitEdit(true);
        else if (ev.key == kKeyEscape)
            commitEdit(false);
        else if (ev.key == kKeyBackspace || ev.key == kKeyDelete)
        {
            const size_t n = std::strlen(fEditText);
            if (fEditFresh)
                fEditText[0] = '\0';
            else if (n > 0)
                fEditText[n - 1] = '\0';
            fEditFresh = false;
            repaint();
        }
        return true;
    }

    bool onCharacterInput(const CharacterInputEvent& ev) override
    {
        if (fEdit < 0)
            return false;
        char c = static_cast<char>(ev.character);
        if (c == ',')
            c = '.';
        if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+')
        {
            if (fEditFresh)
                fEditText[0] = '\0';
            fEditFresh = false;
            const size_t n = std::strlen(fEditText);
            if (n + 1 < sizeof(fEditText))
            {
                fEditText[n] = c;
                fEditText[n + 1] = '\0';
            }
            repaint();
        }
        return true;
    }

private:
    // ------------------------------------------------------------------ helpers

    float scaleFactor() const { return static_cast<float>(getWidth()) / kW; }
    double sampleRate() const { return getSampleRate() > 0.0 ? getSampleRate() : 48000.0; }

    static bool logarithmic(const int p) { return p == kParamAbove || p == kParamMonoBass; }

    static float toNorm(const int p, const float v)
    {
        const float lo = kDamascusRanges[p].min, hi = kDamascusRanges[p].max;
        const float n = logarithmic(p) ? std::log(v / lo) / std::log(hi / lo) : (v - lo) / (hi - lo);
        return std::fmin(std::fmax(n, 0.0f), 1.0f);
    }

    static float fromNorm(const int p, float n)
    {
        n = std::fmin(std::fmax(n, 0.0f), 1.0f);
        const float lo = kDamascusRanges[p].min, hi = kDamascusRanges[p].max;
        return logarithmic(p) ? lo * std::pow(hi / lo, n) : lo + n * (hi - lo);
    }

    static float clampValue(const int p, const float v)
    {
        return std::fmin(std::fmax(v, kDamascusRanges[p].min), kDamascusRanges[p].max);
    }

    void changeValue(const int p, const float v)
    {
        const float c = clampValue(p, v);
        if (fValues[p] == c)
            return;
        fValues[p] = c;
        setParameterValue(p, c);
        repaint();
    }

    void setOnce(const int p, const float v)
    {
        editParameter(p, true);
        changeValue(p, v);
        editParameter(p, false);
    }

    void toggle(const int p)
    {
        setOnce(p, fValues[p] > 0.5f ? 0.0f : 1.0f);
    }

    bool clickButton(const float x, const float y)
    {
        if (kPreset.contains(x, y) || kNext.contains(x, y))
            stepPreset(1);
        else if (kPrev.contains(x, y))
            stepPreset(-1);
        else if (kTheme.contains(x, y))
            setTheme(x < kTheme.x + kTheme.w * 0.5f ? 0 : 1);
        else if (kBypass.contains(x, y))
            toggle(kParamBypass);
        else if (kMono.contains(x, y))
            toggle(kParamMonoCheck);
        else
            return false;
        return true;
    }

    void setTheme(const int theme)
    {
        if (theme == fTheme)
            return;
        fTheme = theme;
        fT = &kThemes[fTheme];
        DamascusPrefs::saveTheme(fTheme);
        repaint();
    }

    void stepPreset(const int step)
    {
        fPreset = (fPreset + step + kDamascusPresetCount) % kDamascusPresetCount;
        for (int i = 0; i < kPresetParamCount; ++i)
            setOnce(i, kDamascusPresets[fPreset].values[i]);
        repaint();
    }

    bool presetModified() const
    {
        for (int i = 0; i < kPresetParamCount; ++i)
            if (std::fabs(fValues[i] - kDamascusPresets[fPreset].values[i]) > 1e-3f * (1.0f + std::fabs(fValues[i])))
                return true;
        return false;
    }

    void commitEdit(const bool apply)
    {
        if (fEdit < 0)
            return;
        if (apply && fEditText[0] != '\0')
        {
            // whatever the locale of the host: a dot
            std::istringstream in(fEditText);
            in.imbue(std::locale::classic());
            float v = 0.0f;
            if (in >> v && std::isfinite(v))
            {
                const int p = kKnobs[fEdit].param;
                setOnce(p, clampValue(p, v));
            }
        }
        fEdit = -1;
        repaint();
    }

    int knobAt(const float x, const float y) const
    {
        for (int i = 0; i < kNumKnobs; ++i)
        {
            const KnobDef& k = kKnobs[i];
            const float dx = x - k.cx, dy = y - k.cy, r = k.r + 10.0f;
            if (dx * dx + dy * dy <= r * r)
                return i;
        }
        return -1;
    }

    bool isOff(const int p) const
    {
        switch (p)
        {
        case kParamWidth: return fValues[p] <= 1e-3f;
        case kParamMonoBass: return fValues[p] <= kMonoBassOff + 1e-3f;
        default: return false;
        }
    }

    static void frequencyText(const double hz, char* buf, const size_t size)
    {
        if (hz >= 1000.0)
            std::snprintf(buf, size, "%.2f kHz", hz / 1000.0);
        else
            std::snprintf(buf, size, "%.0f Hz", hz);
    }

    void valueText(const int p, char* buf, const size_t size) const
    {
        const float v = fValues[p];
        if (isOff(p))
        {
            std::snprintf(buf, size, "off");
            return;
        }
        switch (p)
        {
        case kParamWidth: std::snprintf(buf, size, "%.0f %%", v); break;
        case kParamAbove:
        case kParamMonoBass: frequencyText(v, buf, size); break;
        case kParamOutput: std::snprintf(buf, size, "%+.1f dB", v); break;
        default: std::snprintf(buf, size, "%g", v); break;
        }
    }

    // the value typed by default in the entry box
    void formatNumber(const int p, char* buf, const size_t size) const
    {
        const float v = fValues[p];
        if (p == kParamOutput)
            std::snprintf(buf, size, "%.1f", v);
        else
            std::snprintf(buf, size, "%.0f", v);
        for (char* c = buf; *c; ++c)
            if (*c == ',')
                *c = '.';
    }

    // ------------------------------------------------------------------ the response

    static std::complex<double> response(const damascus::Biquad& b, const double w)
    {
        const std::complex<double> z1 = std::polar(1.0, -w), z2 = z1 * z1;
        return (b.b0 + b.b1 * z1 + b.b2 * z2) / (1.0 + b.a1 * z1 + b.a2 * z2);
    }

    // side added for a mono input of level 1 at hz, with the settings shown: the left output is 1 + c,
    // the right one 1 - c (WidenCore.hpp)
    std::complex<double> addedSide(const double hz) const
    {
        const double fs = sampleRate();
        if (hz >= 0.5 * fs)
            return 0.0;
        const double w = 2.0 * M_PI * hz / fs;
        damascus::Biquad high;
        high.highPass(fValues[kParamAbove], M_SQRT1_2, fs);
        const std::complex<double> h = response(high, w);
        std::complex<double> c = damascus::sideGain(fValues[kParamWidth]) * h * h;
        for (int k = 0; k < damascus::Widener::kSpread; ++k)
        {
            damascus::Biquad a;
            a.allPass(200.0 * std::exp2(0.5 * (k + 0.5)), 2.0, fs);
            c *= response(a, w);
        }
        if (!isOff(kParamMonoBass))
        {
            damascus::Biquad b;
            b.highPass(std::fmin(static_cast<double>(fValues[kParamMonoBass]), 0.45 * fs), M_SQRT1_2, fs);
            c *= response(b, w);
        }
        return c;
    }

    float plotX(const double hz) const
    {
        return kPlot.x + kPlot.w * static_cast<float>(std::log(hz / 20.0) / std::log(1000.0));
    }

    float plotY(const double db) const
    {
        const double d = std::fmin(std::fmax(db, static_cast<double>(kPlotDbBottom)), static_cast<double>(kPlotDbTop));
        return kPlot.y + kPlot.h * static_cast<float>((kPlotDbTop - d) / (kPlotDbTop - kPlotDbBottom));
    }

    // ------------------------------------------------------------------ drawing helpers

    void label(const float x, const float y, const float size, const Color& c, const int align,
               const char* str, const float spacing = 0.0f)
    {
        fontFaceId(fFont);
        fontSize(size);
        textLetterSpacing(spacing);
        fillColor(c);
        textAlign(align);
        text(x, y, str, nullptr);
    }

    void panel(const Rect& r)
    {
        beginPath();
        rect(r.x - 10, r.y - 10, r.w + 20, r.h + 24);
        roundedRect(r.x, r.y, r.w, r.h, 8);
        pathWinding(CW);
        fillPaint(boxGradient(r.x, r.y + 3, r.w, r.h, 10, 14, fT->panelShadow, transparent(fT->panelShadow)));
        fill();
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 8);
        fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h, fT->panel0, fT->panel1));
        fill();
        if (fPattern.isValid())
            steel(fT->panelSteel);   // the same path: the steel, faint
        strokeWidth(1.0f);
        strokeColor(fT->panelEdge);
        stroke();
    }

    void sectionTitle(const Rect& r, const char* number, const char* title, const char* subtitle)
    {
        const float cx = r.x + 18, cy = r.y + 17;
        beginPath();
        circle(cx, cy, 8.5f);
        fillPaint(linearGradient(0, cy - 8, 0, cy + 8, fT->hot, fT->deep));
        fill();
        label(cx, cy + 0.5f, 10, fT->onAccent, ALIGN_CENTER | ALIGN_MIDDLE, number);
        label(cx + 15, cy, 11, fT->text, ALIGN_LEFT | ALIGN_MIDDLE, title, 2);
        label(r.x + r.w - 12, cy, 9, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, subtitle, 0.5f);
    }

    void flowArrow(const float x, const float y)
    {
        beginPath();
        moveTo(x - 3, y - 7);
        lineTo(x + 4, y);
        lineTo(x - 3, y + 7);
        closePath();
        fillColor(fT->brandGlow);
        fill();
    }

    int hoverOf(const Rect& r) const
    {
        for (int z = 0; z < kNumZones; ++z)
            if (kZones[z].r.x == r.x && kZones[z].r.y == r.y)
                return kHoverZoneBase + z;
        return -2;
    }

    void button(const Rect& r, const bool on, const char* str, const float size = 11.0f)
    {
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 5);
        fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h, on ? fT->btnOn0 : fT->btnOff0, on ? fT->btnOn1 : fT->btnOff1));
        fill();
        strokeWidth(1.0f);
        strokeColor(on ? fT->btnOnEdge : fHover == hoverOf(r) ? fT->hoverEdge : fT->panelEdge);
        stroke();
        if (str)
            label(r.x + r.w * 0.5f, r.y + r.h * 0.5f, size, on ? fT->onAccent : fT->dim, ALIGN_CENTER | ALIGN_MIDDLE,
                  str, 1);
    }

    void led(const float x, const float y, const bool on)
    {
        if (on)
        {
            beginPath();
            circle(x, y, 10);
            fillPaint(radialGradient(x, y, 2, 10, fT->ledGlow, fT->ledGlowEnd));
            fill();
        }
        beginPath();
        circle(x, y, 4.0f);
        fillColor(on ? fT->ledOn : fT->ledOff);
        fill();
    }

    void segmented(const Rect& r, const char* const* labels, const int count, const int selected, const float size)
    {
        const float sw = r.w / count;
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 5);
        fillColor(fT->well);
        fill();
        strokeWidth(1.0f);
        strokeColor(fHover == hoverOf(r) ? fT->hoverEdge : fT->panelEdge);
        stroke();
        for (int i = 0; i < count; ++i)
        {
            if (i == selected)
            {
                beginPath();
                roundedRect(r.x + i * sw + 1.5f, r.y + 1.5f, sw - 3.0f, r.h - 3.0f, 4);
                fillPaint(linearGradient(0, r.y, 0, r.y + r.h, fT->sel0, fT->sel1));
                fill();
            }
            label(r.x + (i + 0.5f) * sw, r.y + r.h * 0.5f, size, i == selected ? fT->onAccent : fT->dim,
                  ALIGN_CENTER | ALIGN_MIDDLE, labels[i], 0.5f);
        }
    }

    void arrowButton(const Rect& r, const bool right)
    {
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 5);
        fillColor(fT->well);
        fill();
        strokeWidth(1.0f);
        strokeColor(fHover == hoverOf(r) ? fT->hoverEdge : fT->panelEdge);
        stroke();
        const float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f, d = right ? 1.0f : -1.0f;
        beginPath();
        moveTo(cx - 3 * d, cy - 5);
        lineTo(cx + 3.5f * d, cy);
        lineTo(cx - 3 * d, cy + 5);
        closePath();
        fillColor(fHover == hoverOf(r) ? fT->gold : fT->dim);
        fill();
    }

    // ------------------------------------------------------------------ parts

    // the pattern for the theme, at least as fine as the window (pixels per logical unit), at most 2
    void ensurePattern(const float windowScale)
    {
        const double need = std::fmin(2.0, std::fmax(1.0, std::ceil(windowScale * 2.0 - 0.25) * 0.5));
        if (fPatternTheme == fTheme && fPattern.isValid() && need <= fPatternScale)
            return;
        const int w = static_cast<int>(kW * need), h = static_cast<int>(kH * need);
        std::vector<uint8_t> rgba;
        damascus::makePattern(w, h, need, fT->steelDark, fT->steelLight, rgba);
        fPattern = createImageFromRGBA(static_cast<uint>(w), static_cast<uint>(h), rgba.data(), IMAGE_GENERATE_MIPMAPS);
        fPatternTheme = fTheme;
        fPatternScale = need;
    }

    void steel(const float alpha)
    {
        fillPaint(imagePattern(0, 0, kW, kH, 0.0f, fPattern, alpha));
        fill();
    }

    void drawBackground()
    {
        beginPath();
        rect(0, 0, kW, kH);
        if (fPattern.isValid())
            steel(1.0f);
        else
        {
            fillPaint(linearGradient(0, 0, 0, kH, fT->bg1, fT->bg0));
            fill();
        }
        // darker at the bottom, and the glow
        beginPath();
        rect(0, 0, kW, kH);
        fillPaint(linearGradient(0, 0, 0, kH, transparent(fT->bg0), withAlpha(fT->bg0, 0.45f)));
        fill();
        beginPath();
        rect(0, 0, kW, kH);
        fillPaint(radialGradient(kW * 0.5f, kH + 60, 40, 460, fT->bgGlow, transparent(fT->bgGlow)));
        fill();
        panel(kSecWidth);
        panel(kSecPlot);
        panel(kSecOut);
        flowArrow(kSecWidth.x + kSecWidth.w + 6, kSecWidth.y + kSecWidth.h * 0.5f);
        flowArrow(kSecPlot.x + kSecPlot.w + 6, kSecPlot.y + kSecPlot.h * 0.5f);
    }

    void drawHeader()
    {
        beginPath();
        rect(0, 0, kW, 56);   // the steel shows through
        fillPaint(linearGradient(0, 0, 0, 56, withAlpha(fT->header0, fT->headerAlpha), withAlpha(fT->header1, fT->headerAlpha)));
        fill();
        beginPath();
        moveTo(0, 56.5f);
        lineTo(kW, 56.5f);
        strokeColor(fT->headerLine);
        strokeWidth(1.0f);
        stroke();

        fontFaceId(fFont);
        fontSize(26);
        textLetterSpacing(4);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fontBlur(10);
        fillColor(fT->brandGlow);
        text(24, 29, "DAMASCUS", nullptr);
        fontBlur(0);
        fillPaint(linearGradient(24, 14, 200, 44, fT->gold, fT->hot));
        text(24, 29, "DAMASCUS", nullptr);
        label(212, 31, 10, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, "WIDENER", 2.5f);

        arrowButton(kPrev, false);
        arrowButton(kNext, true);
        beginPath();
        roundedRect(kPreset.x, kPreset.y, kPreset.w, kPreset.h, 5);
        fillColor(fT->well);
        fill();
        strokeWidth(1.0f);
        strokeColor(fHover == hoverOf(kPreset) ? fT->hoverEdge : fT->panelEdge);
        stroke();
        char name[64];
        std::snprintf(name, sizeof(name), "%s%s", kDamascusPresets[fPreset].name, presetModified() ? " *" : "");
        label(kPreset.x + 12, kPreset.y + kPreset.h * 0.5f, 12, fT->text, ALIGN_LEFT | ALIGN_MIDDLE, name, 0.5f);

        segmented(kTheme, kThemeNames, DamascusPrefs::kThemeCount, fTheme, 9);

        const bool bypassed = fValues[kParamBypass] > 0.5f;
        button(kBypass, bypassed, nullptr);
        led(kBypass.x + 16, kBypass.y + kBypass.h * 0.5f, !bypassed);
        label(kBypass.x + kBypass.w * 0.5f + 9, kBypass.y + kBypass.h * 0.5f, 11.5f, bypassed ? fT->bypassText : fT->text,
              ALIGN_CENTER | ALIGN_MIDDLE, bypassed ? "BYPASSED" : "ACTIVE", 1.8f);
    }

    void drawWidthSection()
    {
        sectionTitle(kSecWidth, "1", "WIDTH", "spread of the mid");
    }

    void drawOutputSection()
    {
        sectionTitle(kSecOut, "3", "OUTPUT", "level, check");
        const bool mono = fValues[kParamMonoCheck] > 0.5f;
        button(kMono, mono, "MONO", 11);

        meterBar(0, "IN", fValues[kParamMeterIn], fT->dim);
        meterBar(1, "L", fValues[kParamMeterL], fT->gold);
        meterBar(2, "R", fValues[kParamMeterR], fT->hot);
        const float h = kMeterBottom - kMeterTop;
        const float marks[] = { 0.0f, -12.0f, -24.0f, -36.0f, -48.0f, -60.0f };
        for (const float db : marks)
        {
            const float y = kMeterBottom - 1.5f - (h - 3.0f) * ((db + 60.0f) / 66.0f);
            char b[8];
            std::snprintf(b, sizeof(b), "%.0f", db);
            label(kMeterX[0] - 5.0f, y, 7, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, b);
        }

        // correlation: -1 .. +1, the bar from 0
        const float c = std::fmin(std::fmax(fValues[kParamCorrelation], -1.0f), 1.0f);
        char v[16];
        std::snprintf(v, sizeof(v), "%+.2f", c);
        label(kCorr.x, kCorr.y - 9, 8, fT->text, ALIGN_LEFT | ALIGN_MIDDLE, "CORRELATION", 1);
        label(kCorr.x + kCorr.w, kCorr.y - 9, 9, c < 0.0f ? fT->warn : fT->dim, ALIGN_RIGHT | ALIGN_MIDDLE, v);
        beginPath();
        roundedRect(kCorr.x, kCorr.y, kCorr.w, kCorr.h, 2);
        fillColor(fT->deepWell);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->meterEdge);
        stroke();
        const float mid = kCorr.x + kCorr.w * 0.5f, end = mid + c * (kCorr.w * 0.5f - 1.5f);
        if (std::fabs(end - mid) > 0.5f)
        {
            beginPath();
            rect(std::fmin(mid, end), kCorr.y + 1.5f, std::fabs(end - mid), kCorr.h - 3.0f);
            fillColor(c < 0.0f ? fT->warn : fT->hot);
            fill();
        }
        beginPath();
        moveTo(mid + 0.5f, kCorr.y - 2);
        lineTo(mid + 0.5f, kCorr.y + kCorr.h + 2);
        strokeColor(fT->gridZero);
        stroke();
        label(kCorr.x, kCorr.y + kCorr.h + 8, 7, fT->faint, ALIGN_LEFT | ALIGN_MIDDLE, "-1");
        label(kCorr.x + kCorr.w, kCorr.y + kCorr.h + 8, 7, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, "+1");
    }

    void meterBar(const int row, const char* name, const float db, const Color& top)
    {
        const float x = kMeterX[row], h = kMeterBottom - kMeterTop;
        beginPath();
        roundedRect(x, kMeterTop, kMeterW, h, 2);
        fillColor(fT->deepWell);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->meterEdge);
        stroke();
        const float f = std::fmin(std::fmax((db + 60.0f) / 66.0f, 0.0f), 1.0f);
        if (f > 0.002f)
        {
            const float y = kMeterBottom - 1.5f - (h - 3.0f) * f;
            beginPath();
            roundedRect(x + 1.5f, y, kMeterW - 3.0f, kMeterBottom - 1.5f - y, 1.5f);
            fillPaint(linearGradient(0, kMeterBottom, 0, kMeterTop, fT->deep, top));
            fill();
        }
        const float y0 = kMeterBottom - 1.5f - (h - 3.0f) * (60.0f / 66.0f);
        beginPath();
        moveTo(x - 2, y0 + 0.5f);
        lineTo(x + kMeterW + 2, y0 + 0.5f);
        strokeColor(fT->gridZero);
        stroke();
        label(x + kMeterW * 0.5f, kMeterBottom + 14.0f, 8, fT->text, ALIGN_CENTER | ALIGN_MIDDLE, name);
    }

    void dashedVertical(const float x, const Color& c)
    {
        for (float y = kPlot.y; y < kPlot.y + kPlot.h; y += 8.0f)
        {
            beginPath();
            moveTo(x, y);
            lineTo(x, std::fmin(y + 4.0f, kPlot.y + kPlot.h));
            strokeWidth(1.0f);
            strokeColor(c);
            stroke();
        }
    }

    void drawPlot()
    {
        sectionTitle(kSecPlot, "2", "RESPONSE", "for a mono input");
        beginPath();
        roundedRect(kPlot.x, kPlot.y, kPlot.w, kPlot.h, 4);
        fillColor(fT->plot);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->meterEdge);
        stroke();

        // grid: octaves of 20 Hz labelled at 20, 100, 1k, 10k; every 6 dB
        const double freqs[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
        for (const double f : freqs)
        {
            const float x = plotX(f);
            beginPath();
            moveTo(x + 0.5f, kPlot.y);
            lineTo(x + 0.5f, kPlot.y + kPlot.h);
            strokeColor(fT->grid);
            stroke();
            char b[8];
            if (f >= 1000.0)
                std::snprintf(b, sizeof(b), "%.0fk", f / 1000.0);
            else
                std::snprintf(b, sizeof(b), "%.0f", f);
            label(x, kPlot.y + kPlot.h + 11, 8, fT->faint, ALIGN_CENTER | ALIGN_MIDDLE, b);
        }
        for (float db = kPlotDbTop; db >= kPlotDbBottom - 0.1f; db -= 6.0f)
        {
            const float y = plotY(db);
            beginPath();
            moveTo(kPlot.x, y + 0.5f);
            lineTo(kPlot.x + kPlot.w, y + 0.5f);
            strokeColor(db == 0.0f ? fT->gridZero : fT->grid);
            stroke();
            char b[8];
            std::snprintf(b, sizeof(b), "%+.0f", db);
            label(kPlot.x - 5, y, 8, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, db == 0.0f ? "0" : b);
        }

        // curves
        static const int n = 280;
        float yl[n + 1], yr[n + 1], ys[n + 1], xs[n + 1];
        for (int i = 0; i <= n; ++i)
        {
            const double hz = 20.0 * std::pow(1000.0, static_cast<double>(i) / n);
            const std::complex<double> c = addedSide(hz);
            xs[i] = kPlot.x + kPlot.w * static_cast<float>(i) / n;
            yl[i] = plotY(20.0 * std::log10(std::fmax(std::abs(1.0 + c), 1e-6)));
            yr[i] = plotY(20.0 * std::log10(std::fmax(std::abs(1.0 - c), 1e-6)));
            ys[i] = plotY(20.0 * std::log10(std::fmax(std::abs(c), 1e-6)));
        }
        save();
        scissor(kPlot.x, kPlot.y, kPlot.w, kPlot.h);
        // side: shaded from the bottom
        beginPath();
        moveTo(xs[0], kPlot.y + kPlot.h);
        for (int i = 0; i <= n; ++i)
            lineTo(xs[i], ys[i]);
        lineTo(xs[n], kPlot.y + kPlot.h);
        closePath();
        fillColor(fT->sideFill);
        fill();
        // mono sum: 0 dB everywhere
        beginPath();
        moveTo(kPlot.x, plotY(0.0) + 0.5f);
        lineTo(kPlot.x + kPlot.w, plotY(0.0) + 0.5f);
        strokeWidth(1.5f);
        strokeColor(fT->dim);
        stroke();
        const float* const curves[2] = { yr, yl };
        const Color* const colours[2] = { &fT->hot, &fT->gold };
        for (int k = 0; k < 2; ++k)
        {
            beginPath();
            moveTo(xs[0], curves[k][0]);
            for (int i = 1; i <= n; ++i)
                lineTo(xs[i], curves[k][i]);
            lineJoin(ROUND);
            strokeWidth(1.8f);
            strokeColor(*colours[k]);
            stroke();
        }
        if (!isOff(kParamWidth))
            dashedVertical(plotX(fValues[kParamAbove]), fT->gold);
        if (!isOff(kParamMonoBass))
            dashedVertical(plotX(fValues[kParamMonoBass]), fT->hot);
        restore();

        // legend
        const float ly = kPlot.y + kPlot.h + 30.0f;
        legend(kPlot.x + 4, ly, fT->gold, "LEFT");
        legend(kPlot.x + 72, ly, fT->hot, "RIGHT");
        legend(kPlot.x + 146, ly, fT->dim, "MONO SUM");
        beginPath();
        rect(kPlot.x + 244, ly - 4, 14, 8);
        fillColor(fT->sideFill);
        fill();
        label(kPlot.x + 263, ly, 8, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, "SIDE", 0.5f);
    }

    void legend(const float x, const float y, const Color& c, const char* name)
    {
        beginPath();
        moveTo(x, y + 0.5f);
        lineTo(x + 14, y + 0.5f);
        strokeWidth(2.0f);
        strokeColor(c);
        stroke();
        label(x + 19, y, 8, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, name, 0.5f);
    }

    void drawKnob(const int i)
    {
        const KnobDef& k = kKnobs[i];
        const int p = k.param;
        const bool active = i == fHover || i == fDrag || i == fEdit;
        const float n = toNorm(p, fValues[p]);
        const float a = kArcStart + n * kArcSweep;
        const bool big = k.r >= 30.0f;
        const float track = k.r + (big ? 9.0f : 6.0f);
        const float tw = big ? 5.0f : 3.5f;

        beginPath();
        arc(k.cx, k.cy, track, kArcStart, kArcStart + kArcSweep, CW);
        lineCap(ROUND);
        strokeWidth(tw);
        strokeColor(fT->deepWell);
        stroke();
        if (n > 0.001f)
        {
            beginPath();
            arc(k.cx, k.cy, track, kArcStart, a, CW);
            strokeWidth(tw * 3.2f);
            strokeColor(active ? fT->arcGlowActive : fT->arcGlow);
            stroke();
            beginPath();
            arc(k.cx, k.cy, track, kArcStart, a, CW);
            strokeWidth(tw);
            strokePaint(linearGradient(k.cx - track, k.cy + track, k.cx + track, k.cy - track, fT->deep,
                                       active ? fT->gold : fT->hot));
            stroke();
        }

        beginPath();
        circle(k.cx, k.cy + 4, k.r + 2);
        fillPaint(radialGradient(k.cx, k.cy + 4, k.r - 4, k.r + 8, fT->knobShadow, transparent(fT->knobShadow)));
        fill();
        beginPath();
        circle(k.cx, k.cy, k.r);
        fillPaint(linearGradient(k.cx, k.cy - k.r, k.cx, k.cy + k.r, fT->knob0, fT->knob1));
        fill();
        beginPath();
        circle(k.cx, k.cy, k.r * 0.84f);
        fillPaint(radialGradient(k.cx - k.r * 0.3f, k.cy - k.r * 0.4f, 2, k.r * 1.1f, fT->knobIn0, fT->knobIn1));
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->knobEdge);
        stroke();

        const float ca = std::cos(a), sa = std::sin(a);
        beginPath();
        moveTo(k.cx + ca * k.r * 0.30f, k.cy + sa * k.r * 0.30f);
        lineTo(k.cx + ca * k.r * 0.78f, k.cy + sa * k.r * 0.78f);
        lineCap(ROUND);
        strokeWidth(big ? 4.0f : 3.0f);
        strokeColor(fT->pointerGlow);
        stroke();
        strokeWidth(big ? 2.2f : 1.8f);
        strokeColor(active ? fT->gold : fT->pointer);
        stroke();

        char buf[48];
        valueText(p, buf, sizeof(buf));
        const float gap = big ? 24.0f : 17.0f;
        label(k.cx, k.cy + k.r + gap, big ? 12.5f : 11, fT->text, ALIGN_CENTER | ALIGN_MIDDLE, k.label, big ? 3 : 1.5f);
        const float vx = k.cx, vy = k.cy + k.r + gap + (big ? 16.0f : 15.0f);
        if (i == fEdit)
        {
            const float bw = 76.0f, bx = vx - bw * 0.5f;
            beginPath();
            roundedRect(bx, vy - 10, bw, 20, 4);
            fillColor(fT->deepWell);
            fill();
            strokeWidth(1.0f);
            strokeColor(fT->gold);
            stroke();
            char e[40];
            std::snprintf(e, sizeof(e), "%s_", fEditText);
            label(bx + bw * 0.5f, vy, 12, fT->gold, ALIGN_CENTER | ALIGN_MIDDLE, e);
        }
        else
            label(vx, vy, big ? 12 : 11, active ? fT->gold : fT->dim, ALIGN_CENTER | ALIGN_MIDDLE, buf);
    }

    void drawTooltip(const int hover)
    {
        char title[128];
        const char* help;
        Rect anchor;
        if (hover < kHoverZoneBase)
        {
            const KnobDef& d = kKnobs[hover];
            char v[48];
            valueText(d.param, v, sizeof(v));
            std::snprintf(title, sizeof(title), "%s  %s", d.label, v);
            help = d.help;
            const float r = d.r + 10;
            anchor = { d.cx - r, d.cy - r, 2 * r, 2 * r };
        }
        else
        {
            const int zone = hover - kHoverZoneBase;
            const ZoneDef& z = kZones[zone];
            if (zone == kZoneIn || zone == kZoneL || zone == kZoneR)
            {
                const float db = fValues[zone == kZoneIn ? kParamMeterIn : zone == kZoneL ? kParamMeterL : kParamMeterR];
                if (db <= -59.9f)
                    std::snprintf(title, sizeof(title), "%s  -inf", z.title);
                else
                    std::snprintf(title, sizeof(title), "%s  %.1f dBFS", z.title, db);
            }
            else if (zone == kZoneCorr)
                std::snprintf(title, sizeof(title), "%s  %+.2f", z.title, fValues[kParamCorrelation]);
            else
                std::snprintf(title, sizeof(title), "%s", z.title);
            help = z.help;
            anchor = z.r;
        }

        const float w = 290.0f, pad = 10.0f;
        fontFaceId(fFont);
        fontSize(10);
        textLetterSpacing(0);
        textAlign(ALIGN_LEFT | ALIGN_TOP);
        float bounds[4];
        textBoxBounds(0, 0, w - 2 * pad, help, nullptr, bounds);
        const float h = 26.0f + (bounds[3] - bounds[1]) + 6.0f;
        float x = anchor.x + anchor.w * 0.5f - w * 0.5f;
        x = std::fmin(std::fmax(x, 6.0f), kW - w - 6.0f);
        float y = anchor.y + anchor.h + 6.0f;
        if (y + h > kH - 4.0f)
            y = anchor.y - h - 6.0f;
        if (y < 4.0f)
            y = 4.0f;

        beginPath();
        roundedRect(x, y, w, h, 6);
        fillColor(fT->tipBg);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->tipEdge);
        stroke();
        label(x + pad, y + 13, 11, fT->gold, ALIGN_LEFT | ALIGN_MIDDLE, title, 0.5f);
        fontSize(10);
        textLetterSpacing(0);
        fillColor(fT->text);
        textAlign(ALIGN_LEFT | ALIGN_TOP);
        textBox(x + pad, y + 24, w - 2 * pad, help, nullptr);
    }

    // ------------------------------------------------------------------ state

    float fValues[kParamCount];
    int fTheme = DamascusPrefs::kThemeEtched;
    const Theme* fT = &kThemes[DamascusPrefs::kThemeEtched];
    FontId fFont = 0;
    int fDrag = -1, fHover = -1, fEdit = -1;
    int fLastClickTarget = -1;
    uint fLastClickTime = 0;
    float fLastY = 0.0f;
    int fPreset = 0;
    char fEditText[32] = {};
    bool fEditFresh = false;
    bool fMetersChanged = false;
    std::chrono::steady_clock::time_point fLastPaint;
    NanoImage fPattern;
    int fPatternTheme = -1;
    double fPatternScale = 0.0;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DamascusUI)
};

UI* createUI()
{
    return new DamascusUI();
}

END_NAMESPACE_DISTRHO
