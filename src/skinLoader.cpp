#include "skinLoader.hpp"
#include "fs.hpp"
#include "gamemanager.hpp"
#include "globals.hpp"
#include "settingsParser.hpp"
#include "time_util.hpp"
#include "utils.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <filesystem>
#include <unordered_set>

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
  // Don't gate layers on std::filesystem::exists: on 3DS sdmc:/ paths can fail
  // there. findTexture() probes files directly and falls through if a layer is
  // missing.
  auto add = [&](const std::string &dir) {
    if (dir.empty())
      return;
    // Store resolved paths: on 3DS these need the sdmc:/3ds/ prefix for fopen.
    std::string resolved = resolveSkinPath(dir);
    if (std::find(result.begin(), result.end(), resolved) == result.end())
      result.push_back(resolved);
  };

  if (includeBeatmap && !Global.settings.useDefaultSkin &&
      Global.settings.useBeatmapSkin) {
    std::string beatmapDir = OsuGameManager::getInstance()->lastPath;
    add(beatmapDir);
  }
  add(useDefaultSkin ? "resources/default_skin" : Global.skinPath);
  add("resources/default_skin");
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

static std::string toLower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return (char)std::tolower(c); });
  return s;
}

// One directory listing per layer avoids hundreds of per-candidate fopen()s
// on slow 3DS sd-card I/O.
struct LayerIndex {
  std::unordered_set<std::string> files;
};

static LayerIndex indexLayer(const std::string &dir) {
  LayerIndex out;
  DIR *d = opendir(dir.c_str());
  if (d == nullptr)
    return out;
  struct dirent *ent;
  while ((ent = readdir(d)) != nullptr) {
    std::string name = ent->d_name;
    if (name == "." || name == "..")
      continue;
    out.files.insert(toLower(name));
  }
  closedir(d);
  return out;
}

static std::vector<LayerIndex> indexLayers(const std::vector<std::string> &dirs) {
  std::vector<LayerIndex> out;
  out.reserve(dirs.size());
  for (const auto &dir : dirs)
    out.push_back(indexLayer(dir));
  return out;
}

static TextureMatch findTextureInIndex(
    const std::vector<std::string> &dirs,
    const std::vector<LayerIndex> &indices,
    const std::vector<std::string> &names) {
  const bool hd = hdModeEnabled();
  for (size_t di = 0; di < dirs.size() && di < indices.size(); di++) {
    const std::string &dir = dirs[di];
    const auto &files = indices[di].files;
    // Candidate priority wins over @2x: prefer the HD variant of the first
    // matching candidate rather than an HD variant of a lower-priority one.
    for (const auto &name : names) {
      if (hd) {
        std::string hdName = toLower(stemOf(name) + "@2x.png");
        if (files.count(hdName)) {
          std::string hdPath = dir + "/" + stemOf(name) + "@2x.png";
          return {(int)di, hdPath, true};
        }
      }
      if (files.count(toLower(name)))
        return {(int)di, dir + "/" + name, false};
    }
  }
  return {};
}

static TextureMatch findTexture(const std::vector<std::string> &dirs,
                                const std::vector<std::string> &names) {
  std::vector<LayerIndex> indices = indexLayers(dirs);
  return findTextureInIndex(dirs, indices, names);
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

namespace {
struct LoadSlot {
  Texture2D *target = nullptr;
  std::string path;
  bool is2x = false;
  int layer = -1;
  int *sourceLayer = nullptr;
};

struct SkinLoadJob {
  bool active = false;
  bool onlyIfEmpty = false;
  size_t cursor = 0;
  std::vector<std::string> dirs;
  std::vector<LoadSlot> slots;
  int hitLayer = -1, comboLayer = -1, scoreLayer = -1;
};
SkinLoadJob g_job;
}

void beginGameplaySkinLoad(OsuGameManager &gm,
                           const std::vector<std::string> &dirs,
                           bool onlyIfEmpty) {
  g_job = SkinLoadJob{};
  g_job.active = true;
  g_job.onlyIfEmpty = onlyIfEmpty;
  g_job.dirs = dirs;
  std::vector<LayerIndex> indices = indexLayers(dirs);

  auto add = [&](Texture2D &slot, const std::vector<std::string> &names,
                 int *sourceLayer = nullptr) {
    TextureMatch m = findTextureInIndex(dirs, indices, names);
    if (sourceLayer && *sourceLayer < 0)
      *sourceLayer = m.layer;
    if (onlyIfEmpty && slot.id != 0)
      return;
    if (m.layer < 0)
      return;
    g_job.slots.push_back({&slot, m.path, m.is2x, m.layer, sourceLayer});
  };

  add(gm.hitCircle, {"hitcircle.png"});
  add(gm.hitCircleOverlay, {"hitcircleoverlay.png"});
  add(gm.selectCircle, {"hitcircleselect.png"});
  add(gm.approachCircle, {"approachcircle.png"});
  add(gm.hit0, {"hit0.png"});
  add(gm.hit50, {"hit50.png"});
  add(gm.hit100, {"hit100.png"});
  add(gm.hit300, {"hit300.png"});
  add(gm.sliderscorepoint, {"sliderscorepoint.png"});
  add(gm.sliderfollow, {"sliderfollowcircle.png"});
  add(gm.reverseArrow, {"reversearrow.png"});
  add(gm.spinnerCircle, {"spinner-circle.png"});
  add(gm.spinnerMetre, {"spinner-metre.png"});
  add(gm.spinnerBottom, {"spinner-bottom.png"});
  add(gm.spinnerTop, {"spinner-top.png"});
  add(gm.spinnerApproachCircle, {"spinner-approachcircle.png"});
  add(gm.spinnerBack, {"spinner-background.png"});

  const std::string combo = Global.skinComboPrefix;
  const std::string hit = Global.skinHitCirclePrefix;
  const std::string score = Global.skinScorePrefix;
  for (int d = 0; d < 10; d++) {
    const std::string dig = std::to_string(d);
    add(gm.numbers[d],
        {combo + "-" + dig + ".png", hit + "-" + dig + ".png",
         "default-" + dig + ".png"}, &g_job.comboLayer);
    add(gm.hitCircleNumbers[d],
        {hit + "-" + dig + ".png", combo + "-" + dig + ".png",
         "default-" + dig + ".png"}, &g_job.hitLayer);
    add(gm.scoreNumbers[d],
        {score + "-" + dig + ".png", combo + "-" + dig + ".png",
         "default-" + dig + ".png"}, &g_job.scoreLayer);
  }

  for (int i = 0; i < OsuGameManager::MAX_SLIDERB_FRAMES; i++) {
    char name[32], padded[32];
    std::snprintf(name, sizeof(name), "sliderb%d.png", i);
    std::snprintf(padded, sizeof(padded), "sliderb%02d.png", i);
    std::vector<std::string> names = {name, padded};
    if (i == 0)
      names.push_back("sliderb.png");
    TextureMatch m = findTextureInIndex(dirs, indices, names);
    if (m.layer < 0)
      break;
    if (onlyIfEmpty && gm.sliderbFrames[i].id != 0)
      continue;
    g_job.slots.push_back({&gm.sliderbFrames[i], m.path, m.is2x, m.layer});
  }
}

bool stepGameplaySkinLoad(OsuGameManager &gm, double budgetMs) {
  if (!g_job.active)
    return true;
  double start = getGlobalTimer();
  while (g_job.cursor < g_job.slots.size()) {
    const LoadSlot &s = g_job.slots[g_job.cursor++];
    if (!g_job.onlyIfEmpty)
      UnloadTexture(s.target);
    *s.target = loadSingleTexture(s.path, s.is2x);
    if (s.sourceLayer && *s.sourceLayer < 0 && s.target->id != 0)
      *s.sourceLayer = s.layer;
    if (getGlobalTimer() - start >= budgetMs)
      return false;
  }

  int frameCount = 0;
  for (int i = 0; i < OsuGameManager::MAX_SLIDERB_FRAMES; i++) {
    if (gm.sliderbFrames[i].id == 0)
      break;
    frameCount = i + 1;
  }
  if (frameCount > 0) {
    gm.sliderbFrameCount = frameCount;
    gm.sliderb = gm.sliderbFrames[0];
  }
  applyFontOverlapsFromLayers(g_job.dirs, g_job.hitLayer, g_job.comboLayer,
                              g_job.scoreLayer);
  gm.renderSpinnerBack   = gm.spinnerBack.id != 0;
  gm.renderSpinnerMetre  = gm.spinnerMetre.id != 0;
  gm.renderSpinnerCircle = gm.spinnerCircle.id != 0;
  g_job.active = false;
  return true;
}

void loadGameplaySkinTextures(OsuGameManager &gm,
                              const std::vector<std::string> &dirs,
                              bool onlyIfEmpty) {
  beginGameplaySkinLoad(gm, dirs, onlyIfEmpty);
  while (!stepGameplaySkinLoad(gm, 1000.0)) {}
}

void filterGameplaySkinTextures(OsuGameManager &gm) {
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
  for (int i = 0; i < OsuGameManager::MAX_SLIDERB_FRAMES; i++)
    SetTextureFilter(&gm.sliderbFrames[i], TEXTURE_FILTER_BILINEAR);
}

void unloadGameplaySkinTextures(OsuGameManager &gm) {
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
  for (int i = 0; i < OsuGameManager::MAX_SLIDERB_FRAMES; i++)
    UnloadTexture(&gm.sliderbFrames[i]);
  gm.sliderbFrameCount = 0;
  gm.sliderb = Texture2D{0};
}

} // namespace SkinLoader
