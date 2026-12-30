#pragma once
#include "hitobject.hpp"
#include "globals.hpp"

// Menu text is always a multiple of 20 logical units (20 is the minimum).
// Rows are tall enough for a 20-unit glyph plus padding.
static constexpr float SUBSTATE_ROW_H = 30.0f;
static constexpr float SUBSTATE_CONTENT_TOP = 80.0f;
static constexpr float SUBSTATE_CONTENT_BOTTOM = 80.0f;

// ---------------------------- Skin scale ----------------------------
static constexpr float SKIN_LIST_TOP = 260.0f;
static constexpr float SKIN_LIST_BOTTOM = 80.0f; // distance from bottom edge



struct SkinScalePreviewResources {
  bool texturesLoaded = false;
  bool texturesStarted = false;
  bool texturesNeedUnload = false;
  Slider *slider = nullptr;
  bool sliderReady = false;
  bool sliderNeedUnload = false;
  Globals::SkinScale uiScale;
};