#include "skinLoader.hpp"
#include "fs.hpp"
#include "gamemanager.hpp"
#include "globals.hpp"
#include "settingsParser.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace SkinLoader {

bool hdModeEnabled() {
#ifndef THREEDS_BUILD
  return Global.settings.hdSkinAssets; //&& GetScreenHeight() >= 800;
#else
  (void)Global.settings.hdSkinAssets;
  return false;
#endif
}

std::vector<std::string> layers(bool includeBeatmap, bool useDefaultSkin) {
  std::vector<std::string> result;
  auto add = [&](const std::string &dir) {
    if (!dir.empty() && check_dir(resolveSkinPath(dir)))
      result.push_back(dir);
  };

  if (includeBeatmap && !Global.settings.useDefaultSkin &&
      Global.settings.useBeatmapSkin) {
    std::string beatmapDir = GameManager::getInstance()->lastPath;
    add(beatmapDir);
  }
  add(useDefaultSkin ? "resources/default_skin" : Global.skinPath);
  add("resources/default_skin");
  // Deduplicate (e.g. when active skin already is resources/default_skin).
  result.erase(std::unique(result.begin(), result.end()), result.end());
  return result;
}

static std::string stemOf(const std::string &name) {
  size_t dot = name.find_last_of('.');
  return dot == std::string::npos ? name : name.substr(0, dot);
}

static Texture2D loadSingleTexture(const std::string &path, bool is2x) {
  if (!is2x)
    return LoadTexture(path.c_str());
  Image img = LoadImage(path.c_str());
  if (img.data == nullptr)
    return Texture2D{0};
  if (img.width > 1 && img.height > 1)
    ImageResize(&img, img.width / 2, img.height / 2);
  Texture2D tex = LoadTextureFromImage(&img);
  UnloadImage(&img);
  return tex;
}

struct TextureMatch {
  int layer = -1;
  std::string path;
  bool is2x = false;
};

static TextureMatch findTexture(const std::vector<std::string> &dirs,
                                const std::vector<std::string> &names) {
  const bool hd = hdModeEnabled();
  for (size_t di = 0; di < dirs.size(); di++) {
    const std::string &dir = dirs[di];
    // Candidate priority wins over @2x: prefer the HD variant of the first
    // matching candidate rather than an HD variant of a lower-priority one.
    for (const auto &name : names) {
      if (hd) {
        std::string hdPath = dir + "/" + stemOf(name) + "@2x.png";
        if (checkIfExists(hdPath.c_str()))
          return {(int)di, hdPath, true};
      }
      std::string path = dir + "/" + name;
      if (checkIfExists(path.c_str()))
        return {(int)di, path, false};
    }
  }
  return {};
}

Texture2D loadTexture(const std::vector<std::string> &dirs,
                      const std::vector<std::string> &names,
                      int *outLayer) {
  TextureMatch match = findTexture(dirs, names);
  if (outLayer)
    *outLayer = match.layer;
  if (match.layer < 0)
    return Texture2D{0};
  return loadSingleTexture(match.path, match.is2x);
}

void loadGameplaySkinTextures(GameManager &gm,
                              const std::vector<std::string> &dirs,
                              bool onlyIfEmpty) {
  auto assign = [&](Texture2D &slot, const std::vector<std::string> &names) {
    if (onlyIfEmpty && slot.id != 0)
      return;
    if (!onlyIfEmpty)
      UnloadTexture(&slot);
    slot = loadTexture(dirs, names);
  };

  assign(gm.hitCircle, {"hitcircle.png"});
  assign(gm.hitCircleOverlay, {"hitcircleoverlay.png"});
  assign(gm.selectCircle, {"hitcircleselect.png"});
  assign(gm.approachCircle, {"approachcircle.png"});
  assign(gm.hit0, {"hit0.png"});
  assign(gm.hit50, {"hit50.png"});
  assign(gm.hit100, {"hit100.png"});
  assign(gm.hit300, {"hit300.png"});
  assign(gm.sliderscorepoint, {"sliderscorepoint.png"});
  assign(gm.sliderfollow, {"sliderfollowcircle.png"});
  assign(gm.reverseArrow, {"reversearrow.png"});
  assign(gm.spinnerCircle, {"spinner-circle.png"});
  assign(gm.spinnerMetre, {"spinner-metre.png"});
  assign(gm.spinnerBottom, {"spinner-bottom.png"});
  assign(gm.spinnerTop, {"spinner-top.png"});
  assign(gm.spinnerApproachCircle, {"spinner-approachcircle.png"});
  assign(gm.spinnerBack, {"spinner-background.png"});

  const std::string combo = Global.skinComboPrefix;
  const std::string hit = Global.skinHitCirclePrefix;
  const std::string score = Global.skinScorePrefix;
  int hitLayer = -1, comboLayer = -1, scoreLayer = -1;
  auto assignWithLayer = [&](Texture2D &slot,
                             const std::vector<std::string> &names,
                             int &sourceLayer) {
    if (onlyIfEmpty && slot.id != 0) {
      if (sourceLayer < 0)
        sourceLayer = findTexture(dirs, names).layer;
      return;
    }
    if (!onlyIfEmpty)
      UnloadTexture(&slot);
    int layer = -1;
    slot = loadTexture(dirs, names, &layer);
    if (sourceLayer < 0 && slot.id != 0)
      sourceLayer = layer;
  };
  for (int d = 0; d < 10; d++) {
    const std::string dig = std::to_string(d);
    assignWithLayer(gm.numbers[d],
                    {combo + "-" + dig + ".png", hit + "-" + dig + ".png",
                     "default-" + dig + ".png"},
                    comboLayer);
    assignWithLayer(gm.hitCircleNumbers[d],
                    {hit + "-" + dig + ".png", combo + "-" + dig + ".png",
                     "default-" + dig + ".png"},
                    hitLayer);
    assignWithLayer(gm.scoreNumbers[d],
                    {score + "-" + dig + ".png", combo + "-" + dig + ".png",
                     "default-" + dig + ".png"},
                    scoreLayer);
  }

  int frameCount = 0;
  for (int i = 0; i < GameManager::MAX_SLIDERB_FRAMES; i++) {
    char name[32], padded[32];
    std::snprintf(name, sizeof(name), "sliderb%d.png", i);
    std::snprintf(padded, sizeof(padded), "sliderb%02d.png", i);
    std::vector<std::string> names = {name, padded};
    if (i == 0)
      names.push_back("sliderb.png");
    Texture2D frame = loadTexture(dirs, names);
    if (frame.id == 0)
      break;
    Texture2D &slot = gm.sliderbFrames[i];
    if (onlyIfEmpty && slot.id != 0) {
      UnloadTexture(&frame);
    } else {
      if (!onlyIfEmpty)
        UnloadTexture(&slot);
      slot = frame;
    }
    frameCount = i + 1;
  }
  if (frameCount > 0) {
    gm.sliderbFrameCount = frameCount;
    gm.sliderb = gm.sliderbFrames[0];
  }

  // Each digit set's overlap comes from the layer that supplied its digits.
  applyFontOverlapsFromLayers(dirs, hitLayer, comboLayer, scoreLayer);

  gm.renderSpinnerBack   = gm.spinnerBack.id != 0;
  gm.renderSpinnerMetre  = gm.spinnerMetre.id != 0;
  gm.renderSpinnerCircle = gm.spinnerCircle.id != 0;
}

void filterGameplaySkinTextures(GameManager &gm) {
  Texture2D *single[] = {
      &gm.hitCircle,        &gm.hitCircleOverlay, &gm.selectCircle,
      &gm.approachCircle,   &gm.hit0,             &gm.hit50,
      &gm.hit100,           &gm.hit300,           &gm.sliderscorepoint,
      &gm.sliderfollow,     &gm.reverseArrow,     &gm.spinnerCircle,
      &gm.spinnerMetre,     &gm.spinnerBottom,    &gm.spinnerTop,
      &gm.spinnerApproachCircle, &gm.spinnerBack,  &gm.sliderb,
  };
  for (Texture2D *tex : single)
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
  for (int i = 0; i < 10; i++) {
    SetTextureFilter(&gm.numbers[i], TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(&gm.hitCircleNumbers[i], TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(&gm.scoreNumbers[i], TEXTURE_FILTER_BILINEAR);
  }
  for (int i = 0; i < GameManager::MAX_SLIDERB_FRAMES; i++)
    SetTextureFilter(&gm.sliderbFrames[i], TEXTURE_FILTER_BILINEAR);
}

void unloadGameplaySkinTextures(GameManager &gm) {
  Texture2D *single[] = {
      &gm.hitCircle,        &gm.hitCircleOverlay, &gm.selectCircle,
      &gm.approachCircle,   &gm.hit0,             &gm.hit50,
      &gm.hit100,           &gm.hit300,           &gm.sliderscorepoint,
      &gm.sliderfollow,     &gm.reverseArrow,     &gm.spinnerCircle,
      &gm.spinnerMetre,     &gm.spinnerBottom,    &gm.spinnerTop,
      &gm.spinnerApproachCircle, &gm.spinnerBack,
  };
  for (Texture2D *tex : single)
    UnloadTexture(tex);
  for (int i = 0; i < 10; i++) {
    UnloadTexture(&gm.numbers[i]);
    UnloadTexture(&gm.hitCircleNumbers[i]);
    UnloadTexture(&gm.scoreNumbers[i]);
  }
  for (int i = 0; i < GameManager::MAX_SLIDERB_FRAMES; i++)
    UnloadTexture(&gm.sliderbFrames[i]);
  gm.sliderbFrameCount = 0;
  gm.sliderb = Texture2D{0};
}

} // namespace SkinLoader
