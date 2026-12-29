#include "iniparser.hpp"
#include "fs.hpp"
#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct INIValue {
    std::string ls;
    std::string rs;
};

std::string trim(std::string_view s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
        start++;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
        end--;
    return std::string(s.substr(start, end - start));
}

std::string stripComment(std::string_view line) {
    for (size_t i = 0; i < line.size(); i++) {
        if (line[i] == '/' && i + 1 < line.size() && line[i + 1] == '/')
            return std::string(line.substr(0, i));
        if (line[i] == ';')
            return std::string(line.substr(0, i));
    }
    return std::string(line);
}

bool parse_INIValue(std::string line, INIValue &out) {
    line = trim(line);
    size_t pos = line.find_first_of(":=");
    if (pos == std::string::npos)
        return false;
    out.ls = trim(std::string_view(line).substr(0, pos));
    out.rs = trim(std::string_view(line).substr(pos + 1));
    return !out.ls.empty();
}

Color parse_color(std::string rs) {
    std::replace(rs.begin(), rs.end(), ',', ' ');
    Color color{0, 0, 0, 255};
    std::stringstream iss(rs);
    int r = 0, g = 0, b = 0;
    if (iss >> r >> g >> b) {
        color.r = static_cast<unsigned char>(r);
        color.g = static_cast<unsigned char>(g);
        color.b = static_cast<unsigned char>(b);
    }
    return color;
}

INISettings set_settings(const std::map<std::string, std::vector<INIValue>> &ini) {
    INISettings settings;

    for (auto const &[header, values] : ini) {
        if (header == "General") {
            INISettings::General general;
            for (auto const &[ls, rs] : values) {
                try {
                    if (ls == "Name") general.name = rs;
                    else if (ls == "Author") general.author = rs;
                    else if (ls == "Version") general.version = rs;
                    else if (ls == "AnimationFramerate") general.animationFramerate = std::stoi(rs);
                    else if (ls == "SliderBallFrames") { general.sliderBallFrames = std::stoi(rs); general.hasSliderBallFrames = true; }
                    else if (ls == "AllowSliderBallTint") { general.allowSliderBallTint = std::stoi(rs); general.hasAllowSliderBallTint = true; }
                    else if (ls == "ComboBurstRandom") general.comboBurstRandom = std::stoi(rs);
                    else if (ls == "CursorCentre") general.cursorCentre = std::stoi(rs);
                    else if (ls == "CursorExpand") general.cursorExpand = std::stoi(rs);
                    else if (ls == "CursorRotate") general.cursorRotate = std::stoi(rs);
                    else if (ls == "CursorTrailRotate") general.cursorTrailRotate = std::stoi(rs);
                    else if (ls == "HitCircleOverlayAboveNumber") general.hitCircleOverlayAboveNumber = std::stoi(rs);
                    else if (ls == "LayeredHitSounds") general.layeredHitSounds = std::stoi(rs);
                    else if (ls == "SliderBallFlip") { general.sliderBallFlip = std::stoi(rs); general.hasSliderBallFlip = true; }
                    else if (ls == "SpinnerFadePlayfield") general.spinnerFadePlayfield = std::stoi(rs);
                    else if (ls == "SpinnerFrequencyModulate") general.spinnerFrequencyModulate = std::stoi(rs);
                    else if (ls == "SpinnerNoBlink") general.spinnerNoBlink = std::stoi(rs);
                } catch (const std::exception &) {
                }
            }
            settings.general = general;
        } else if (header == "Colours") {
            INISettings::Colours colours;
            for (auto const &[ls, rs] : values) {
                if (ls == "Combo1") colours.combo1 = parse_color(rs);
                else if (ls == "Combo2") colours.combo2 = parse_color(rs);
                else if (ls == "Combo3") colours.combo3 = parse_color(rs);
                else if (ls == "Combo4") colours.combo4 = parse_color(rs);
                else if (ls == "Combo5") colours.combo5 = parse_color(rs);
                else if (ls == "Combo6") colours.combo6 = parse_color(rs);
                else if (ls == "Combo7") colours.combo7 = parse_color(rs);
                else if (ls == "Combo8") colours.combo8 = parse_color(rs);
                else if (ls == "InputOverlayText") colours.inputOverlayText = parse_color(rs);
                else if (ls == "MenuGlow") colours.menuGlow = parse_color(rs);
                else if (ls == "SliderBall") colours.sliderBall = parse_color(rs);
                else if (ls == "SliderBorder") colours.sliderBorder = parse_color(rs);
                else if (ls == "SliderTrackOverride") colours.sliderTrackOverride = parse_color(rs);
                else if (ls == "SongSelectActiveText") colours.songSelectActiveText = parse_color(rs);
                else if (ls == "SongSelectInactiveText") colours.songSelectInactiveText = parse_color(rs);
                else if (ls == "SpinnerBackground") colours.spinnerBackground = parse_color(rs);
                else if (ls == "StarBreakAdditive") colours.starBreakAdditive = parse_color(rs);
            }
            settings.colours = colours;
        } else if (header == "Fonts") {
            INISettings::Fonts fonts;
            for (auto const &[ls, rs] : values) {
                try {
                    if (ls == "HitCirclePrefix") { fonts.hitCirclePrefix = rs; fonts.hasHitCirclePrefix = true; }
                    else if (ls == "HitCircleOverlap") { fonts.hitCircleOverlap = std::stoi(rs); fonts.hasHitCircleOverlap = true; }
                    else if (ls == "ScorePrefix") { fonts.scorePrefix = rs; fonts.hasScorePrefix = true; }
                    else if (ls == "ScoreOverlap") { fonts.scoreOverlap = std::stoi(rs); fonts.hasScoreOverlap = true; }
                    else if (ls == "ComboPrefix") { fonts.comboPrefix = rs; fonts.hasComboPrefix = true; }
                    else if (ls == "ComboOverlap") { fonts.comboOverlap = std::stoi(rs); fonts.hasComboOverlap = true; }
                } catch (const std::exception &) {
                }
            }
            settings.fonts = fonts;
        }
    }

    return settings;
}

} // namespace

INISettings loadSkinIni(const std::string &path) {
    INISettings defaults;
    std::string content = readFileToString(path);
    if (content.empty())
        return defaults;

    std::istringstream iss(content);
    std::map<std::string, std::vector<INIValue>> ini;
    std::string currentHeader;
    std::string line;

    while (std::getline(iss, line)) {
        line = stripComment(line);
        line = trim(line);
        if (line.empty())
            continue;
        if (line.front() == '[' && line.back() == ']') {
            currentHeader = trim(std::string_view(line).substr(1, line.size() - 2));
            continue;
        }
        if (currentHeader.empty())
            continue;
        INIValue val;
        if (parse_INIValue(line, val))
            ini[currentHeader].push_back(val);
    }

    return set_settings(ini);
}


// gg melih, bunun da isini senden aldik bir sekilde...
// kac yil oldu seni goreli bu codebasede wth