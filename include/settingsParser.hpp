#pragma once
#include <gamefile.hpp>
#include "iniparser.hpp"
#include <string>
#include <vector>

void parseSettings();
bool saveSettings(const std::string &path = "");

// Active skin directory helpers. Paths may be relative to GameBinaryPath.
std::string resolveSkinPath(const std::string &skinPath = "");
std::vector<std::string> getAvailableSkins();
// Layered merge: beatmap skin -> active user skin -> default_skin.
void applySkinSettings(const std::string &skinPath = "",
                       const std::string &beatmapDir = "",
                       bool useDefaultSkin = false);
bool saveSkinSettings(const std::string &skinPath = "");
// Loads only one directory's own skin.ini + skinSettings.ini (for its editor).
void applyLayerSkinSettings(const std::string &skinPath = "");
bool beatmapHasSkin(const std::string &beatmapDir);

// Applies each digit set's overlap from the skin layer that supplied its digits.
// Layer indices refer to the high->low dirs vector passed by SkinLoader.
void applyFontOverlapsFromLayers(const std::vector<std::string> &dirs,
                                 int hitLayer, int comboLayer, int scoreLayer);

// Applies only the keys actually present in the parsed skin.ini.
void applyIniFonts(const INISettings &ini);
void applyIniGeneral(const INISettings &ini);
