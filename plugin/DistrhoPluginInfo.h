/*
 * Damascus Widener - DPF plugin description.
 *
 * Copyright (C) 2026 Damascus authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND   "Damascus"
#define DISTRHO_PLUGIN_NAME    "Damascus Widener"
#define DISTRHO_PLUGIN_URI     "urn:damascus:widener"
#define DISTRHO_PLUGIN_CLAP_ID "damascus.widener"

#define DISTRHO_PLUGIN_BRAND_ID  Dmsc
#define DISTRHO_PLUGIN_UNIQUE_ID DmWd

#define DISTRHO_PLUGIN_HAS_UI        1
#define DISTRHO_PLUGIN_IS_RT_SAFE    1
#define DISTRHO_PLUGIN_NUM_INPUTS    2
#define DISTRHO_PLUGIN_NUM_OUTPUTS   2
#define DISTRHO_PLUGIN_WANT_LATENCY  0
#define DISTRHO_PLUGIN_WANT_PROGRAMS 1
#define DISTRHO_PLUGIN_WANT_STATE    1   // A/B comparison of the interface saved with the project
#define DISTRHO_PLUGIN_WANT_FULL_STATE 1 // the plugin keeps the state strings (getState)
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1 // SCOPE view: the interface reads the output (ScopeBuffer.hpp)
#define DISTRHO_UI_USE_NANOVG        1
#define DISTRHO_UI_USER_RESIZABLE    1
#define DISTRHO_UI_DEFAULT_WIDTH     900
#define DISTRHO_UI_DEFAULT_HEIGHT    440

#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx|Spatial"
#define DISTRHO_PLUGIN_CLAP_FEATURES   "audio-effect", "stereo", "utility"
#define DISTRHO_PLUGIN_LV2_CATEGORY    "lv2:SpatialPlugin"

#endif
