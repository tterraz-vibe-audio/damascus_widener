#!/usr/bin/make -f
# Damascus Widener (DPF) - see ../build.sh
# Copyright (C) 2026 Damascus authors - SPDX-License-Identifier: GPL-3.0-or-later

NAME = damascus_widener

FILES_DSP = DamascusPlugin.cpp
FILES_UI  = DamascusUI.cpp

DPF_PATH       = ../dpf
DPF_TARGET_DIR ?= ../bin
DPF_BUILD_DIR  = ../build

include ../dpf/Makefile.plugins.mk

TARGETS += vst3 clap
ifneq ($(MACOS_OR_WINDOWS),true)
TARGETS += lv2   # one binary: the interface reads the plugin (SCOPE, direct access)
endif

all: $(TARGETS)
