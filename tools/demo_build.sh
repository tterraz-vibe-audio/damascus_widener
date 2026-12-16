#!/bin/sh
# Damascus Widener - standalone build for screenshots (test tool, not shipped).
#   tools/demo_build.sh X "CXXFLAGS"   ->  build/demo-X/bin/damascus_widener.exe (MinGW, jack target of DPF)
# Delete build-demo-X/ before changing the flags: make does not follow CXXFLAGS.
# Copyright (C) 2026 Damascus authors - SPDX-License-Identifier: GPL-3.0-or-later
set -e
X=$1
make -C plugin jack BUILD_DIR_SUFFIX=-demo-$X DPF_TARGET_DIR=$PWD/build/demo-$X/bin \
     CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix AR=x86_64-w64-mingw32-ar CXXFLAGS="$2" >/dev/null
