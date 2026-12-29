#include "settingsParser.hpp"
#include "fs.hpp"
#include "globals.hpp"
#include "iniparser.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#ifdef THREEDS_BUILD
#include <dirent.h>
#include <sys/stat.h>
#endif
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

std::pair<std::string, std::string>
parseLine(std::string line, bool hasSpaceBefore, bool hasSpaceAfter) {
  size_t spliceLocation;
  for (spliceLocation = 0; spliceLocation < line.size(); spliceLocation++)
    if (line[spliceLocation] == ':')
      break;
  if (spliceLocation >= line.size())
    return {"", ""};
  return make_pair(
      line.substr(0, spliceLocation - hasSpaceBefore),
      line.substr(spliceLocation + hasSpaceAfter + 1,
                  line.size() > spliceLocation + 1 + hasSpaceAfter
                      ? line.size() - 1 - spliceLocation - hasSpaceAfter
                      : 0));
}

static std::string trimIni(std::string_view s) {
  size_t a = 0;
  while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
    a++;
  size_t b = s.size();
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
    b--;
  return std::string(s.substr(a, b - a));
}

static std::map<std::string, std::vector<std::pair<std::string, std::string>>>
readSectionedIni(const std::string &path) {
  std::map<std::string, std::vector<std::pair<std::string, std::string>>> ini;
  std::string content = readFileToString(path);
  if (content.empty())
    return ini;
  std::istringstream iss(content);
  std::string section;
  std::string line;
  while (std::getline(iss, line)) {
    size_t comment = line.find("//");
    if (comment != std::string::npos)
      line.erase(comment);
    comment = line.find(';');
    if (comment != std::string::npos)
      line.erase(comment);
    line = trimIni(line);
    if (line.empty())
      continue;
    if (line.front() == '[' && line.back() == ']') {
      section = trimIni(std::string_view(line).substr(1, line.size() - 2));
      continue;
    }
    if (section.empty())
      continue;
    size_t pos = line.find_first_of(":=");
    if (pos == std::string::npos)
      continue;
    std::string key = trimIni(std::string_view(line).substr(0, pos));
    std::string val = trimIni(std::string_view(line).substr(pos + 1));
    if (!key.empty())
      ini[section].push_back({key, val});
  }
  return ini;
}

static std::vector<std::pair<std::string, float *>>
skinScaleEntries(Globals::SkinScale &s) {
  return {
      {"skinScale_hitcircle", &s.hitcircle},
      {"skinScale_hitcircleoverlay", &s.hitcircleoverlay},
      {"skinScale_approachcircle", &s.approachcircle},
      {"skinScale_reverseArrow", &s.reverseArrow},
      {"skinScale_sliderb", &s.sliderb},
      {"skinScale_sliderfollow", &s.sliderfollow},
      {"skinScale_sliderScorePoint", &s.sliderScorePoint},
      {"skinScale_hit0", &s.hit0},
      {"skinScale_hit50", &s.hit50},
      {"skinScale_hit100", &s.hit100},
      {"skinScale_hit300", &s.hit300},
      {"skinScale_spinnerBottom", &s.spinnerBottom},
      {"skinScale_spinnerTop", &s.spinnerTop},
      {"skinScale_spinnerCircle", &s.spinnerCircle},
      {"skinScale_spinnerMetre", &s.spinnerMetre},
      {"skinScale_spinnerApproach", &s.spinnerApproach},
      {"skinScale_spinnerBack", &s.spinnerBack},
      {"skinScale_numbers", &s.numbers},
      {"skinScale_cursor", &s.cursor},
      {"skinScale_spinnerMeterOffset", &s.spinnerMeterOffset},
      {"skinScale_skinHitCircleOverlap", &s.skinHitCircleOverlap},
      {"skinScale_skinComboOverlap", &s.skinComboOverlap},
      {"skinScale_skinScoreOverlap", &s.skinScoreOverlap},
  };
}

std::string resolveSkinPath(const std::string &skinPath) {
  std::string p = skinPath.empty() ? Global.skinPath : skinPath;
  if (p.empty())
    p = "resources/skin";
  if (p.front() == '/' || p.find(":/") != std::string::npos ||
      p.find(":\\") != std::string::npos)
    return p;
  return Global.GameBinaryPath + "/" + p;
}

static bool skinDirExists(const std::string &dir) {
#ifdef THREEDS_BUILD
  // std::filesystem can fail on 3DS sdmc:/ paths; use raw POSIX devoptab calls.
  DIR *d = opendir(dir.c_str());
  if (d != nullptr) {
    closedir(d);
    return true;
  }
  return false;
#else
  return check_dir(dir) != 0;
#endif
}

static std::vector<std::string> listSubdirs(const std::string &dir) {
  std::vector<std::string> names;
#ifdef THREEDS_BUILD
  DIR *d = opendir(dir.c_str());
  if (d != nullptr) {
    struct dirent *ent;
    while ((ent = readdir(d)) != nullptr) {
      std::string name = ent->d_name;
      if (name.empty() || name[0] == '.')
        continue;
      struct stat st;
      if (stat((dir + "/" + name).c_str(), &st) == 0 && S_ISDIR(st.st_mode))
        names.push_back(name);
    }
    closedir(d);
  }
#else
  std::error_code ec;
  for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
    if (entry.is_directory(ec))
      names.push_back(entry.path().filename().string());
  }
#endif
  std::sort(names.begin(), names.end());
  return names;
}

std::vector<std::string> getAvailableSkins() {
  std::vector<std::string> skins;
  auto add = [&](const std::string &relative) {
    if (!skinDirExists(resolveSkinPath(relative)))
      return;
    if (std::find(skins.begin(), skins.end(), relative) == skins.end())
      skins.push_back(relative);
  };

  add("resources/default_skin");
  add("resources/skin");

  std::string resourcesDir = resolveSkinPath("resources");
  for (const auto &name : listSubdirs(resourcesDir)) {
    if (name == "default_skin" || name == "skin" || name == "external")
      continue;
    if (checkIfExists((resourcesDir + "/" + name + "/skin.ini").c_str()))
      add("resources/" + name);
  }

  std::string externalDir = resolveSkinPath("resources/external");
  for (const auto &name : listSubdirs(externalDir))
    add("resources/external/" + name);

  return skins;
}

void applyIniFonts(const INISettings &ini) {
  const auto &f = ini.fonts;
  if (f.hasHitCirclePrefix) Global.skinHitCirclePrefix = f.hitCirclePrefix;
  if (f.hasHitCircleOverlap) Global.skinScale.skinHitCircleOverlap = (float)f.hitCircleOverlap;
  if (f.hasScorePrefix) Global.skinScorePrefix = f.scorePrefix;
  if (f.hasScoreOverlap) Global.skinScale.skinScoreOverlap = (float)f.scoreOverlap;
  if (f.hasComboPrefix) Global.skinComboPrefix = f.comboPrefix;
  if (f.hasComboOverlap) Global.skinScale.skinComboOverlap = (float)f.comboOverlap;
}

void applyIniGeneral(const INISettings &ini) {
  const auto &g = ini.general;
  if (g.hasAllowSliderBallTint) Global.skinScale.allowSliderBallTint = g.allowSliderBallTint;
  if (g.hasSliderBallFlip) Global.skinScale.sliderBallFlip = g.sliderBallFlip;
  if (g.hasSliderBallFrames) Global.skinScale.sliderBallFrames = g.sliderBallFrames;
}

static void applyUserSkinSettings(const std::string &path) {
  auto ini = readSectionedIni(path);
  auto scaleIt = ini.find("SkinScale");
  if (scaleIt != ini.end()) {
    for (const auto &[key, value] : scaleIt->second) {
      for (const auto &[field, ptr] : skinScaleEntries(Global.skinScale)) {
        if (key == field) {
          try {
            *ptr = std::stof(value);
          } catch (const std::exception &) {
          }
          break;
        }
      }
    }
  }
  auto fontsIt = ini.find("Fonts");
  if (fontsIt != ini.end()) {
    for (const auto &[key, value] : fontsIt->second) {
      if (key == "HitCirclePrefix" && !value.empty())
        Global.skinHitCirclePrefix = value;
      else if (key == "ScorePrefix" && !value.empty())
        Global.skinScorePrefix = value;
      else if (key == "ComboPrefix" && !value.empty())
        Global.skinComboPrefix = value;
    }
  }
}

bool beatmapHasSkin(const std::string &beatmapDir) {
  if (beatmapDir.empty())
    return false;
  std::string dir = resolveSkinPath(beatmapDir);
  if (checkIfExists((dir + "/skin.ini").c_str()) ||
      checkIfExists((dir + "/skinSettings.ini").c_str()))
    return true;
  static const char *prefixes[] = {
      "hitcircle", "hitcircleoverlay", "approachcircle", "default-", "score-",
      "sliderb", "sliderfollowcircle", "sliderscorepoint", "reversearrow",
      "spinner-", "hit0", "hit50", "hit100", "hit300"};
#ifdef THREEDS_BUILD
  DIR *d = opendir(dir.c_str());
  if (d == nullptr)
    return false;
  struct dirent *ent;
  while ((ent = readdir(d)) != nullptr) {
    std::string name = ent->d_name;
    for (const char *p : prefixes) {
      if (name.rfind(p, 0) == 0 && IsFileExtension(name.c_str(), ".png")) {
        closedir(d);
        return true;
      }
    }
  }
  closedir(d);
#else
  std::error_code ec;
  for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
    if (!entry.is_regular_file(ec))
      continue;
    std::string name = entry.path().filename().string();
    for (const char *p : prefixes) {
      if (name.rfind(p, 0) == 0 && IsFileExtension(name.c_str(), ".png"))
        return true;
    }
  }
#endif
  return false;
}

void applySkinSettings(const std::string &skinPath,
                       const std::string &beatmapDir, bool useDefaultSkin) {
  Global.skinScale = Globals::SkinScale();
  Global.skinHitCirclePrefix = "default";
  Global.skinScorePrefix = "score";
  Global.skinComboPrefix = "score";
  Global.skinScale.skinHitCircleOverlap = 18.0f;
  Global.skinScale.skinComboOverlap = 0.0f;
  Global.skinScale.skinScoreOverlap = 0.0f;

  std::vector<std::string> dirs;
  auto add = [&](const std::string &raw) {
    if (raw.empty())
      return;
    std::string d = resolveSkinPath(raw);
    if (std::find(dirs.begin(), dirs.end(), d) == dirs.end())
      dirs.push_back(d);
  };
  if (!useDefaultSkin && Global.settings.useBeatmapSkin && beatmapHasSkin(beatmapDir))
    add(beatmapDir);
  add(useDefaultSkin ? "resources/default_skin" : (skinPath.empty() ? Global.skinPath : skinPath));
  add("resources/default_skin");

  // Low priority first: only keys present in a layer override lower layers.
  // dirs is [beatmap, user skin, default_skin], so iterate in reverse.
  for (auto it = dirs.rbegin(); it != dirs.rend(); ++it) {
    const std::string &dir = *it;
    std::string skinIni = dir + "/skin.ini";
    if (checkIfExists(skinIni.c_str())) {
      INISettings ini = loadSkinIni(skinIni);
      applyIniFonts(ini);
      applyIniGeneral(ini);
    }
    applyUserSkinSettings(dir + "/skinSettings.ini");
  }
}

void applyFontOverlapsFromLayers(const std::vector<std::string> &dirs,
                                 int hitLayer, int comboLayer, int scoreLayer) {
  auto applyOne = [&](int layer, const char *iniKey,
                      const char *settingsKey, float fallback, float &target) {
    target = fallback;
    if (layer < 0 || layer >= (int)dirs.size())
      return;
    const std::string &dir = dirs[layer];
    std::string skinIni = dir + "/skin.ini";
    if (checkIfExists(skinIni.c_str())) {
      INISettings parsed = loadSkinIni(skinIni);
      bool has = false;
      int value = 0;
      if (std::string(iniKey) == "HitCircleOverlap") {
        has = parsed.fonts.hasHitCircleOverlap;
        value = parsed.fonts.hitCircleOverlap;
      } else if (std::string(iniKey) == "ComboOverlap") {
        has = parsed.fonts.hasComboOverlap;
        value = parsed.fonts.comboOverlap;
      } else if (std::string(iniKey) == "ScoreOverlap") {
        has = parsed.fonts.hasScoreOverlap;
        value = parsed.fonts.scoreOverlap;
      }
      if (has)
        target = (float)value;
    }
    auto settings = readSectionedIni(dir + "/skinSettings.ini");
    auto scaleIt = settings.find("SkinScale");
    if (scaleIt != settings.end()) {
      for (const auto &[key, value] : scaleIt->second) {
        if (key == settingsKey) {
          try {
            target = std::stof(value);
          } catch (const std::exception &) {
          }
        }
      }
    }
  };

  applyOne(hitLayer, "HitCircleOverlap", "skinScale_skinHitCircleOverlap",
           -2.0f, Global.skinScale.skinHitCircleOverlap);
  applyOne(comboLayer, "ComboOverlap", "skinScale_skinComboOverlap",
           0.0f, Global.skinScale.skinComboOverlap);
  applyOne(scoreLayer, "ScoreOverlap", "skinScale_skinScoreOverlap",
           0.0f, Global.skinScale.skinScoreOverlap);
}

static void layerBaseSettings(const std::string &dir, Globals::SkinScale &scale,
                              std::string &hit, std::string &score,
                              std::string &combo) {
  scale = Globals::SkinScale();
  scale.skinHitCircleOverlap = -2.0f; // osu! default when no skin.ini exists
  hit = "default";
  score = "score";
  combo = "score";
  std::string skinIni = dir + "/skin.ini";
  if (checkIfExists(skinIni.c_str())) {
    INISettings ini = loadSkinIni(skinIni);
    if (ini.fonts.hasHitCirclePrefix) hit = ini.fonts.hitCirclePrefix;
    if (ini.fonts.hasScorePrefix) score = ini.fonts.scorePrefix;
    if (ini.fonts.hasComboPrefix) combo = ini.fonts.comboPrefix;
    if (ini.fonts.hasHitCircleOverlap)
      scale.skinHitCircleOverlap = (float)ini.fonts.hitCircleOverlap;
    if (ini.fonts.hasScoreOverlap)
      scale.skinScoreOverlap = (float)ini.fonts.scoreOverlap;
    if (ini.fonts.hasComboOverlap)
      scale.skinComboOverlap = (float)ini.fonts.comboOverlap;
  }
}

void applyLayerSkinSettings(const std::string &skinPath) {
  std::string dir = resolveSkinPath(skinPath);
  std::string hit, score, combo;
  layerBaseSettings(dir, Global.skinScale, hit, score, combo);
  Global.skinHitCirclePrefix = hit;
  Global.skinScorePrefix = score;
  Global.skinComboPrefix = combo;
  applyUserSkinSettings(dir + "/skinSettings.ini");
}

bool saveSkinSettings(const std::string &skinPath) {
  std::string dir = resolveSkinPath(skinPath);
  std::string target = dir + "/skinSettings.ini";
  Globals::SkinScale base;
  std::string baseHit, baseScore, baseCombo;
  layerBaseSettings(dir, base, baseHit, baseScore, baseCombo);

  // Only persist explicit overrides relative to this layer's own skin.ini,
  // so inherited values from lower layers never leak into another skin.
  std::vector<std::pair<std::string, float>> scaleOverrides;
  auto curEntries = skinScaleEntries(Global.skinScale);
  auto baseEntries = skinScaleEntries(base);
  for (size_t i = 0; i < curEntries.size(); i++) {
    if (std::abs(curEntries[i].second - baseEntries[i].second) > 0.0001f)
      scaleOverrides.push_back({curEntries[i].first, *curEntries[i].second});
  }
  std::vector<std::pair<std::string, std::string>> fontOverrides;
  if (Global.skinHitCirclePrefix != baseHit)
    fontOverrides.push_back({"HitCirclePrefix", Global.skinHitCirclePrefix});
  if (Global.skinScorePrefix != baseScore)
    fontOverrides.push_back({"ScorePrefix", Global.skinScorePrefix});
  if (Global.skinComboPrefix != baseCombo)
    fontOverrides.push_back({"ComboPrefix", Global.skinComboPrefix});

  if (scaleOverrides.empty() && fontOverrides.empty()) {
    std::remove(target.c_str());
    return true;
  }

  std::string out;
  if (!scaleOverrides.empty()) {
    out += "[SkinScale]\n";
    for (const auto &[key, value] : scaleOverrides) {
      out += key + ":" + std::to_string(value) + "\n";
    }
  }
  if (!fontOverrides.empty()) {
    out += "\n[Fonts]\n";
    for (const auto &[key, value] : fontOverrides)
      out += key + ":" + value + "\n";
  }
  if (!writeStringToFile(target, out)) {
    std::cout << "\e[1;38;5;52m[ERR] \e[38;5;52m"
              << "Failed to open skin settings for write: " << target << std::endl;
    return false;
  }
  return true;
}

void parseSettings() {
  std::string content = readFileToString(Global.GameBinaryPath + "/resources/settings.ini");
  std::string line;
  if (!content.empty()) {
    std::istringstream ifs(content);
    std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m"
              << "Settings ini opened.\n";
    while (std::getline(ifs, line)) {
      if (!line.empty() && line.back() == 13)
        line.pop_back();
      if (line.empty())
        continue;
      std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m" << "Parsing settings"
                << line << std::endl;
      if (line[0] == '[' and line.back() == ']') {
        if (line == "[Settings]") {
          std::string subLine;
          while (std::getline(ifs, subLine)) {
            if (!subLine.empty() && subLine.back() == 13)
              subLine.pop_back();
            if (subLine.empty())
              break;
            if (subLine.size() >= 2 && subLine[0] == '/' && subLine[1] == '/')
              continue;
            try {
              std::pair<std::string, std::string> keyValue =
                  parseLine(subLine, false, false);
              if (keyValue.first == "circleSector") {
                Global.circleSector = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set circleSector to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "BackgroundR") {
                Global.Background.r = std::stoi(keyValue.second);
              } else if (keyValue.first == "BackgroundG") {
                Global.Background.g = std::stoi(keyValue.second);
              } else if (keyValue.first == "BackgroundB") {
                Global.Background.b = std::stoi(keyValue.second);
              } else if (keyValue.first == "BackgroundA") {
                Global.Background.a = std::stoi(keyValue.second);
              } else if (keyValue.first == "FPS") {
                Global.FPS = (int)std::stof(keyValue.second);
              } else if (keyValue.first == "TPS") {
                Global.TPS = std::stoi(keyValue.second);
              } else if (keyValue.first == "offset") {
                Global.offsetTime = (int)std::stof(keyValue.second);
              } else if (keyValue.first == "maxSliderSize") {
                Global.maxSliderSize = std::stoi(keyValue.second);
              } else if (keyValue.first == "extraJudgementTime") {
                //Global.extraJudgementTime = std::stof(keyValue.second); // no cheating hehe
              } else if (keyValue.first == "MouseBlur") {
                Global.MouseBlur = std::stoi(keyValue.second);
              } else if (keyValue.first == "Path") {
                Global.Path = keyValue.second;
              } else if (keyValue.first == "BeatmapLocation") {
                Global.BeatmapLocation = keyValue.second;
              } else if (keyValue.first == "GameBinaryPath") {
                Global.GameBinaryPath = keyValue.second;
              } else if (keyValue.first == "selectedPath") {
                Global.selectedPath = keyValue.second;
              } else if (keyValue.first == "CurrentLocation") {
                Global.CurrentLocation = keyValue.second;
              } else if (keyValue.first == "skinPath") {
                Global.skinPath = keyValue.second;
              } else if (keyValue.first == "MouseTrailSize") {
                Global.MouseTrailSize = std::stoi(keyValue.second);
              } else if (keyValue.first == "masterVolume") {
                Global.masterVolume = std::stof(keyValue.second);
              } else if (keyValue.first == "volume") {
                Global.volume = std::stof(keyValue.second);
              } else if (keyValue.first == "hitVolume") {
                Global.hitVolume = std::stof(keyValue.second);
              } else if (keyValue.first == "enableMouse") {
                Global.enableMouse = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "sliderTexSize") {
                Global.sliderTexSize = std::stof(keyValue.second);
              } else if (keyValue.first == "legacyRender") {
                Global.legacyRender = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "meshSliders") {
                Global.meshSliders = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "useBeatmapSkin") {
                Global.settings.useBeatmapSkin = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "hdSkinAssets") {
#ifndef THREEDS_BUILD
                Global.settings.hdSkinAssets = (bool)std::stoi(keyValue.second);
#endif
              } else if (keyValue.first == "useTopScreen") {
                Global.useTopScreen = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "touchScreenTouchEnabled") {
                Global.touchScreenTouchEnabled = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "snakeIn") {
                Global.snakeIn = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "snakeOut") {
                Global.snakeOut = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "coloredSliders") {
                Global.coloredSliders = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "flatSliders") {
                Global.flatSliders = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "coloredBorder") {
                Global.coloredBorder = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "adaptiveRdpThreshold") {
                Global.adaptiveRdpThreshold = std::stof(keyValue.second);
              } else if (keyValue.first == "meshBorderPortion") {
                Global.meshBorderPortion = std::stof(keyValue.second);
              } else if (keyValue.first == "meshOpacityEdge") {
                Global.meshOpacityEdge = std::stof(keyValue.second);
              } else if (keyValue.first == "meshOpacityCentre") {
                Global.meshOpacityCentre = std::stof(keyValue.second);
              } else if (keyValue.first == "meshShadowAlpha") {
                Global.meshShadowAlpha = std::stof(keyValue.second);
              } else if (keyValue.first == "showFps") {
                Global.settings.showFps = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "showTimePlayed") {
                Global.settings.showTimePlayed = (bool)std::stoi(keyValue.second);
              } else if (keyValue.first == "dimBackground") {
                Global.settings.dimBackground = std::stoi(keyValue.second);
              } else if (keyValue.first == "blurBackground") {
                Global.settings.blurBackground = std::stof(keyValue.second);
              }
            } catch (const std::exception &e) {
              std::cout << "\e[1;38;5;52m[ERR] \e[38;5;52m"
                        << "Failed parsing the settings.ini file: " << e.what()
                        << " in " << subLine << std::endl;
            }
          }
          break;
        }
      }
    }
  }
  // Per-skin scale/overlap/font overrides live in <skinPath>/skinSettings.ini.
  applySkinSettings(Global.skinPath);
  return;
}

bool saveSettings(const std::string &path) {
  std::string target = path.empty() ? (Global.GameBinaryPath + "/resources/settings.ini") : path;
  std::ostringstream ofs;
  ofs << "[Settings]\n";
  ofs << "circleSector:" << Global.circleSector << "\n";
  ofs << "BackgroundR:" << (int)Global.Background.r << "\n";
  ofs << "BackgroundG:" << (int)Global.Background.g << "\n";
  ofs << "BackgroundB:" << (int)Global.Background.b << "\n";
  ofs << "BackgroundA:" << (int)Global.Background.a << "\n";
  ofs << "skinPath:" << Global.skinPath << "\n";
  ofs << "FPS:" << Global.FPS << "\n";
  ofs << "TPS:" << Global.TPS << "\n";
  ofs << "offset:" << Global.offsetTime << "\n";
  ofs << "maxSliderSize:" << Global.maxSliderSize << "\n";
  ofs << "extraJudgementTime:" << Global.extraJudgementTime << "\n";
  ofs << "MouseBlur:" << Global.MouseBlur << "\n";
  ofs << "MouseTrailSize:" << Global.MouseTrailSize << "\n";
  ofs << "masterVolume:" << Global.masterVolume << "\n";
  ofs << "volume:" << Global.volume << "\n";
  ofs << "hitVolume:" << Global.hitVolume << "\n";
  ofs << "enableMouse:" << (Global.enableMouse ? 1 : 0) << "\n";
  ofs << "sliderTexSize:" << Global.sliderTexSize << "\n";
  ofs << "legacyRender:" << (Global.legacyRender ? 1 : 0) << "\n";
  ofs << "meshSliders:" << (Global.meshSliders ? 1 : 0) << "\n";
  ofs << "useBeatmapSkin:" << (Global.settings.useBeatmapSkin ? 1 : 0) << "\n";
  ofs << "hdSkinAssets:" << (Global.settings.hdSkinAssets ? 1 : 0) << "\n";
  ofs << "useTopScreen:" << (Global.useTopScreen ? 1 : 0) << "\n";
  ofs << "touchScreenTouchEnabled:" << (Global.touchScreenTouchEnabled ? 1 : 0) << "\n";
  ofs << "snakeIn:" << (Global.snakeIn ? 1 : 0) << "\n";
  ofs << "snakeOut:" << (Global.snakeOut ? 1 : 0) << "\n";
  ofs << "coloredSliders:" << (Global.coloredSliders ? 1 : 0) << "\n";
  ofs << "flatSliders:" << (Global.flatSliders ? 1 : 0) << "\n";
  ofs << "coloredBorder:" << (Global.coloredBorder ? 1 : 0) << "\n";
  ofs << "adaptiveRdpThreshold:" << Global.adaptiveRdpThreshold << "\n";
  ofs << "meshBorderPortion:" << Global.meshBorderPortion << "\n";
  ofs << "meshOpacityEdge:" << Global.meshOpacityEdge << "\n";
  ofs << "meshOpacityCentre:" << Global.meshOpacityCentre << "\n";
  ofs << "meshShadowAlpha:" << Global.meshShadowAlpha << "\n";
  ofs << "showFps:" << Global.settings.showFps << "\n";
  ofs << "showTimePlayed:" << Global.settings.showTimePlayed << "\n";
  ofs << "blurBackground:" << Global.settings.blurBackground << "\n";
  ofs << "dimBackground:" << Global.settings.dimBackground << "\n";
  if (!writeStringToFile(target, ofs.str())) {
    std::cout << "\e[1;38;5;52m[ERR] \e[38;5;52m" << "Failed to open settings for write: " << target << std::endl;
    return false;
  }
  std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m" << "Saved settings to " << target << std::endl;
  return true;
}
