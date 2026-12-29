#pragma once
#include "raylib.h"
#include <string>
#include <vector>

class GameManager;

namespace SkinLoader {

// HD (@2x) mode: enabled by user setting, PC only (at >=800px window height ?)
bool hdModeEnabled();

// Layered skin directories in priority order:
// beatmap folder -> active user skin -> default_skin.
std::vector<std::string> layers(bool includeBeatmap = true,
                                bool useDefaultSkin = false);

// First available texture across dirs/candidates. In HD mode, <stem>@2x.png is
// preferred over <stem>.png within each layer and downsampled to SD size.
Texture2D loadTexture(const std::vector<std::string> &dirs,
                      const std::vector<std::string> &names,
                      int *outLayer = nullptr);

// Incremental load for the render thread's textureOps(): Begin resolves paths,
// Step decodes textures with a per-frame time budget and returns true when done.
void beginGameplaySkinLoad(GameManager &gm,
                           const std::vector<std::string> &dirs,
                           bool onlyIfEmpty);
bool stepGameplaySkinLoad(GameManager &gm, double budgetMs = 30.0);

// Loads every gameplay skin element into gm using layered gap-filling.
// Existing slots are kept when onlyIfEmpty is true (lower layers fill gaps).
void loadGameplaySkinTextures(GameManager &gm,
                              const std::vector<std::string> &dirs,
                              bool onlyIfEmpty);
void unloadGameplaySkinTextures(GameManager &gm);
void filterGameplaySkinTextures(GameManager &gm);

} // namespace SkinLoader
