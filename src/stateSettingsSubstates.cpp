#include "gamemanager.hpp"
#include "globals.hpp"
#include "gui.hpp"
#include "menu_shapes/shapes.hpp"
#include "raylib.h"
#include "settingsParser.hpp"
#include "state.hpp"
#include "utils.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>

// Menu text is always a multiple of 20 logical units (20 is the minimum).
// Rows are tall enough for a 20-unit glyph plus padding.
static constexpr float SUBSTATE_ROW_H = 30.0f;
static constexpr float SUBSTATE_CONTENT_TOP = 80.0f;
static constexpr float SUBSTATE_CONTENT_BOTTOM = 80.0f;

static std::string f2(float v) {
  char b[32];
  std::snprintf(b, sizeof(b), "%.2f", v);
  return std::string(b);
}

static std::string f3(float v) {
  char b[32];
  std::snprintf(b, sizeof(b), "%.3f", v);
  return std::string(b);
}

static std::string in32(int v) {
  char b[32];
  std::snprintf(b, sizeof(b), "%d", v);
  return std::string(b);
}

static void setupCards(ClickableObject &topBar, ClickableObject &bottomCard) {
  topBar.baseColor = {48, 32, 48, 192};
  topBar.positions = Create_Shape_Rectangle_With_Trapezoid(
      MenuSizes.topCard.anchor, true, false, 0, MenuSizes.topCard.height, 0, 0,
      MenuSizes.topCard.edgeHeight, MenuSizes.topCard.edgeWidth,
      MenuSizes.topCard.edgeRampWidth);
  topBar.init();

  // The submenu bottom card is a plain full-width strip: no raised bump.
  bottomCard.baseColor = {64, 48, 64, 192};
  bottomCard.positions = Create_Shape_Rectangle_With_Trapezoid(
      MenuSizes.bottomCard.anchor, true, false, 0, MenuSizes.bottomCard.height,
      0, 0, MenuSizes.bottomCard.edgeHeight, MenuSizes.bottomCard.edgeWidth * 2,
      MenuSizes.bottomCard.edgeRampWidth);
  bottomCard.init();
}

static void updateCards(ClickableObject &topBar, ClickableObject &bottomCard) {
  Update_Shape_Rectangle_With_Trapezoid(
      MenuSizes.topCard.anchor, true, false, 0, MenuSizes.topCard.height, 0, 0,
      MenuSizes.topCard.edgeHeight, MenuSizes.topCard.edgeWidth,
      MenuSizes.topCard.edgeRampWidth, &topBar.positions);
  Update_Shape_Rectangle_With_Trapezoid(
      MenuSizes.bottomCard.anchor, true, false, 0, MenuSizes.bottomCard.height,
      0, 0, MenuSizes.bottomCard.edgeHeight, MenuSizes.bottomCard.edgeWidth * 2,
      MenuSizes.bottomCard.edgeRampWidth, &bottomCard.positions);
}

static void drawGuideCircle(float x, float y, float diameter, Color c) {
  DrawCircleLines((int)ScaleCordX(x), (int)ScaleCordY(y),
                  Scale(diameter / 2.0f), c);
  DrawLineEx(ScaleCords({x - diameter / 2.0f - 4, y}),
             ScaleCords({x + diameter / 2.0f + 4, y}), Scale(1.0f), c);
  DrawLineEx(ScaleCords({x, y - diameter / 2.0f - 4}),
             ScaleCords({x, y + diameter / 2.0f + 4}), Scale(1.0f), c);
}

// Draw a faint reference diameter and a bright scaled diameter. This keeps the
// editor useful even when the skin textures are not loaded in this state.
static void drawScaleGuide(float x, float y, float baseDiameter, float mul,
                           Color c) {
  drawGuideCircle(x, y, baseDiameter, Fade(c, 0.35f));
  drawGuideCircle(x, y, baseDiameter * mul, c);
}

static void drawPreviewTexture(Texture2D *tex, float x, float y, float scaleMul,
                               float baseSize, Color tint) {
  if (tex == NULL || tex->id == 0 || tex->width <= 0)
    return;
  float s = (baseSize / (float)tex->width) * scaleMul;
  DrawTextureRotate(tex, x, y, s, 0.0f, tint);
}

static void drawPreviewLabel(const char *text, float x, float y) {
  DrawTextEx(&Global.DefaultFont, text, ScaleCords({x, y}),
             Scale(MenuFontSize(20)), Scale(2), LIGHTGRAY);
}

// ---------------------------- Skin scale ----------------------------

SkinScaleMenu::SkinScaleMenu() {}

void SkinScaleMenu::layoutRows() {
  rows.clear();
  auto add = [&](const std::string &name, float *v) {
    Row r;
    r.name = name;
    r.value = v;
    rows.push_back(r);
  };
  add("HitCircle", &Global.skinScale.hitcircle);
  add("HitCircleOverlay", &Global.skinScale.hitcircleoverlay);
  add("ApproachCircle", &Global.skinScale.approachcircle);
  add("SliderBall", &Global.skinScale.sliderb);
  add("SliderFollow", &Global.skinScale.sliderfollow);
  add("SliderScorePoint", &Global.skinScale.sliderScorePoint);
  add("ReverseArrow", &Global.skinScale.reverseArrow);
  add("Hit300", &Global.skinScale.hit300);
  add("Hit100", &Global.skinScale.hit100);
  add("Hit50", &Global.skinScale.hit50);
  add("Hit0", &Global.skinScale.hit0);
  add("SpinnerBottom", &Global.skinScale.spinnerBottom);
  add("SpinnerTop", &Global.skinScale.spinnerTop);
  add("SpinnerCircle", &Global.skinScale.spinnerCircle);
  add("SpinnerApproach", &Global.skinScale.spinnerApproach);
  add("SpinnerBack", &Global.skinScale.spinnerBack);
  add("SpinnerMetre", &Global.skinScale.spinnerMetre);
  add("Numbers", &Global.skinScale.numbers);
  add("Cursor", &Global.skinScale.cursor);

  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float y0 = topMostY + SUBSTATE_CONTENT_TOP;
  for (size_t i = 0; i < rows.size(); i++) {
    float y = y0 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    rows[i].minus =
        Button({640 + Global.ZeroPoint.x / Global.Scale - 150, y + 2}, {24, 24},
               {0xAA, 0x00, 0xAA, 192}, "-", WHITE, MenuFontSize(20));
    rows[i].plus =
        Button({640 + Global.ZeroPoint.x / Global.Scale - 75, y + 2}, {24, 24},
               {0xAA, 0x00, 0xAA, 192}, "+", WHITE, MenuFontSize(20));
    rows[i].resetOne =
        Button({640 + Global.ZeroPoint.x / Global.Scale - 35, y + 2}, {32, 24},
               {80, 60, 80, 255}, "R", WHITE, MenuFontSize(20));
  }
  int visible =
      (int)((bottomMostY - SUBSTATE_CONTENT_BOTTOM - SUBSTATE_CONTENT_TOP) /
            SUBSTATE_ROW_H);
  maxScroll = std::max(0, (int)rows.size() - visible);
  if (scroll > maxScroll)
    scroll = maxScroll;

  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;
  float tabY = topMostY + 58;
  const char *labels[3] = {"Circles", "Sliders", "Spinners"};
  for (int i = 0; i < 3; i++) {
    Color c = (i == previewPage) ? Color{0xAA, 0x00, 0xAA, 255}
                                 : Color{64, 48, 64, 192};
    pageButtons[i] =
        Button({rightMostX - 285.0f + (float)i * 95.0f, tabY}, {90, 24}, c,
               (char *)labels[i], WHITE, MenuFontSize(20));
  }
}

void SkinScaleMenu::init() {
  initializationStage = STATE_UNINITIALIZED;
  Global.NeedForBackgroundClear = true;
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;

  setupCards(topBar, bottomCard);
  title = TextBox({320, topMostY + 20}, {620, 34}, {0, 0, 0, 0}, "Skin Scale",
                  WHITE, MenuFontSize(20), 2000);
  description = TextBox(
      {320, topMostY + 48}, {620, 40}, {0, 0, 0, 0},
      "Scale textures live. Guides show target size. Save from Settings.",
      WHITE, MenuFontSize(20), 2000);
  (void)leftMostX;
  back = Button({leftMostX + 15, bottomMostY - 15}, {20, 20},
                {0xAA, 0x00, 0xAA, 192}, "x", BLACK, 20);
  reset = Button({leftMostX + 50, bottomMostY - 15}, {60, 20},
                 {0xAA, 0xAA, 0xAA, 192}, "Reset", BLACK, 20);
  scroll = 0;
  previewPage = 0;
  layoutRows();
  initializationStage = STATE_INITIALIZED;
}

static void renderCirclePreview(GameManager *gm, float cs) {
  float bx = 430;
  float by = 175;
  drawScaleGuide(bx, by, cs, Global.skinScale.hitcircle, {120, 220, 120, 255});
  drawScaleGuide(bx, by, cs, Global.skinScale.approachcircle,
                 {120, 180, 255, 255});
  drawPreviewLabel("hitcircle / approach", bx - 60, by + cs / 2.0f + 12);
  if (gm) {
    drawPreviewTexture(&gm->hitCircle, bx, by, Global.skinScale.hitcircle, cs,
                       Fade({255, 200, 235, 255}, 1.0f));
    drawPreviewTexture(&gm->approachCircle, bx, by,
                       Global.skinScale.approachcircle * 1.5f, cs,
                       Fade({255, 200, 235, 255}, 0.9f));
    drawPreviewTexture(&gm->hitCircleOverlay, bx, by,
                       Global.skinScale.hitcircleoverlay, cs, WHITE);
    DrawCNumbersCenter(1, bx, by,
                       (cs / (float)Global.textureSize.comboNumber) *
                           Global.skinScale.numbers,
                       WHITE);
  }

  float jx = 545;
  float jy = 175;
  drawScaleGuide(jx, jy, cs * 0.7f, Global.skinScale.hit300,
                 {220, 160, 120, 255});
  drawPreviewLabel("judgements", jx - 40, jy + cs / 2.0f + 12);
  if (gm) {
    drawPreviewTexture(&gm->hit300, jx, jy, Global.skinScale.hit300, cs * 0.7f,
                       WHITE);
    drawPreviewTexture(&gm->hit100, jx, jy, Global.skinScale.hit100, cs * 0.55f,
                       Fade(WHITE, 0.8f));
    drawPreviewTexture(&gm->hit50, jx, jy, Global.skinScale.hit50, cs * 0.4f,
                       Fade(WHITE, 0.6f));
    drawPreviewTexture(&gm->hit0, jx, jy, Global.skinScale.hit0, cs * 0.4f,
                       Fade(WHITE, 0.6f));
  }
}

static void renderSliderPreview(GameManager *gm, float cs) {
  float bx = 450;
  float by = 175;
  drawScaleGuide(bx, by, cs, Global.skinScale.sliderb, {120, 180, 255, 255});
  drawScaleGuide(bx, by, cs, Global.skinScale.sliderfollow,
                 {220, 160, 220, 255});
  drawPreviewLabel("slider ball / follow", bx - 60, by + cs / 2.0f + 12);
  if (gm) {
    drawPreviewTexture(&gm->sliderb, bx, by, Global.skinScale.sliderb, cs,
                       WHITE);
    drawPreviewTexture(&gm->sliderfollow, bx, by, Global.skinScale.sliderfollow,
                       cs, Fade(WHITE, 0.7f));
  }

  float ax = 570;
  float ay = 175;
  drawScaleGuide(ax, ay, cs * 0.6f, Global.skinScale.reverseArrow,
                 {200, 220, 120, 255});
  drawPreviewLabel("reverse", ax - 28, ay + cs / 2.0f + 12);
  if (gm)
    drawPreviewTexture(&gm->reverseArrow, ax, ay, Global.skinScale.reverseArrow,
                       cs * 0.6f, WHITE);

  float tx = 510;
  float ty = 290;
  drawScaleGuide(tx, ty, 22.0f, Global.skinScale.sliderScorePoint,
                 {220, 200, 120, 255});
  drawPreviewLabel("tick", tx - 16, ty + 30);
  if (gm)
    drawPreviewTexture(&gm->sliderscorepoint, tx, ty,
                       Global.skinScale.sliderScorePoint, 22.0f, WHITE);

  DrawLineEx(ScaleCords({bx - cs, by}), ScaleCords({ax, ay}), Scale(2.0f),
             Fade({120, 180, 255, 255}, 0.5f));
}

static void renderSpinnerPreview(GameManager *gm) {
  float sx = 445;
  float sy = 270;
  drawScaleGuide(sx, sy, 310.0f, Global.skinScale.spinnerBottom,
                 {255, 200, 120, 255});
  drawScaleGuide(sx, sy, 310.0f, Global.skinScale.spinnerCircle,
                 {120, 220, 255, 255});
  drawScaleGuide(sx, sy, 387.5f, Global.skinScale.spinnerApproach,
                 {120, 220, 255, 160});
  drawPreviewLabel("spinner", sx - 24, sy + 170);
  if (gm) {
    drawPreviewTexture(&gm->spinnerBottom, sx, sy,
                       Global.skinScale.spinnerBottom, 310.0f, WHITE);
    drawPreviewTexture(&gm->spinnerTop, sx, sy, Global.skinScale.spinnerTop,
                       310.0f, WHITE);
    drawPreviewTexture(&gm->spinnerCircle, sx, sy,
                       Global.skinScale.spinnerCircle, 310.0f,
                       Fade(WHITE, 0.8f));
    drawPreviewTexture(&gm->spinnerApproachCircle, sx, sy,
                       Global.skinScale.spinnerApproach, 387.5f,
                       Fade({120, 220, 255, 255}, 0.7f));
  }

  float bx = 570;
  float by = 220;
  drawScaleGuide(bx, by, 60.0f, Global.skinScale.spinnerBack,
                 {200, 160, 220, 255});
  drawPreviewLabel("spBack", bx - 28, by + 42);
  float mx = 570;
  float my = 320;
  drawScaleGuide(mx, my, 60.0f, Global.skinScale.spinnerMetre,
                 {200, 160, 220, 255});
  drawPreviewLabel("spMetre", mx - 32, my + 42);
  if (gm) {
    drawPreviewTexture(&gm->spinnerBack, bx, by, Global.skinScale.spinnerBack,
                       60.0f, Fade(WHITE, 0.8f));
    drawPreviewTexture(&gm->spinnerMetre, mx, my, Global.skinScale.spinnerMetre,
                       60.0f, Fade(WHITE, 0.8f));
  }
}

void SkinScaleMenu::render() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
  topBar.render();
  bottomCard.render();
  title.render();
  description.render();

  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float y0 = topMostY + SUBSTATE_CONTENT_TOP;
  for (size_t i = 0; i < rows.size(); i++) {
    float y = y0 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (y < topMostY + SUBSTATE_CONTENT_TOP ||
        y > bottomMostY - SUBSTATE_CONTENT_BOTTOM)
      continue;
    char line[128];
    std::snprintf(line, sizeof(line), "%s  x%s", rows[i].name.c_str(),
                  f2(*rows[i].value).c_str());
    DrawTextEx(&Global.DefaultFont, line, ScaleCords({leftMostX + 20, y + 4}),
               Scale(MenuFontSize(20)), Scale(2), WHITE);
    rows[i].minus.render();
    rows[i].plus.render();
    rows[i].resetOne.render();
  }

  for (int i = 0; i < 3; i++)
    pageButtons[i].render();

  float cs = 109.0f;
  if (Global.gameManager)
    cs = Global.gameManager->circlesize;
  GameManager *gm = Global.gameManager;
  if (previewPage == 0)
    renderCirclePreview(gm, cs);
  else if (previewPage == 1)
    renderSliderPreview(gm, cs);
  else
    renderSpinnerPreview(gm);

  back.render();
  reset.render();
  DrawTextEx(&Global.DefaultFont, "Scroll: wheel",
             ScaleCords({leftMostX + 20, bottomMostY - 24}),
             Scale(MenuFontSize(20)), Scale(2), LIGHTGRAY);
  MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
}

void SkinScaleMenu::update() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  MutexLock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;

  if (Global.ScaleUpdated) {
    updateCards(topBar, bottomCard);
    title.position = {320, topMostY + 20};
    title.size = {620, 34};
    description.position = {320, topMostY + 48};
    description.size = {620, 40};
    back.position = {leftMostX + 15, bottomMostY - 15};
    reset.position = {leftMostX + 50, bottomMostY - 15};
    layoutRows();
  }

  if (Global.Wheel != 0) {
    scroll -= Global.Wheel;
    if (scroll < 0)
      scroll = 0;
    if (scroll > maxScroll)
      scroll = maxScroll;
    layoutRows();
  }

  for (int i = 0; i < 3; i++) {
    pageButtons[i].update();
    if (pageButtons[i].action) {
      pageButtons[i].action = false;
      previewPage = i;
    }
  }

  back.update();
  reset.update();
  float y0 = topMostY + SUBSTATE_CONTENT_TOP;
  for (size_t i = 0; i < rows.size(); i++) {
    float y = y0 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (y < topMostY + SUBSTATE_CONTENT_TOP ||
        y > bottomMostY - SUBSTATE_CONTENT_BOTTOM)
      continue;
    rows[i].minus.update();
    rows[i].plus.update();
    rows[i].resetOne.update();
    if (rows[i].minus.action) {
      rows[i].minus.action = false;
      *rows[i].value = std::max(0.05f, *rows[i].value - 0.01f);
    }
    if (rows[i].plus.action) {
      rows[i].plus.action = false;
      *rows[i].value = std::min(5.0f, *rows[i].value + 0.01f);
    }
    if (rows[i].resetOne.action) {
      rows[i].resetOne.action = false;
      *rows[i].value = 1.0f;
    }
  }

  if (reset.action) {
    reset.action = false;
    Global.skinScale = Globals::SkinScale();
  }

  bool leave = back.action || IsKeyPressed(Global.GO_BACK_KEY);
  back.action = false;
  MutexUnlock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  if (leave) {
    MutexLock(RENDER_BLOCK, UPDATETHREAD_ID);
    MutexLock(SWITCHING_STATE, UPDATETHREAD_ID);
    Global.CurrentState->unload();
    Global.CurrentState.reset(new SettingsMenu());
    Global.CurrentState->init();
    MutexUnlock(SWITCHING_STATE, UPDATETHREAD_ID);
    MutexUnlock(RENDER_BLOCK, UPDATETHREAD_ID);
  }
}

void SkinScaleMenu::unload() {
  initializationStage = STATE_UNINITIALIZED;
  topBar.deinit();
  bottomCard.deinit();
  rows.clear();
}
void SkinScaleMenu::textureOps() {}

// --------------------- Slider / display / mouse ---------------------

GeneralSettingsMenu::GeneralSettingsMenu(int category) : category(category) {}

void GeneralSettingsMenu::layoutRows() {
  toggles.clear();
  values.clear();
  auto addT = [&](const std::string &label, const std::string &exp, bool *v) {
    toggles.push_back({label, exp, v, {}});
  };
  auto addV = [&](const std::string &label, const std::string &exp, float *v,
                  float step, float minV, float maxV) {
    values.push_back({label, exp, v, SET_FLOAT, step, minV, maxV, {}, {}});
  };
  auto addVD = [&](const std::string &label, const std::string &exp, double *v,
                   float step, float minV, float maxV) {
    values.push_back({label, exp, v, SET_DOUBLE, step, minV, maxV, {}, {}});
  };
  auto addI = [&](const std::string &label, const std::string &exp, int *v,
                  float step, float minV, float maxV) {
    values.push_back({label, exp, v, SET_INT, step, minV, maxV, {}, {}});
  };

  if (category == 1) {
    addT("Mesh sliders", "Newer mesh based sliders", &Global.meshSliders);
    addT("Legacy render", "Rendering without shaders on non mesh sliders, not supported on 3DS",
         &Global.legacyRender);
    addT("Colored sliders", "Combo colours on sliders", &Global.coloredSliders);
    addT("Flat sliders", "Disable gradient in sliders", &Global.flatSliders);
    addT("Snake in", "Animate sliders appearing", &Global.snakeIn);
    addT("Snake out", "Animate sliders dissapearing", &Global.snakeOut);
    addV("Slider tex size", "Non mesh sliders quality", &Global.sliderTexSize,
         0.1f, 0.1f, 4.0f);
    addI("Circle sector", "Circle quality", &Global.circleSector, 1.0f, 8.0f,
         96.0f);
    addV("Mesh border portion", "Mesh sliders border width",
         &Global.meshBorderPortion, 0.01f, 0.01f, 0.45f);
    addV("Mesh opacity edge", "Mesh sliders border opacity",
         &Global.meshOpacityEdge, 0.05f, 0.0f, 1.0f);
    addV("Mesh opacity centre", "Mesh sliders center opacity",
         &Global.meshOpacityCentre, 0.05f, 0.0f, 1.0f);
    addV("Mesh shadow alpha", "Mesh sliders shadow", &Global.meshShadowAlpha,
         0.05f, 0.0f, 1.0f);
    addV("Adaptive RDP", "Mesh sliders quality", &Global.adaptiveRdpThreshold,
         50.0f, 0.0f, 20000.0f);
  } else if (category == 2) {
    // useTopScreen cannot be changed live; it is intentionally not exposed.
    // addT("Touch input (3DS)", &Global.touchScreenTouchEnabled);
    addVD("Master volume", "Volume of everything", &Global.masterVolume, 0.05f,
          0.0f, 1.0f);
    addVD("Music volume", "Volume of background music", &Global.volume, 0.05f,
          0.0f, 1.0f);
    addVD("Hit volume", "Volume of hitobjects", &Global.hitVolume, 0.05f, 0.0f,
          1.0f);
    addVD("Offset (ms)", "Global beatmap click offset", &Global.offsetTime,
          5.0f, -500.0f, 500.0f);
    addI("FPS", "Frames Per Second", &Global.FPS, 10.0f, 20.0f, 400.0f);
    addI("TPS", "Ticks Per Second", &Global.TPS, 10.0f, 60.0f, 1000.0f);
  } else if (category == 4) {
    addI("UwU", "Database still WIP", nullptr, 1.0f, 0.0f, 100.0f);
  } else {
    addI("UwU", "Mouse still WIP", nullptr, 1.0f, 0.0f, 100.0f);
    // addI("Mouse blur", &Global.MouseBlur, 1.0f, 0.0f, 100.0f);
    // addI("Mouse trail", nullptr, 5.0f, 0.0f, 500.0f);
  }

  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  (void)leftMostX;
  float y = topMostY + SUBSTATE_CONTENT_TOP;
  maxScroll = scroll;
  for (size_t i = 0; i < toggles.size(); i++) {
    float yy = y + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    toggles[i].toggle =
        Button({rightMostX - 20 - 35, yy}, {70, 24}, {0xAA, 0x00, 0xAA, 192},
               "toggle", WHITE, MenuFontSize(20));
    if ((yy > bottomMostY - SUBSTATE_CONTENT_BOTTOM))
      maxScroll++;
  }
  float y2 = y + (float)toggles.size() * SUBSTATE_ROW_H + 12.0f;
  for (size_t i = 0; i < values.size(); i++) {
    float yy = y2 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    values[i].minus =
        Button({rightMostX - 20 - 15 - 40, yy}, {30, 24},
               {0xAA, 0x00, 0xAA, 192}, "-", WHITE, MenuFontSize(20));
    values[i].plus =
        Button({rightMostX - 20 - 15, yy}, {30, 24}, {0xAA, 0x00, 0xAA, 192},
               "+", WHITE, MenuFontSize(20));
    if ((yy > bottomMostY - SUBSTATE_CONTENT_BOTTOM))
      maxScroll++;
  }
  // int totalRows = (int)toggles.size() + (int)values.size();
  // int visible = (int)((bottomMostY - SUBSTATE_CONTENT_BOTTOM -
  // SUBSTATE_CONTENT_TOP) /
  //                     SUBSTATE_ROW_H);
  // maxScroll = std::max(0, totalRows - visible);
}
const char descriptionDefault[] =
    "Edits apply now, but are temporary. Save to disk from Settings";
void GeneralSettingsMenu::init() {
  initializationStage = STATE_UNINITIALIZED;
  Global.NeedForBackgroundClear = true;
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;

  setupCards(topBar, bottomCard);
  const char *titles[] = {"", "Slider Settings", "Display / Audio", "Mouse Settings", "Database"};
  int idx = std::clamp(category, 1, 4);
  title = TextBox({rightMostX - 200, bottomMostY - 30}, {620, 34}, {0, 0, 0, 0}, titles[idx],
                  WHITE, MenuFontSize(40), 2000);
  description = TextBox({320, topMostY + 48}, {620, 40}, WHITE,
                        descriptionDefault, {0, 0, 0, 0}, MenuFontSize(20),
                        2000); // is constantly focused so colors are inverted
  back = Button({leftMostX + 15, bottomMostY - 15}, {20, 20},
                {0xAA, 0x00, 0xAA, 192}, "x", BLACK, 20);

  scroll = 0;
  layoutRows();
  initializationStage = STATE_INITIALIZED;
}

void GeneralSettingsMenu::render() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
  topBar.render();
  bottomCard.render();

  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float y = topMostY + SUBSTATE_CONTENT_TOP;
  float maxY = 0;
  bool defaultDesc = true;
  for (size_t i = 0; i < toggles.size(); i++) {
    float yy = y + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (yy < topMostY + SUBSTATE_CONTENT_TOP ||
        yy > bottomMostY - SUBSTATE_CONTENT_BOTTOM)
      continue;
    // char line[160];
    // std::snprintf(line, sizeof(line), "%s: %s", toggles[i].label.c_str(),
    //               (*toggles[i].value) ? "ON" : "OFF");
    if (maxY < yy)
      maxY = yy;
    DrawRectangleRec(ScaleRect((Rectangle){leftMostX + 16, yy - 13,
                                           rightMostX - leftMostX - 32, 26.f}),
                     {0xAA, 0xAA, 0xAA, 0x55});
    DrawTextEx(&Global.DefaultFont, toggles[i].label.c_str(),
               ScaleCords({leftMostX + 20, yy - 10}), Scale(MenuFontSize(20)),
               Scale(2), WHITE);
    toggles[i].toggle.text = (*toggles[i].value) ? (char *)"ON" : (char *)"OFF";
    toggles[i].toggle.render();
    if (CheckCollisionPointRec(Global.MousePosition,
                               (Rectangle){leftMostX + 16, yy - 13,
                                           rightMostX - leftMostX - 32,
                                           26.f})) {
      defaultDesc = false;
      if (description.text != toggles[i].explanation) {
        description.text = toggles[i].explanation;
        description.init();
      }
    }
  }
  float y2 = y + (float)toggles.size() * SUBSTATE_ROW_H + 12.0f;
  for (size_t i = 0; i < values.size(); i++) {
    float yy = y2 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (yy < topMostY + SUBSTATE_CONTENT_TOP ||
        yy > bottomMostY - SUBSTATE_CONTENT_BOTTOM)
      continue;
    if (maxY < yy)
      maxY = yy;

    DrawRectangleRec(ScaleRect((Rectangle){leftMostX + 16, yy - 13,
                                           rightMostX - leftMostX - 32, 26.f}),
                     {0xAA, 0xAA, 0xAA, 0x55});

    DrawTextEx(&Global.DefaultFont, values[i].label.c_str(),
               ScaleCords({leftMostX + 20, yy - 10}), Scale(MenuFontSize(20)),
               Scale(2), WHITE);

    values[i].minus.render();
    if (values[i].value) {
      if (values[i].type == SET_INT) {
        DrawTextEx(&Global.DefaultFont, in32(*(int *)values[i].value).c_str(),
                   ScaleCords({values[i].minus.position.x - 125, yy - 10}),
                   Scale(MenuFontSize(20)), Scale(2), WHITE);
      } else if (values[i].type == SET_FLOAT) {
        DrawTextEx(&Global.DefaultFont, f2(*(float *)values[i].value).c_str(),
                   ScaleCords({values[i].minus.position.x - 125, yy - 10}),
                   Scale(MenuFontSize(20)), Scale(2), WHITE);
      } else if (values[i].type == SET_DOUBLE) {
        DrawTextEx(&Global.DefaultFont, f3(*(double *)values[i].value).c_str(),
                   ScaleCords({values[i].minus.position.x - 125, yy - 10}),
                   Scale(MenuFontSize(20)), Scale(2), WHITE);
      }
    }
    values[i].plus.render();
    if (CheckCollisionPointRec(Global.MousePosition,
                               (Rectangle){leftMostX + 16, yy - 13,
                                           rightMostX - leftMostX - 32,
                                           26.f})) {
      defaultDesc = false;
      if (description.text != values[i].explanation) {
        description.text = values[i].explanation;
        description.init();
      }
    }
  }
  if (defaultDesc) {
    if (description.text != descriptionDefault) {
      description.text = descriptionDefault;
      description.init();
    }
  }
  // std::cout << description.text << std::endl;
  description.render();
  title.render();
  back.render();

  if (scroll > 0) {
    DrawTriangle(ScaleCords({320, topMostY + SUBSTATE_CONTENT_TOP - 10}),
                 ScaleCords({315, topMostY + SUBSTATE_CONTENT_TOP + 10}),
                 ScaleCords({325, topMostY + SUBSTATE_CONTENT_TOP + 10}),
                 WHITE);
  }
  if(scroll < maxScroll){
    DrawTriangle(ScaleCords({320, maxY + 10}),
                 ScaleCords({325, maxY - 10}),
                 ScaleCords({315, maxY - 10}),
                 WHITE);
  }

  // DrawTextEx(&Global.DefaultFont, "Scroll: wheel",
  //            ScaleCords({leftMostX + 20, bottomMostY - 24}),
  //            Scale(MenuFontSize(20)), Scale(2), LIGHTGRAY);
  MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
}

void GeneralSettingsMenu::update() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  MutexLock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  (void)leftMostX;

  if (Global.ScaleUpdated) {
    updateCards(topBar, bottomCard);
    title.position = {rightMostX - 200, bottomMostY - 30};
    title.size = {620, 34};
    description.position = {320, topMostY + 48};
    description.size = {620, 40};
    back.position = {leftMostX + 15, bottomMostY - 15};
    scroll = 0;
    layoutRows();
  }

  if (Global.Wheel != 0) {
    scroll -= Global.Wheel;
    if (scroll < 0)
      scroll = 0;
    if (scroll > maxScroll)
      scroll = maxScroll;
    layoutRows();
  }

  back.update();
  description.focused = true;
  description.update();
  float y = topMostY + SUBSTATE_CONTENT_TOP;
  for (size_t i = 0; i < toggles.size(); i++) {
    float yy = y + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (yy < topMostY + SUBSTATE_CONTENT_TOP ||
        yy > bottomMostY - SUBSTATE_CONTENT_BOTTOM)
      continue;
    toggles[i].toggle.update();
    if (toggles[i].toggle.action) {
      toggles[i].toggle.action = false;
      *toggles[i].value = !(*toggles[i].value);
    }
  }
  float y2 = y + (float)toggles.size() * SUBSTATE_ROW_H + 12.0f;
  for (size_t i = 0; i < values.size(); i++) {
    float yy = y2 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (yy < topMostY + SUBSTATE_CONTENT_TOP ||
        yy > bottomMostY - SUBSTATE_CONTENT_BOTTOM)
      continue;
    values[i].minus.update();
    values[i].plus.update();
    if (values[i].minus.action || values[i].plus.action) {
      float delta = values[i].plus.action ? values[i].step : -values[i].step;
      values[i].minus.action = false;
      values[i].plus.action = false;
      if (values[i].value) {
        if (values[i].type == SET_DOUBLE) {
          double *v = (double *)(values[i].value);
          *v = std::clamp(*v + (double)delta, (double)values[i].minV,
                          (double)values[i].maxV);
        } else if (values[i].type == SET_FLOAT) {
          float *v = (float *)(values[i].value);
          *v = std::clamp(*v + delta, values[i].minV, values[i].maxV);
        } else if (values[i].type == SET_INT) {
          int *v = (int *)(values[i].value);
          *v = std::clamp(*v + (int)delta, (int)values[i].minV,
                          (int)values[i].maxV);
        }
        if (values[i].value == &Global.volume ||
            values[i].value == &Global.masterVolume ||
            values[i].value == &Global.hitVolume)
          Global.volumeChanged = true;
      } else {
        // float v = getSpecialValue(values[i].label);
        // v = std::clamp(v + delta, values[i].minV, values[i].maxV);
        // setSpecialValue(values[i].label, v);
      }
    }
  }

  bool leave = back.action || IsKeyPressed(Global.GO_BACK_KEY);
  back.action = false;
  MutexUnlock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  if (leave) {
    MutexLock(RENDER_BLOCK, UPDATETHREAD_ID);
    MutexLock(SWITCHING_STATE, UPDATETHREAD_ID);
    Global.CurrentState->unload();
    Global.CurrentState.reset(new SettingsMenu());
    Global.CurrentState->init();
    MutexUnlock(SWITCHING_STATE, UPDATETHREAD_ID);
    MutexUnlock(RENDER_BLOCK, UPDATETHREAD_ID);
  }
}

void GeneralSettingsMenu::unload() {
  initializationStage = STATE_UNINITIALIZED;
  topBar.deinit();
  bottomCard.deinit();
  toggles.clear();
  values.clear();
}
void GeneralSettingsMenu::textureOps() {}
