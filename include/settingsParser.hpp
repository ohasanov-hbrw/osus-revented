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
void applySkinSettings(const std::string &skinPath = "");
bool saveSkinSettings(const std::string &skinPath = "");

// Applies only the keys actually present in the parsed skin.ini.
void applyIniFonts(const INISettings &ini);
void applyIniGeneral(const INISettings &ini);
