<p align="center"><img src="doc/logo/logo_256.png" width="128" alt="Damascus Widener logo"></p>

# Damascus Widener

A **mono-compatible stereo widener** for VST3, CLAP and LV2. The mids and highs of the mid signal go
through a chain of allpass filters and are added to the left channel and subtracted from the right
one: the channels differ and the sound gets wide, but their sum, **the mono sound, stays exactly the
input's**. Nothing cancels in mono, and the lows below a frequency you choose stay in the centre.
The algorithm is the *Width* of the [Thumpsten](https://github.com/tterraz-vibe-audio/thumpsten) kick
generator, applied to any track.

![Damascus Widener, Etched theme, Default preset](doc/captures/etched.png)

**Download**: [latest release](https://github.com/tterraz-vibe-audio/damascus_widener/releases/latest)
(Windows installer, Windows and Linux archives, manuals).

> **Status**: version 1.1.0. Not yet tried systematically in the various hosts; factory presets not
> yet tuned by ear on music. Reports are welcome.

## Features

- **Input** (the input's own stereo; the mid and the added side untouched):
  - **Width** (0-100 %, default 100): level of the side of the input; 0 makes the input mono.
  - **Mono bass** (off, 20 Hz - 20 kHz): a high-pass on the side of the input: its stereo made mono
    below this frequency. The added side vanishes in the mono sum, so an Above lower than Input mono
    bass gives wide lows that lose nothing on club subwoofers fed with the mono sum.
- **Widen** (the side added from the mid):
  - **Width** (0-100 %): *g* = width / 100 / √2.
  - **Above** (100 Hz - 2 kHz): the widening starts above this frequency (24 dB/octave); the lows
    stay as they come.
- **Mono-compatible by construction**: L' = m + side, R' = m − side, so L' + R' = L + R whatever the
  settings. With Width 0, Input width 100 % and Input mono bass off, the output is the input, sample for sample.
- **Response** display: for a mono input, the level of the left and right outputs and of the side
  over the frequency, the mono sum at 0 dB, Above and Input mono bass marked.
- **Scope** tab next to the response: the output as a vectorscope (mid up, side across), automatic
  gain; the plugin copies its output for it only while it is shown (LV2: the host needs
  instance-access).
- **Output**: gain, **Mono** and **Side** buttons to hear the mono sum or the side alone, peak meters,
  **correlation** meter.
- **Factory presets**, among them *Club bass* (Input mono bass 150 Hz, Above 100 Hz, Width 50 %).
- **Presets**: factory presets and your own (drop-down list: save, replace, delete; plain text files
  shared by every project of the computer), **A / B** comparison saved with the project, **Random**.
- **Interface**: dark (Etched) and light (Polished) themes over a pattern of Damascus steel, tooltips
  everywhere, keyboard entry of values, resizable window. No latency.

![Polished theme, Wide, mono bass preset](doc/captures/polished.png)

## Formats

| Platform | Formats |
|---|---|
| Windows 64-bit | VST3, CLAP (installer included) |
| Linux x86-64 | VST3, CLAP, LV2 |

## Installation

**Windows**: run `Damascus-Widener-<version>-setup.exe` from the release (VST3, optional CLAP and user
manuals; uninstaller in Windows settings). Manually: copy the `damascus_widener.vst3` folder to
`C:\Program Files\Common Files\VST3\` and `damascus_widener.clap` to `C:\Program Files\Common Files\CLAP\`.

**Linux**: unpack the `…-linux-x86_64.tar.gz` of the release and copy `damascus_widener.vst3` to
`~/.vst3/`, `damascus_widener.clap` to `~/.clap/` or `damascus_widener.lv2` to `~/.lv2/`.

## Documentation

- **User manual**: [`doc/manual.pdf`](doc/manual.pdf) (English), [`doc/manuel.pdf`](doc/manuel.pdf)
  (French): every setting, the presets, tips, and a description of the algorithm.
- Developer notes (French): [`LISEZMOI.md`](LISEZMOI.md).

## Building

From Linux with MinGW-w64 (`-posix`), git, and optionally NSIS: `./build.sh` clones DPF at the tested
commit, applies `patches/`, runs the tests, and builds the Windows and Linux binaries and the installer
into `bin/` (the installer takes the compiled manuals: compile them first). `build/render` plays a WAV
file through the widener (options at the top of `tools/render.cpp`); `build/pattern_preview` writes the
background pattern as an image.

```sh
cd doc && for m in manual manuel; do pdflatex $m.tex && pdflatex $m.tex && pdflatex $m.tex; done
cd .. && ./build.sh
```

## Tests

`tests/test_dsp.cpp` (148 checks), built twice (strict, and with the plugin's `-O3 -ffast-math`):
output identical to the bit to Thumpsten's Width for a mono input (3 sample rates, 5 widths,
4 frequencies, Input mono bass off and on), identity at Width 0 and in bypass, mono sum kept while the settings move, lows kept
in the centre, side level, Input width and Input mono bass (the input's side scaled or cut, the added side untouched), meters and correlation, mono and side checks, stability from 22 to
192 kHz, gliding of Above. Also `tests/test_prefs.cpp` and `tests/test_user_presets.cpp`. Steinberg's VST3 validator passes 47/47 on
the Linux and Windows builds.

## Licence

GPL-3.0-or-later (`COPYING`). The binaries also contain DPF (ISC), NanoVG (zlib), pugl (ISC), the
CLAP (MIT) and LV2 (ISC) headers, the DejaVu Sans font and stb (public domain): their notices are in
`THIRD_PARTY_LICENSES.txt`.
