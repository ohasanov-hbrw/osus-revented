#pragma once
#include "raylib.h"
#include <string>

// Parses a skin.ini file and returns its settings. Missing files or keys yield
// the osu! skin defaults.
struct INISettings {
    struct General {
        std::string name;
        std::string author;
        std::string version = "latest";
        int animationFramerate = -1;
        int sliderBallFrames = 0;
        bool allowSliderBallTint = false;
        bool comboBurstRandom = false;
        bool cursorCentre = true;
        bool cursorExpand = true;
        bool cursorRotate = true;
        bool cursorTrailRotate = true;
        bool hitCircleOverlayAboveNumber = true;
        bool layeredHitSounds = true;
        bool sliderBallFlip = true;
        bool spinnerFadePlayfield = false;
        bool spinnerFrequencyModulate = true;
        bool spinnerNoBlink = false;

        // Whether each key was actually present in the parsed file.
        bool hasAllowSliderBallTint = false;
        bool hasSliderBallFlip = false;
        bool hasSliderBallFrames = false;
    } general;

    struct Colours {
        Color combo1 = {255, 192, 0};
        Color combo2 = {0, 202, 0};
        Color combo3 = {18, 124, 255};
        Color combo4 = {242, 24, 57};

        Color combo5;
        Color combo6;
        Color combo7;
        Color combo8;
        Color inputOverlayText = {0, 0, 0};
        Color menuGlow = {0, 78, 155};
        Color sliderBall = {2, 170, 255};
        Color sliderBorder = {255, 255, 255};

        Color sliderTrackOverride;
        Color songSelectActiveText = {0, 0, 0};
        Color songSelectInactiveText = {255, 255, 255};
        Color spinnerBackground = {100, 100, 100};
        Color starBreakAdditive = {255, 182, 193};
    } colours;

    struct Fonts {
        std::string hitCirclePrefix = "default";
        int hitCircleOverlap = -2;
        std::string scorePrefix = "score";
        int scoreOverlap = 0;
        std::string comboPrefix = "score";
        int comboOverlap = 0;

        // Whether each key was actually present in the parsed file.
        bool hasHitCirclePrefix = false;
        bool hasHitCircleOverlap = false;
        bool hasScorePrefix = false;
        bool hasScoreOverlap = false;
        bool hasComboPrefix = false;
        bool hasComboOverlap = false;
    } fonts;
};

INISettings loadSkinIni(const std::string& path);
