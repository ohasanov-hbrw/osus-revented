#include "gamemanager.hpp"
#include "globals.hpp"
#include "gui.hpp"
#include "hitobject.hpp"
#include "fs.hpp"
#include "menu_shapes/shapes.hpp"
#include "raylib.h"
#include "settingsParser.hpp"
#include "skinLoader.hpp"
#include "state.hpp"
#include "time_util.hpp"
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
  std::string s(b);
  while (s.size() > 3 && s.find('.') != std::string::npos && s.back() == '0')
    s.pop_back();
  if (!s.empty() && s.back() == '.')
    s.pop_back();
  if (s.size() > 4) s = s.substr(0, 4); // keep display compact
  return s;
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

static void drawPreviewTexture(Texture2D *tex, float x, float y, float scaleMul,
                               float baseSize, Color tint) {
  if (tex == NULL || tex->id == 0 || tex->width <= 0)
    return;
  float s = (baseSize / (float)tex->width) * scaleMul;
  DrawTextureRotate(tex, x, y, s, 0.0f, tint);
}

// ---------------------------- Skin scale ----------------------------

static constexpr float SKIN_PREVIEW_TOP = 86.0f;
static constexpr float SKIN_PREVIEW_BOTTOM = 250.0f;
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

SkinScalePreviewResources g_skinPreview;


static std::string g_previewBeatmapDir;

static std::vector<std::string> previewLayers() {
  bool beatmap = !g_previewBeatmapDir.empty() &&
                 beatmapHasSkin(g_previewBeatmapDir);
  return SkinLoader::layers(beatmap, Global.settings.useDefaultSkin);
}

Texture2D loadPreviewTex(const char *filename) {
  Texture2D t = SkinLoader::loadTexture(previewLayers(), {filename});
  if (t.id != 0)
    SetTextureFilter(&t, TEXTURE_FILTER_BILINEAR);
  return t;
}


void drawGuideOnTopCircle(float x, float y, float diameter, Color c) {
  drawGuideCircle(x, y, diameter, c);
}

// ---------------------------- Skin selector ----------------------------

SkinSelectorMenu::SkinSelectorMenu() {}

void SkinSelectorMenu::rebuildList() {
  skins = getAvailableSkins();
  skinList.objects.clear();
  skinList.text.clear();

  constexpr std::string_view kPrefix = "resources/";
  for (const auto &skin : skins) {
    std::string_view label = skin;
    if (label.substr(0, kPrefix.size()) == kPrefix) {
      label.remove_prefix(kPrefix.size());
    }
    skinList.text.emplace_back(label);
  }

  skinList.init();
  skinList.scrollWithoutHover = true;
  if (skinList.selectedindex >= (int)skins.size())
    skinList.selectedindex = 0;
  infoFormatted.clear();
}

void SkinSelectorMenu::init() {
  initializationStage = STATE_UNINITIALIZED;
  Global.NeedForBackgroundClear = true;
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;

  setupCards(topBar, bottomCard);
  title = TextBox({rightMostX - 270, bottomMostY - 30}, {620, 34}, {0, 0, 0, 0},
                  "Skin Selector", WHITE, MenuFontSize(40), 2000);
  description = TextBox({320, topMostY + 48}, {620, 40}, WHITE,
                        " Select a skin. Its skin.ini [Fonts] and skinSettings.ini are loaded. ",
                        {0, 0, 0, 0}, MenuFontSize(20), 2000);
  info.SetFontSize(MenuFontSize(20));
  info.SetSpacing(2);
  info.SetWrapWords(true);
  info.SetBox((Rectangle){leftMostX + 20, topMostY + 80,
                          (rightMostX - 330) - (leftMostX + 20),
                          (bottomMostY - topMostY) - 120});

  back = Button({leftMostX + 15, bottomMostY - 15}, {20, 20},
                {0xAA, 0x00, 0xAA, 192}, "x", BLACK, 20);
  selectButton = Button({rightMostX - 105/2. - 10, bottomMostY - 10 - 20}, {105, 40},
                        {0xAA, 0x00, 0xAA, 192}, (char *)"Select", BLACK,
                        MenuFontSize(20));
  skinList = SelectableList({rightMostX - 310/2., 240}, {300, 300},
                            {72, 52, 92, 220}, {}, WHITE, MenuFontSize(16),
                            26, 60);
  rebuildList();
  statusText.clear();
  initializationStage = STATE_INITIALIZED;
}

void SkinSelectorMenu::render() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
  topBar.render();
  bottomCard.render();
  title.render();
  description.render();
  info.Draw(HAlign::Left, VAlign::Top, WHITE);
  skinList.render();
  back.render();
  selectButton.render();
  MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
}

void SkinSelectorMenu::update() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  MutexLock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;

  if(Global.Wheel)
    statusText = "";
  if (Global.ScaleUpdated) {
    updateCards(topBar, bottomCard);
    title.position = {rightMostX - 270, bottomMostY - 30};
    title.size = {620, 34};
    description.position = {320, topMostY + 48};
    description.size = {620, 40};
    info.SetBox((Rectangle){leftMostX + 20, topMostY + 80,
                            (rightMostX - 330) - (leftMostX + 20),
                            (bottomMostY - topMostY) - 120});
    back.position = {leftMostX + 15, bottomMostY - 15};
    selectButton.position = {rightMostX - 105/2. - 10, bottomMostY - 10 - 20};
    skinList.position = {rightMostX - 310/2., 240};
    skinList.size = {300, 300};
    int prev = skinList.selectedindex;
    rebuildList();
    if (!skins.empty())
      skinList.selectedindex = std::clamp(prev, 0, (int)skins.size() - 1);
  }
  description.focused = true;
  description.update();

  skinList.update();
  selectButton.update();
  back.update();

  const char *selected =
      (skinList.selectedindex >= 0 &&
       skinList.selectedindex < (int)skins.size())
          ? skins[skinList.selectedindex].c_str()
          : "None";
  char buffer[1024];
  std::snprintf(buffer, sizeof(buffer),
                "Skin Selector\n\nActive: %s\n\nSelected: %s\n\n%s\n\n",
                Global.skinPath.c_str(), selected, statusText.c_str());
  std::string text(buffer);
  if (text != infoFormatted) {
    infoFormatted = text;
    info.SetText(text);
  }

  bool choose = selectButton.action;
  selectButton.action = false;
  bool leave = back.action || IsKeyPressed(Global.GO_BACK_KEY);
  back.action = false;
  MutexUnlock(ACCESSING_OBJECTS, UPDATETHREAD_ID);

  if (choose && skinList.selectedindex >= 0 &&
      skinList.selectedindex < (int)skins.size()) {
    Global.skinPath = skins[skinList.selectedindex];
    applySkinSettings(Global.skinPath);
    saveSettings();
    Global.GameTextures = TEXTUREOPS_START_LOADING;
    statusText = "Applied skin: " + Global.skinPath;
    infoFormatted.clear();
  }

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

void SkinSelectorMenu::unload() {
  initializationStage = STATE_UNINITIALIZED;
  topBar.deinit();
  bottomCard.deinit();
  skinList.objects.clear();
  info.Unload();
  infoFormatted.clear();
}

void SkinSelectorMenu::textureOps() {}

SkinScaleMenu::SkinScaleMenu(bool beatmapSkinMode)
    : beatmapSkinMode(beatmapSkinMode) {}

void SkinScaleMenu::layoutRows() {
  rows.clear();
  auto add = [&](const std::string &name, float *v) {
    Row r;
    r.name = name;
    r.value = v;
    r.step = 0.01f;
    r.minV = 0.05f;
    r.maxV = 5.f;
    rows.push_back(r);
  };
  auto addC = [&](const std::string &name, float *v) {
    Row r;
    r.name = name;
    r.value = v;
    r.step = 1.f;
    r.minV = -20.f;
    r.maxV = 20.f;
    rows.push_back(r);
  };
  auto addO = [&](const std::string &name, float *v) {
    Row r;
    r.name = name;
    r.value = v;
    r.step = 1.f;
    r.minV = -512.f;
    r.maxV = 1024.f;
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
  addC("SpinnerMeterOffset", &Global.skinScale.spinnerMeterOffset);
  add("Numbers", &Global.skinScale.numbers);
  addO("HitCircleOverlap", &Global.skinScale.skinHitCircleOverlap);
  addO("ComboOverlap", &Global.skinScale.skinComboOverlap);
  addO("ScoreOverlap", &Global.skinScale.skinScoreOverlap);
  add("Cursor", &Global.skinScale.cursor);
  

  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  (void)leftMostX;

  float y0 = topMostY + SKIN_LIST_TOP;
  float listBottom = bottomMostY - SKIN_LIST_BOTTOM;
  maxScroll = scroll;
  for (size_t i = 0; i < rows.size(); i++) {
    float y = y0 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    rows[i].minus =
        Button({rightMostX - 150, y}, {24, 24}, {0xAA, 0x00, 0xAA, 192},
               "-", WHITE, MenuFontSize(20));
    rows[i].plus =
        Button({rightMostX - 75, y}, {24, 24}, {0xAA, 0x00, 0xAA, 192},
               "+", WHITE, MenuFontSize(20));
    rows[i].resetOne =
        Button({rightMostX - 35, y}, {32, 24}, {80, 60, 80, 255}, "R",
               WHITE, MenuFontSize(20));
  if ((y > bottomMostY - SKIN_LIST_BOTTOM))
      maxScroll++;
            }
  int visible = (int)((listBottom - y0) / SUBSTATE_ROW_H);
  if (visible < 1)
    visible = 1;
  //maxScroll = std::max(0, (int)rows.size() - visible);
  if (scroll > maxScroll)
    scroll = maxScroll;
}

void SkinScaleMenu::init() {
  initializationStage = STATE_UNINITIALIZED;
  Global.NeedForBackgroundClear = true;
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;

  g_previewBeatmapDir = beatmapSkinMode ? GameManager::getInstance()->lastPath : "";
  // The editor shows only the target skin's own settings (not inherited ones).
  applyLayerSkinSettings(beatmapSkinMode ? g_previewBeatmapDir : Global.skinPath);
  g_skinPreview.uiScale = Global.skinScale;
  setupCards(topBar, bottomCard);
  title = TextBox({rightMostX - 300 + 95, bottomMostY - 45}, {620, 34}, {0, 0, 0, 0},
                  beatmapSkinMode ? "Beatmap Skin Scale" : "Skin Scale",
                  WHITE, MenuFontSize(20), 2000);
  description = TextBox(
      {320, topMostY + 48}, {620, 40}, WHITE,
      beatmapSkinMode
          ? " Edits the beatmap's skinSettings.ini (beatmap skin overrides user skin) "
          : " Edits apply now and are saved to this skin's skinSettings.ini on exit ",
      {0,0,0,0}, MenuFontSize(20), 2000);

  back = Button({leftMostX + 15, bottomMostY - 15}, {20, 20},
                {0xAA, 0x00, 0xAA, 192}, "x", BLACK, 20);
  // Spaced away from x to avoid overlap (x right edge at +25, this starts at 45).
  reset = Button({leftMostX + 90, bottomMostY - 15}, {70, 20},
                 {0xAA, 0xAA, 0xAA, 192}, "Reset", BLACK, 20);
  scroll = 0;
  previewPage = 0;
  previewAnimTime = 0.0;
  previewHitStage = 0;
  previewHitTimer = 0.0;
  previewSpinnerAngle = 0.0f;
  previewSpinnerAccum = 0.0f;

  // Page switching buttons on same level as x/reset (bottom card row).
  const char *labels[3] = {"Circles", "Sliders", "Spinners"};
  float btnY = bottomMostY - 15;
  float startX = rightMostX - 300;
  for (int i = 0; i < 3; i++) {
    Color c = (i == previewPage) ? Color{0xAA, 0x00, 0xAA, 255}
                                 : Color{64, 48, 64, 192};
    pageButtons[i] =
        Button({startX + (float)i * 95.0f, btnY}, {90, 24}, c,
               (char *)labels[i], WHITE, MenuFontSize(20));
  }


  layoutRows();
  initializationStage = STATE_INITIALIZED;
}


void unloadSkinScalePreviewTextures() {
  GameManager *gm = GameManager::getInstance();
  if (!gm)
    return;
  SkinLoader::unloadGameplaySkinTextures(*gm);
  UnloadTexture(&gm->sliderout);
  g_skinPreview.texturesLoaded = false;
  g_skinPreview.texturesStarted = false;
  g_skinPreview.texturesNeedUnload = false;
}

void unloadSkinScalePreviewSlider() {
  if (g_skinPreview.slider != nullptr) {
    // Slider::unloadTextures() only frees sliderTexture when readyToDelete is set.
    g_skinPreview.slider->readyToDelete = true;
    g_skinPreview.slider->unloadTextures();
    g_skinPreview.slider->deinit();
    delete g_skinPreview.slider;
    g_skinPreview.slider = nullptr;
  }
  g_skinPreview.sliderReady = false;
  g_skinPreview.sliderNeedUnload = false;
}

void unloadSkinScalePreviewResources() {
  if (g_skinPreview.sliderNeedUnload)
    unloadSkinScalePreviewSlider();
  if (g_skinPreview.texturesNeedUnload || g_skinPreview.texturesLoaded)
    unloadSkinScalePreviewTextures();
}

void loadSkinScalePreviewTextures() {
  GameManager *gm = GameManager::getInstance();
  if (!gm || g_skinPreview.texturesLoaded)
    return;
  if (!g_skinPreview.texturesStarted) {
    applySkinSettings(Global.skinPath, g_previewBeatmapDir,
                      Global.settings.useDefaultSkin);
    SkinLoader::beginGameplaySkinLoad(*gm, previewLayers(), false);
    g_skinPreview.texturesStarted = true;
  }
  if (!SkinLoader::stepGameplaySkinLoad(*gm, 30.0))
    return;
  // Keep the edited layer's own scale/overlap values visible while editing.
  Global.skinScale = g_skinPreview.uiScale;
  SkinLoader::filterGameplaySkinTextures(*gm);
  // Non-mesh/non-legacy slider body gradient, normally built during gameplay.
  Image sliderIn = LoadImage((Global.GameBinaryPath + "/resources/sliderin.png").c_str());
  if (sliderIn.data != NULL) {
    ImageColorReplace(&sliderIn, {255, 255, 255, 159}, {255, 255, 255, 0});
    Image gradient = GenImageGradientRadial(sliderIn.width, sliderIn.height, 0.1,
                                            {255, 0, 0, 255}, {0, 0, 0, 0});
    if (gradient.data != NULL)
      gm->sliderout = LoadTextureFromImage(&gradient);
    UnloadImage(&gradient);
    UnloadImage(&sliderIn);
  }
  g_skinPreview.texturesLoaded = true;
  g_skinPreview.texturesNeedUnload = false;
}

// only runs in render~
void SkinScaleMenu::ensurePreviewSlider() {
  if (g_skinPreview.sliderReady && g_skinPreview.slider != nullptr)
    return;
  GameManager *gm = GameManager::getInstance();
  if (!gm)
    return;

  // Sane defaults for preview (used by slider init math).
  if (gm->circlesize <= 1.0f)
    gm->circlesize = 54.48f * 2.0f;
  if (gm->sliderSpeed <= 0.0)
    gm->sliderSpeed = 1.0;
  if (gm->slidertickrate <= 0.0f)
    gm->slidertickrate = 1.0f;
  if (gm->gameFile.preempt <= 0)
    gm->gameFile.preempt = 600;
  if (gm->gameFile.fade_in <= 0)
    gm->gameFile.fade_in = 400;
  gm->currentTimingSettings.beatLength = 400.0f;
  gm->currentTimingSettings.sliderSpeedOverride = 1.0;

  // Build a simple slider curve in preview area (linear, valid lengths).
  HitObjectData d;
  d.x = 180;
  d.y = 170;
  d.ex = 180;
  d.ey = 170;
  d.time = 0;
  d.type = 2;
  d.hitSound = 0;
  d.curveType = 'L';
  d.curvePoints.clear();
  d.curvePoints.push_back({420, 170}); // end point
  d.slides = 1;
  d.length = 240.0f;
  d.timing.beatLength = 400.0f;
  d.timing.sliderSpeedOverride = 1.0;
  d.colour = {180, 120, 220};
  d.comboNumber = 13;
  d.index = 0;
  d.lengths.clear();
  {
    Vector2 a{(float)d.x, (float)d.y};
    Vector2 b{(float)d.curvePoints[0].first, (float)d.curvePoints[0].second};
    float len = sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
    d.lengths.push_back(len);
    d.totalLength = len;
    d.extraPos = b;
  }

  if (g_skinPreview.slider != nullptr) { // path where slider is not ready, but exists...
    g_skinPreview.slider->readyToDelete = true;
    g_skinPreview.slider->unloadTextures();
    g_skinPreview.slider->deinit();
    delete g_skinPreview.slider;
    g_skinPreview.slider = nullptr;
  }
  g_skinPreview.slider = new Slider(d);
  gm->circlesize = 54.48f * 2.0f;
  g_skinPreview.slider->init();
  g_skinPreview.slider->data.colour = {180, 120, 220};
  g_skinPreview.slider->state = true;
  g_skinPreview.slider->is_hit_at_first = true;
  g_skinPreview.slider->is_hit_at_end = false;
  g_skinPreview.slider->inSlider = true;
  g_skinPreview.slider->repeat = true;
  g_skinPreview.sliderReady = true;
  g_skinPreview.sliderNeedUnload = false;
}

void SkinScaleMenu::updatePreviewSliderAnim() {
  Slider *slider = g_skinPreview.slider;
  if (!g_skinPreview.sliderReady || slider == nullptr)
    return;
  GameManager *gm = GameManager::getInstance();
  if (!gm)
    return;

  // Animate along the slider path using our own timer, so that slider update isnt needed
  double period = 1.6; // seconds
  double t = fmod(previewAnimTime, period) / period; // 0..1
  double pos = t * (double)slider->data.length;
  slider->position = pos;
  slider->time = pos;
  slider->curRepeat = 0;
  slider->calPos = (int)std::floor(pos);
  if (slider->calPos < 0)
    slider->calPos = 0;
  if (!slider->renderPoints.empty()) {
    if (slider->calPos >= (int)slider->renderPoints.size())
      slider->calPos = (int)slider->renderPoints.size() - 1;
  } else {
    slider->calPos = 0;
  }
  slider->state = true;
  slider->is_hit_at_first = true;
  slider->inSlider = true;
  slider->followAnim = 1.0f;

  // Provide gm timing for renderMeshBody, snaking isnt shown tho.
  gm->currentTime = previewAnimTime; // seconds
  gm->gameFile.preempt = 600;
  gm->gameFile.fade_in = 400;
}

void renderCirclePreviewOwn(Texture2D *hitCircle, Texture2D *hitCircleOverlay,
                                   Texture2D *approachCircle, Texture2D *hit0,
                                   Texture2D *hit50, Texture2D *hit100,
                                   Texture2D *hit300, Texture2D *numbers,
                                   float cs, double animTime, int hitStage) {
  float leftCx = 180;
  float leftCy = 170;
  Color ring = {255, 200, 235, 255};

  // Animated approach (0..1 loop).
  float t = (float)fmod(animTime, 1.2) / 1.2f;
  float approachScale = 3.5f * easeInOutCubic(1.0f - t) + 1.0f;
  if (approachScale < 1.0f)
    approachScale = 1.0f;
  approachScale *= 1.2f;

  // Draw textures first.
  if (hitCircle->id != 0)
    drawPreviewTexture(hitCircle, leftCx, leftCy, Global.skinScale.hitcircle, cs,
                       Fade(ring, 1.0f));
  if (hitCircleOverlay->id != 0)
    drawPreviewTexture(hitCircleOverlay, leftCx, leftCy,
                       Global.skinScale.hitcircleoverlay, cs, WHITE);
  // combo number "1"
  if (numbers[1].id != 0 && Global.textureSize.comboNumber > 0) {
    float ns = (cs / (float)Global.textureSize.comboNumber) * Global.skinScale.numbers;
    //DrawTextureRotate(&numbers[1], leftCx, leftCy, ns, 0.0f, WHITE);

    DrawCNumbersCenter(13, leftCx, leftCy, (cs/(float)Global.textureSize.comboNumber) * Global.skinScale.numbers, Fade(WHITE,1),
                       numbers, Global.skinScale.skinHitCircleOverlap);
  }
  if (approachCircle->id != 0)
    drawPreviewTexture(approachCircle, leftCx, leftCy,
                       Global.skinScale.approachcircle * approachScale, cs,
                       Fade(ring, 0.9f));

  drawGuideOnTopCircle(leftCx, leftCy, cs,
                       {120, 220, 120, 255});
  drawGuideOnTopCircle(leftCx, leftCy,
                       cs * approachScale / 1.2f,
                       {120, 180, 255, 255});

  // Right side: animated judgement/points scaling (0,50,100,300 loop).
  float rx = 430;
  float ry = 170;
  Texture2D *jt = hit0;
  if (hitStage == 1)
    jt = hit50;
  else if (hitStage == 2)
    jt = hit100;
  else if (hitStage == 3)
    jt = hit300;

  // "click" pulse animation
  float p = (float)fmod(animTime, 0.8) / 0.8f;
  float pulse = 1.0f + 0.15f * (1.0f - easeOutQuad(std::min(p * 2.0f, 1.0f)));
  (void)pulse;
  if (jt->id != 0) {
    float scaleMul = Global.skinScale.hit0;
    if (hitStage == 1) scaleMul = Global.skinScale.hit50;
    if (hitStage == 2) scaleMul = Global.skinScale.hit100;
    if (hitStage == 3) scaleMul = Global.skinScale.hit300;
    drawPreviewTexture(jt, rx, ry, scaleMul, cs * 0.7f, WHITE);
  }

  drawGuideOnTopCircle(rx, ry, cs, {220, 160, 120, 255});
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
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;

  float cs = 54.48f * 2.0f;

  // ---------------- Top half: preview ----------------
  // Wait until the incremental texture load finishes before drawing any demo
  // objects (circle, slider, spinner, combo/score numbers).
  if (g_skinPreview.texturesLoaded) {
  GameManager *gm = GameManager::getInstance();
  if (previewPage == 0) {
    renderCirclePreviewOwn(&gm->hitCircle, &gm->hitCircleOverlay,
                           &gm->approachCircle, &gm->hit0,
                           &gm->hit50, &gm->hit100, &gm->hit300,
                           &gm->hitCircleNumbers[0], cs, previewAnimTime,
                           previewHitStage);
  } else if (previewPage == 1) {
    // Slider preview: real slider render (mesh/legacy based on current setting).
    ensurePreviewSlider();
    updatePreviewSliderAnim();
    Slider *previewSlider = g_skinPreview.slider;
    if (gm && previewSlider && g_skinPreview.sliderReady) {
      bool oldSnakeIn = Global.snakeIn;
      bool oldSnakeOut = Global.snakeOut;
      Global.snakeIn = false;
      Global.snakeOut = false;
      gm->gameFile.preempt = 600;
      gm->gameFile.fade_in = 400;
      if (Global.sliderTexSize <= 0.0f) Global.sliderTexSize = 2.0f;

      // Advance elapsed time so the slider ball animation runs in preview too.
      double nowMs = (fmod(previewAnimTime, 10.0) + 0.001) * 1000.0;
      if (!Global.meshSliders) {
        bool needsBuild = !previewSlider->data.textureLoaded ||
                          (previewSlider->last < (int)previewSlider->renderPoints.size());
        if (needsBuild) {
          nowMs = (double)previewSlider->data.time - (double)gm->gameFile.preempt +
                  (double)gm->gameFile.fade_in * 0.65;
        }
      }
      gm->currentTime = nowMs / 1000.0;

      previewSlider->data.time = 0;
      previewSlider->state = true;
      previewSlider->is_hit_at_first = true;
      previewSlider->inSlider = true;
      previewSlider->followAnim = 1.0f;
      double period = 1.6;
      double tAnim = fmod(previewAnimTime, period) / period;
      double pos = tAnim * (double)previewSlider->data.length;
      previewSlider->position = pos;
      previewSlider->time = pos;
      previewSlider->curRepeat = 0;
      previewSlider->calPos = (int)std::floor(pos);
      previewSlider->hideApproachCircle = true;
      if (previewSlider->calPos < 0) previewSlider->calPos = 0;
      if (!previewSlider->renderPoints.empty() &&
          previewSlider->calPos >= (int)previewSlider->renderPoints.size())
        previewSlider->calPos = (int)previewSlider->renderPoints.size() - 1;

      // Real slider render for all modes.
      gm->circlesize = 54.48f * 2.0f;
      if (Global.sliderTexSize <= 0.0f) Global.sliderTexSize = 2.0f;
      if (Global.circleSector < 4) Global.circleSector = 4;
      if (gm->skip <= 0) gm->skip = 0;
      if (gm->smallskip <= 1) gm->smallskip = 1;
      previewSlider->render();

      Global.snakeIn = oldSnakeIn;  
      Global.snakeOut = oldSnakeOut;

      if (!previewSlider->renderPoints.empty()) {
        int idx = previewSlider->calPos;
        Vector2 bp = previewSlider->renderPoints[idx];
        drawGuideOnTopCircle(bp.x, bp.y, cs,
                             {120, 180, 255, 255});
        drawGuideOnTopCircle(bp.x, bp.y, cs * 2.4f,
                             {220, 160, 220, 255});
        Vector2 ep = previewSlider->renderPoints.back();
        drawGuideOnTopCircle(ep.x, ep.y, cs,
                             {255, 200, 120, 255});
      }
    }
} else {
    // Spinner preview (animated)
    float sx = 320;
    float sy = 240;
    Color spinnerColor = WHITE;
    float clampedFade = 1.0f;
    if (gm && gm->renderSpinnerBack) {
      // draw using real helper if gm has textures; we use ours
    }
    if (gm->spinnerBack.id != 0)
      DrawSpinnerBack(&gm->spinnerBack, Fade(WHITE, clampedFade / 2.0f),
                      Global.skinScale.spinnerBack);
    if (gm->spinnerMetre.id != 0) {
      float progress = fmod(previewSpinnerAccum / 720.0f, 1.0f);
      DrawSpinnerMeter(&gm->spinnerMetre, progress, Global.skinScale.spinnerMetre);
    }
    if (gm->spinnerBottom.id != 0)
      DrawTextureRotate(&gm->spinnerBottom, sx, sy,
                        (310.0f / gm->spinnerBottom.width) * Global.skinScale.spinnerBottom,
                        0, Fade(spinnerColor, clampedFade));
    if (gm->spinnerTop.id != 0)
      DrawTextureRotate(&gm->spinnerTop, sx, sy,
                        (310.0f / gm->spinnerTop.width) * Global.skinScale.spinnerTop,
                        previewSpinnerAngle, Fade(spinnerColor, clampedFade));
    if (gm->spinnerCircle.id != 0)
      DrawTextureRotate(&gm->spinnerCircle, sx, sy,
                        (310.0f / gm->spinnerCircle.width) * Global.skinScale.spinnerCircle,
                        previewSpinnerAngle, Fade(spinnerColor, clampedFade));
    if (gm->spinnerApproachCircle.id != 0)
      DrawTextureRotate(&gm->spinnerApproachCircle, sx, sy,
                        (387.5f / gm->spinnerApproachCircle.width) * Global.skinScale.spinnerApproach,
                        0, Fade({120, 220, 255, 255}, 0.7f));

  }

  // Combo counter demo (bottom-left) and score demo (top-right), using their
  // own digit sets and overlaps so every overlap row can be tuned directly.
  DrawCNumbersLeft(127, leftMostX + 25, topMostY + SKIN_LIST_TOP - 45, 0.6f,
                   WHITE, &gm->numbers[0], Global.skinScale.skinComboOverlap);
  DrawCNumbersRight(123450, rightMostX - 25, topMostY + 60, 0.5f,
                    Fade(WHITE, 0.85f), &gm->scoreNumbers[0],
                    Global.skinScale.skinScoreOverlap);
  }

  // ---------------- Bottom half: list ----------------
  float y0 = topMostY + SKIN_LIST_TOP;
  float listBottom = bottomMostY - SKIN_LIST_BOTTOM;
  float maxY = 0;
  for (size_t i = 0; i < rows.size(); i++) {
    float y = y0 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (y < y0 || y > listBottom)
      continue;
    if (maxY < y)
      maxY = y;
    DrawRectangleRec(ScaleRect((Rectangle){leftMostX + 16, y - 13,
                                           (640 + Global.ZeroPoint.x / Global.Scale) - leftMostX - 32, 26.f}),
                     {0xAA, 0xAA, 0xAA, 0x22});
    //char line[128];
    //std::snprintf(line, sizeof(line), "%s  x%s", rows[i].name.c_str(),
    //              f2(*rows[i].value).c_str());
    DrawTextEx(&Global.DefaultFont, rows[i].name.c_str(), ScaleCords({leftMostX + 20, y-10}),
               Scale(MenuFontSize(20)), Scale(2), WHITE);
    DrawTextEx(&Global.DefaultFont, f2(*rows[i].value).c_str(), ScaleCords({rows[i].minus.position.x + 18, y-10}),
               Scale(MenuFontSize(20)), Scale(2), WHITE);
    rows[i].minus.render();
    rows[i].plus.render();
    rows[i].resetOne.render();
  }

  // Scroll arrows for list
  if (scroll > 0) {
    DrawTriangle(ScaleCords({320, y0 - 10}),
                 ScaleCords({315, y0 + 10}),
                 ScaleCords({325, y0 + 10}), WHITE);
  }
  if (scroll < maxScroll) {
    DrawTriangle(ScaleCords({320, maxY + 10}),
                 ScaleCords({325, maxY - 10}),
                 ScaleCords({315, maxY - 10}), WHITE);
  }

  // Bottom row controls (same level)
  back.render();
  reset.render();
  for (int i = 0; i < 3; i++)
    pageButtons[i].render();

  MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
}

void SkinScaleMenu::update() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  MutexLock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  float topMostY = 0 - Global.ZeroPoint.y / Global.Scale;
  float bottomMostY = 480 + Global.ZeroPoint.y / Global.Scale;
  float rightMostX = 640 + Global.ZeroPoint.x / Global.Scale;

  if (Global.ScaleUpdated) {
    updateCards(topBar, bottomCard);
    title.position = {rightMostX - 300 + 95, bottomMostY - 45};
    title.size = {620, 34};
    description.position = {320, topMostY + 48};
    description.size = {620, 40};
    back.position = {leftMostX + 15, bottomMostY - 15};
    reset.position = {leftMostX + 90, bottomMostY - 15};
    scroll = 0;
    float btnY = bottomMostY - 15;
    float startX = rightMostX - 300;
    for (int i = 0; i < 3; i++) {
      pageButtons[i].position.x = startX + (float)i * 95.0f;
      pageButtons[i].position.y = btnY;
    }
    layoutRows();
  }
  description.focused = true;
  description.update();
  // Animation timer (update thread cadence ~Global.FrameTime ms)
  double dt = Global.FrameTime / 1000.0;
  if (dt < 0.0) dt = 0.0;
  if (dt > 0.1) dt = 0.1;
  previewAnimTime += dt / 3;
  previewHitTimer += dt / 3;
  if (previewHitTimer >= 0.8) {
    previewHitTimer = 0.0;
    previewHitStage = (previewHitStage + 1) % 4; // 0,50,100,300 loop
  }
  previewSpinnerAngle += (float)(dt * 180.0);
  previewSpinnerAccum += (float)(dt * 360.0);
  if (previewSpinnerAngle > 360000.0f) previewSpinnerAngle = fmod(previewSpinnerAngle, 360.0f);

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
      for (int i = 0; i < 3; i++) {
        Color c = (i == previewPage) ? Color{0xAA, 0x00, 0xAA, 255}
                                    : Color{64, 48, 64, 192};
        pageButtons[i].color = c;
      }
    }
  }

  back.update();
  reset.update();

  float y0 = topMostY + SKIN_LIST_TOP;
  float listBottom = bottomMostY - SKIN_LIST_BOTTOM;
  for (size_t i = 0; i < rows.size(); i++) {
    float y = y0 + (float)i * SUBSTATE_ROW_H - (float)scroll * SUBSTATE_ROW_H;
    if (y < y0 - 2 || y > listBottom)
      continue;
    rows[i].minus.update();
    rows[i].plus.update();
    rows[i].resetOne.update();
    rows[i].minus.action = false;
    rows[i].plus.action = false;
    const bool hold = Global.MouseInFocus && Global.Key1D;
    const int minusSteps = rows[i].minusRepeat.poll(
        hold && CheckCollisionPointRec(Global.MousePosition,
                                       rows[i].minus.getRect()),
        Global.FrameTime);
    const int plusSteps = rows[i].plusRepeat.poll(
        hold && CheckCollisionPointRec(Global.MousePosition,
                                       rows[i].plus.getRect()),
        Global.FrameTime);
    for (int s = 0; s < minusSteps; s++)
      *rows[i].value = std::max(rows[i].minV, *rows[i].value - rows[i].step);
    for (int s = 0; s < plusSteps; s++)
      *rows[i].value = std::min(rows[i].maxV, *rows[i].value + rows[i].step);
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
    saveSkinSettings(beatmapSkinMode ? g_previewBeatmapDir : Global.skinPath);
    MutexLock(RENDER_BLOCK, UPDATETHREAD_ID);
    MutexLock(SWITCHING_STATE, UPDATETHREAD_ID);
    Global.CurrentState->unload();
    if (beatmapSkinMode) {
      g_previewBeatmapDir.clear();
      Global.CurrentState.reset(new PlayMenu());
    } else {
      Global.CurrentState.reset(new SettingsMenu());
    }
    Global.CurrentState->init();
    MutexUnlock(SWITCHING_STATE, UPDATETHREAD_ID);
    MutexUnlock(RENDER_BLOCK, UPDATETHREAD_ID);
  }
}

void SkinScaleMenu::unload() {
  initializationStage = STATE_UNINITIALIZED;

  // Mark resources for unload on render thread
  g_skinPreview.texturesNeedUnload = true;
  g_skinPreview.sliderNeedUnload = true;
  g_skinPreview.sliderReady = false;

  MutexUnlock(SWITCHING_STATE, UPDATETHREAD_ID);
  MutexUnlock(RENDER_BLOCK, UPDATETHREAD_ID);
    
  while(g_skinPreview.texturesNeedUnload || g_skinPreview.sliderNeedUnload || g_skinPreview.texturesLoaded){
    SleepInMs(1);
  }

  MutexLock(RENDER_BLOCK, UPDATETHREAD_ID);
  MutexLock(SWITCHING_STATE, UPDATETHREAD_ID);

  topBar.deinit();
  bottomCard.deinit();
  rows.clear();
}

void SkinScaleMenu::textureOps() {
  // Render thread: unload resources marked by unload().
  if (g_skinPreview.texturesNeedUnload || g_skinPreview.sliderNeedUnload) {
    std::cout << "unloaded textures that were loaded for settings" << std::endl;
    unloadSkinScalePreviewResources();
    return;
  }

  if (initializationStage != STATE_INITIALIZED)
    return;

  loadSkinScalePreviewTextures();
  // Slider preview is built lazily in render() when slider tab is active.
}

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
    addT("Colored slider borders", "Combo colours on slider borders instead of inner", &Global.coloredBorder);
    addT("Snake in", "Animate sliders appearing", &Global.snakeIn);
    addT("Snake out", "Animate sliders dissapearing", &Global.snakeOut);
    addV("Slider tex size", "Non mesh sliders quality", &Global.sliderTexSize,
         0.1f, 0.1f, 4.0f);
    addI("Circle sector", "Circle quality on legacy sliders & generally", &Global.circleSector, 1.0f, 8.0f,
         96.0f);
    addI("Mesh circle sector", "Circle quality on mesh sliders", &Global.meshSliderCap, 1.0f, 8.0f,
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
    addT("Show FPS / TPS",
         "Show FPS counter, might be distracting",
         &Global.settings.showFps);
    addT("Show time played in game",
         "Show progress as min:sec in game, might be distracting",
         &Global.settings.showTimePlayed);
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
    addI("Background Darkness", "Dim the background in gameplay with this percent", &Global.settings.dimBackground, 5.0f, 0.0f, 100.0f);
    addV("Background Blur", "Radius of Gaussian blur applied to background", &Global.settings.blurBackground, 0.5f,
          0.0f, 16.0f);
#ifndef THREEDS_BUILD
    addT("HD skin assets (@2x)",
         "Use @2x textures at >=800p (sharper)",
         &Global.settings.hdSkinAssets);
#endif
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
    " Edits apply now, but are temporary. Save to disk from Settings ";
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
                     {0xAA, 0xAA, 0xAA, 0x22});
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
                     {0xAA, 0xAA, 0xAA, 0x22});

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
    values[i].minus.action = false;
    values[i].plus.action = false;
    const bool hold = Global.MouseInFocus && Global.Key1D;
    const int minusSteps = values[i].minusRepeat.poll(
        hold && CheckCollisionPointRec(Global.MousePosition,
                                       values[i].minus.getRect()),
        Global.FrameTime);
    const int plusSteps = values[i].plusRepeat.poll(
        hold && CheckCollisionPointRec(Global.MousePosition,
                                       values[i].plus.getRect()),
        Global.FrameTime);
    const int steps = plusSteps - minusSteps;
    if (steps != 0) {
      float delta = values[i].step * (float)steps;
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
