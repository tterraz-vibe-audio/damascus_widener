#!/bin/sh
# Damascus Widener - listening renders in build/ecoute/ (after ./build.sh).
# Sources: a synthetic loop at 140 BPM (tools/boucle.py, mono); if there, the Kick of Thumpsten and the dry
# pluck and lead phrases of Spectrolite's renders (../spectrolite_vst3/build/ecoute/).  CPUS=0: on these
# processors (taskset -c).  For each source: 0 the source as it comes (Width 0), 1 Width 50 %, 2 Width 100 %,
# 3 highs only (100 %, Above 1.5 kHz), 4 Width 100 % heard in mono (MONO: the same as 0 summed).
# Copyright (C) 2026 Damascus authors - SPDX-License-Identifier: GPL-3.0-or-later
set -e
cd "$(dirname "$0")/.."
RUN=${CPUS:+taskset -c $CPUS}
mkdir -p build/ecoute
cd build/ecoute
R="$RUN ../render"
S=../../../spectrolite_vst3/build/ecoute
[ -f src_boucle.wav ] || $RUN python3 ../../tools/boucle.py src_boucle.wav
[ -f src_kick.wav ] || [ ! -f $S/src_kick.wav ] || cp $S/src_kick.wav src_kick.wav
[ -f src_pluck.wav ] || [ ! -f $S/pluck/00_sec.wav ] || cp $S/pluck/00_sec.wav src_pluck.wav
[ -f src_lead.wav ] || [ ! -f $S/lead/00_sec.wav ] || cp $S/lead/00_sec.wav src_lead.wav
for src in boucle kick pluck lead; do
    [ -f src_$src.wav ] || continue
    echo "-- $src"
    $R -w 0 src_$src.wav ${src}_0_source.wav
    $R -w 50 src_$src.wav ${src}_1_width50.wav
    $R -w 100 src_$src.wav ${src}_2_width100.wav
    $R -w 100 -a 1500 src_$src.wav ${src}_3_highs_only.wav
    $R -w 100 -m src_$src.wav ${src}_4_width100_mono.wav
done
