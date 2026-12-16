#include "settingsParser.hpp"
#include "globals.hpp"
#include <fstream>
#include <iostream>


std::pair<std::string, std::string>
parseLine(std::string line, bool hasSpaceBefore, bool hasSpaceAfter) {
  size_t spliceLocation;
  for (spliceLocation = 0; spliceLocation < line.size(); spliceLocation++)
    if (line[spliceLocation] == ':')
      break;
  return make_pair(
      line.substr(0, spliceLocation - hasSpaceBefore),
      line.substr(spliceLocation + hasSpaceAfter + 1,
                  line.size() - 1 - spliceLocation - hasSpaceAfter));
}

void parseSettings() {
  std::ifstream ifs(Global.GameBinaryPath + "/resources/settings.ini");
  std::string line;
  if (ifs.is_open()) {
    std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m"
              << "Settings ini opened.\n";
    while (std::getline(ifs, line)) {
      std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m" << "Parsing settings"
                << line << std::endl;
      if (line[line.size() - 1] == 13)
        line.pop_back();
      if (line[0] == '[' and line[line.size() - 1] == ']') {
        if (line == "[Settings]") {
          std::string subLine;
          while (std::getline(ifs, subLine)) {
            if (subLine.size() == 0)
              break;
            if (subLine[subLine.size() - 1] == 13)
              subLine.pop_back();
            if (subLine.size() == 0)
              break;
            if (subLine[0] == '/' and subLine[1] == '/')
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
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set BackgroundR to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "BackgroundG") {
                Global.Background.g = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set BackgroundG to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "BackgroundB") {
                Global.Background.b = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set BackgroundB to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "BackgroundA") {
                Global.Background.a = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set BackgroundA to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "skinScale_skinNumberOverlap") {
                Global.skinScale.skinNumberOverlap = std::stod(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set skinScale_skinNumberOverlap to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "FPS") {
                Global.FPS = (int)std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set FPS to: " << std::stof(keyValue.second)
                          << std::endl;
              } else if (keyValue.first == "TPS") {
                Global.TPS = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set TPS to: " << std::stoi(keyValue.second)
                          << std::endl;
              } else if (keyValue.first == "offset") {
                Global.offsetTime = (int)std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set offset to: " << std::stof(keyValue.second)
                          << std::endl;
              } else if (keyValue.first == "maxSliderSize") {
                Global.maxSliderSize = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set maxSliderSize to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "extraJudgementTime") {
                Global.extraJudgementTime = std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set extraJudgementTime to: "
                          << std::stof(keyValue.second) << std::endl;
              } else if (keyValue.first == "MouseBlur") {
                Global.MouseBlur = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set MouseBlur to: " << std::stoi(keyValue.second)
                          << std::endl;
              } else if (keyValue.first == "Path") {
                Global.Path = keyValue.second;
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set Path to: " << keyValue.second << std::endl;
              } else if (keyValue.first == "BeatmapLocation") {
                Global.BeatmapLocation = keyValue.second;
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set BeatmapLocation to: " << keyValue.second
                          << std::endl;
              } else if (keyValue.first == "GameBinaryPath") {
                Global.GameBinaryPath = keyValue.second;
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set GameBinaryPath to: " << keyValue.second
                          << std::endl;
              } else if (keyValue.first == "selectedPath") {
                Global.selectedPath = keyValue.second;
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set selectedPath to: " << keyValue.second
                          << std::endl;
              } else if (keyValue.first == "CurrentLocation") {
                Global.CurrentLocation = keyValue.second;
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set CurrentLocation to: " << keyValue.second
                          << std::endl;
              } else if (keyValue.first == "MouseTrailSize") {
                Global.MouseTrailSize = std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set MouseTrailSize to: "
                          << std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "masterVolume") {
                Global.masterVolume = std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set masterVolume to: " << Global.masterVolume
                          << std::endl;
              } else if (keyValue.first == "volume") {
                Global.volume = std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set volume to: " << std::stof(keyValue.second)
                          << std::endl;
              } else if (keyValue.first == "hitVolume") {
                Global.hitVolume = std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set hitVolume to: " << Global.hitVolume
                          << std::endl;
              } else if (keyValue.first == "enableMouse") {
                Global.enableMouse = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set enableMouse to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "sliderTexSize") {
                Global.sliderTexSize = std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set sliderTexSize to: "
                          << std::stof(keyValue.second) << std::endl;
              } else if (keyValue.first == "legacyRender") {
                Global.legacyRender = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set legacyRender to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "meshSliders") {
                Global.meshSliders = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set meshSliders to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "useTopScreen") {
                Global.useTopScreen = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set useTopScreen to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "touchScreenTouchEnabled") {
                Global.touchScreenTouchEnabled =
                    (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set touchScreenTouchEnabled to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "snakeIn") {
                Global.snakeIn = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set snakeIn to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "snakeOut") {
                Global.snakeOut = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set snakeOut to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "coloredSliders") {
                Global.coloredSliders = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set coloredSliders to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "flatSliders") {
                Global.flatSliders = (bool)std::stoi(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set flatSliders to: "
                          << (bool)std::stoi(keyValue.second) << std::endl;
              } else if (keyValue.first == "adaptiveRdpThreshold") {
                Global.adaptiveRdpThreshold = std::stof(keyValue.second);
                std::cout << "\e[1;38;5;21m[SET] \e[38;5;236m"
                          << "set adaptiveRdpThreshold to: "
                          << Global.adaptiveRdpThreshold << std::endl;
              } else if (keyValue.first == "meshBorderPortion") {
                Global.meshBorderPortion = std::stof(keyValue.second);
              } else if (keyValue.first == "meshOpacityEdge") {
                Global.meshOpacityEdge = std::stof(keyValue.second);
              } else if (keyValue.first == "meshOpacityCentre") {
                Global.meshOpacityCentre = std::stof(keyValue.second);
              } else if (keyValue.first == "meshShadowAlpha") {
                Global.meshShadowAlpha = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_hitcircle") {
                Global.skinScale.hitcircle = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_hitcircleoverlay") {
                Global.skinScale.hitcircleoverlay = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_approachcircle") {
                Global.skinScale.approachcircle = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_reverseArrow") {
                Global.skinScale.reverseArrow = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_sliderb") {
                Global.skinScale.sliderb = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_sliderfollow") {
                Global.skinScale.sliderfollow = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_sliderScorePoint") {
                Global.skinScale.sliderScorePoint = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_hit0") {
                Global.skinScale.hit0 = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_hit50") {
                Global.skinScale.hit50 = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_hit100") {
                Global.skinScale.hit100 = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_hit300") {
                Global.skinScale.hit300 = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_spinnerBottom") {
                Global.skinScale.spinnerBottom = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_spinnerTop") {
                Global.skinScale.spinnerTop = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_spinnerCircle") {
                Global.skinScale.spinnerCircle = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_spinnerMetre") {
                Global.skinScale.spinnerMetre = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_spinnerApproach") {
                Global.skinScale.spinnerApproach = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_spinnerBack") {
                Global.skinScale.spinnerBack = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_numbers") {
                Global.skinScale.numbers = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_cursor") {
                Global.skinScale.cursor = std::stof(keyValue.second);
              } else if (keyValue.first == "skinScale_spinnerMeterOffset") {
                Global.skinScale.spinnerMeterOffset = std::stof(keyValue.second);
              }
            } catch (const std::exception& e) {
                std::cout << "\e[1;38;5;52m[ERR] \e[38;5;52m"
                << "Failed parsing the settings.ini file: " << e.what() << " in " << subLine
                << std::endl;
            }
          }
          break;
        }
      }
    }
  }
  return;
}

bool saveSettings(const std::string &path) {
  std::string target = path.empty() ? (Global.GameBinaryPath + "/resources/settings.ini") : path;
  std::ofstream ofs(target);
  if (!ofs.is_open()) {
    std::cout << "\e[1;38;5;52m[ERR] \e[38;5;52m"
              << "Failed to open settings for write: " << target << std::endl;
    return false;
  }
  ofs << "[Settings]\n";
  ofs << "circleSector:" << Global.circleSector << "\n";
  ofs << "BackgroundR:" << (int)Global.Background.r << "\n";
  ofs << "BackgroundG:" << (int)Global.Background.g << "\n";
  ofs << "BackgroundB:" << (int)Global.Background.b << "\n";
  ofs << "BackgroundA:" << (int)Global.Background.a << "\n";
  ofs << "skinScale_skinNumberOverlap:" << Global.skinScale.skinNumberOverlap << "\n";
  ofs << "skinScale_spinnerMeterOffset:" << Global.skinScale.spinnerMeterOffset << "\n";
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
  ofs << "useTopScreen:" << (Global.useTopScreen ? 1 : 0) << "\n";
  ofs << "touchScreenTouchEnabled:" << (Global.touchScreenTouchEnabled ? 1 : 0) << "\n";
  ofs << "snakeIn:" << (Global.snakeIn ? 1 : 0) << "\n";
  ofs << "snakeOut:" << (Global.snakeOut ? 1 : 0) << "\n";
  ofs << "coloredSliders:" << (Global.coloredSliders ? 1 : 0) << "\n";
  ofs << "flatSliders:" << (Global.flatSliders ? 1 : 0) << "\n";
  ofs << "adaptiveRdpThreshold:" << Global.adaptiveRdpThreshold << "\n";
  ofs << "meshBorderPortion:" << Global.meshBorderPortion << "\n";
  ofs << "meshOpacityEdge:" << Global.meshOpacityEdge << "\n";
  ofs << "meshOpacityCentre:" << Global.meshOpacityCentre << "\n";
  ofs << "meshShadowAlpha:" << Global.meshShadowAlpha << "\n";
  ofs << "skinScale_hitcircle:" << Global.skinScale.hitcircle << "\n";
  ofs << "skinScale_hitcircleoverlay:" << Global.skinScale.hitcircleoverlay << "\n";
  ofs << "skinScale_approachcircle:" << Global.skinScale.approachcircle << "\n";
  ofs << "skinScale_reverseArrow:" << Global.skinScale.reverseArrow << "\n";
  ofs << "skinScale_sliderb:" << Global.skinScale.sliderb << "\n";
  ofs << "skinScale_sliderfollow:" << Global.skinScale.sliderfollow << "\n";
  ofs << "skinScale_sliderScorePoint:" << Global.skinScale.sliderScorePoint << "\n";
  ofs << "skinScale_hit0:" << Global.skinScale.hit0 << "\n";
  ofs << "skinScale_hit50:" << Global.skinScale.hit50 << "\n";
  ofs << "skinScale_hit100:" << Global.skinScale.hit100 << "\n";
  ofs << "skinScale_hit300:" << Global.skinScale.hit300 << "\n";
  ofs << "skinScale_spinnerBottom:" << Global.skinScale.spinnerBottom << "\n";
  ofs << "skinScale_spinnerTop:" << Global.skinScale.spinnerTop << "\n";
  ofs << "skinScale_spinnerCircle:" << Global.skinScale.spinnerCircle << "\n";
  ofs << "skinScale_spinnerMetre:" << Global.skinScale.spinnerMetre << "\n";
  ofs << "skinScale_spinnerApproach:" << Global.skinScale.spinnerApproach << "\n";
  ofs << "skinScale_spinnerBack:" << Global.skinScale.spinnerBack << "\n";
  ofs << "skinScale_numbers:" << Global.skinScale.numbers << "\n";
  ofs << "skinScale_cursor:" << Global.skinScale.cursor << "\n";
  std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m" << "Saved settings to " << target << std::endl;
  return true;
}
