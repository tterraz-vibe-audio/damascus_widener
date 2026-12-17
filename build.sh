#!/bin/sh
# Damascus Widener - build everything from Linux.
#   ./build.sh            DSP tests, render tool, Windows (VST3, CLAP), Linux (VST3, CLAP, LV2)
#   ./build.sh windows    tests + Windows only
# Copyright (C) 2026 Damascus authors - SPDX-License-Identifier: GPL-3.0-or-later
set -e
cd "$(dirname "$0")"
JOBS=${JOBS:-7}
[ -d dpf/dgl ] || git clone --recursive https://github.com/DISTRHO/DPF.git dpf
# DPF version used and tested (that of Tinplate); local fixes in patches/ (applied once)
git -C dpf checkout -q 4238e1c7f0351bbe488d79f0899c540543ac7583 2>/dev/null || true
for p in patches/*.patch; do
    git -C dpf apply --reverse --check "../$p" 2>/dev/null || git -C dpf apply "../$p"
done

mkdir -p build
echo "== DSP tests, strict floating point"
g++ -O2 -std=gnu++17 -Wall -Wextra -Iplugin tests/test_dsp.cpp -o build/test_dsp
./build/test_dsp
echo "== DSP tests, options of the plugin (DPF: -O3 -ffast-math)"
FAST="-O3 -ffast-math -mtune=generic -msse -msse2 -mfpmath=sse"
g++ $FAST -std=gnu++17 -Wall -Wextra -Iplugin tests/test_dsp.cpp -o build/test_dsp_fast
./build/test_dsp_fast
echo "== Preferences and user presets tests (in an empty temporary home)"
g++ -O2 -std=gnu++17 -Iplugin tests/test_prefs.cpp -o build/test_prefs
PREFS_HOME=$(mktemp -d)
env -u XDG_CONFIG_HOME HOME="$PREFS_HOME" ./build/test_prefs
g++ -O2 -std=gnu++17 -Wall -Wextra -Iplugin tests/test_user_presets.cpp -o build/test_user_presets
env -u XDG_CONFIG_HOME HOME="$PREFS_HOME" ./build/test_user_presets
rm -r "${PREFS_HOME:?}"
echo "== Render tool, preview of the background pattern"
g++ -O2 -std=gnu++17 -Wall -Wextra -Iplugin tools/render.cpp -o build/render
g++ -O2 -std=gnu++17 -Wall -Wextra -Iplugin tools/pattern_preview.cpp -o build/pattern_preview

echo "== Windows (MinGW-w64)"
make -j"$JOBS" -C plugin BUILD_DIR_SUFFIX=-win DPF_TARGET_DIR=../bin/windows \
     CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix AR=x86_64-w64-mingw32-ar

if [ "$1" != windows ]; then
    echo "== Linux"
    make -j"$JOBS" -C plugin BUILD_DIR_SUFFIX=-linux DPF_TARGET_DIR=../bin/linux
    make -C dpf utils/lv2_ttl_generator >/dev/null
    bash dpf/utils/generate-ttl.sh bin/linux   # LV2 description files (.ttl)
fi

if [ -f installer/damascus.nsi ] && command -v makensis >/dev/null 2>&1; then
    echo "== Windows installer"
    makensis -V2 installer/damascus.nsi
else
    echo "== Windows installer skipped (installer/damascus.nsi or makensis missing)"
fi
ls bin/*
