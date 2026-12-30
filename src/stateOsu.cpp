#include "fastrender.hpp"
#include "fs.hpp"
#include "gamemanager.hpp"
#include "globals.hpp"
#include "menuElements.hpp"
#include "meshslider.hpp"
#include "raylib.h"
#include "rlgl.h"
#include "settingsParser.hpp"
#include "state.hpp"
#include "time_util.hpp"
#include "utils.hpp"
#include "zip.h"
#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstring>
#include <ctype.h>
#include <dirent.h>
#include <gamefile.hpp>
#include <iostream>
#include <memory>
#include <ostream>

#include "menu_shapes/shapes.hpp"

#include "cachebuilder/metadataParser.hpp" // for namesOfSets



OsuGame::OsuGame() {
  // volume = TestSlider({510, 460}, {240, 20}, BLACK, PURPLE, WHITE, WHITE); // old
}

void OsuGame::init() {
  // MutexLock(SWITCHING_STATE);
  Global.NeedForBackgroundClear = true;
  Global.useAuto = false;
  initializationStage = STATE_UNINITIALIZED;
  Global.LastFrameTime = getGlobalTimer();
  // std::cout << Global.selectedPath << std::endl;

  Global.GameTextures = TEXTUREOPS_UNLOADED; // 0???
  Global.numberLines = 0;
  Global.parsedLines = 0;
  Global.loadingState = LOADINGSTATE_DEFAULT;
  initializationStage = STATE_LOADING_GAME;
  initStartTime = getTimer();
  // Global.mutex.unlock();
  // LightLock_Unlock(&Global.lightlock);
  // MutexUnlock(SWITCHING_STATE);
  // While loading the game chaos can happen, no problem

  // MutexUnlock(SWITCHING_STATE);
  MutexUnlock(SWITCHING_STATE, UPDATETHREAD_ID);
  MutexUnlock(RENDER_BLOCK, UPDATETHREAD_ID);
  //parseSettings(); YOOOOO
  Global.doingTimeConsumingOp = true;
  Global.osuGameManager->loadGame(Global.selectedPath);
  // MutexLock(ACCESSING_OBJECTS);
  // MutexUnlock(ACCESSING_OBJECTS);
  // MutexLock(SWITCHING_STATE);
  // MutexLock(SWITCHING_STATE);
  Global.osuGameManager->timingSettingsForHitObject.clear();
  // Global.mutex.lock();
  // LightLock_Lock(&Global.lightlock);
  Global.startTime = -5000.0f;
  Global.errorSum = 0;
  Global.errorLast = 0;
  Global.errorDiv = 0;

  // volume.location = Global.volume * 100.0f; // old
  float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
  masterVolume.baseColor = {64, 48, 64, 192};
  masterVolume.sliderColor = {0xAA, 0x00, 0xAA, 192};
  hitsoundVolume.baseColor = {64, 48, 64, 192};
  hitsoundVolume.sliderColor = {0xAA, 0x00, 0xAA, 192};
  musicVolume.baseColor = {64, 48, 64, 192};
  musicVolume.sliderColor = {0xAA, 0x00, 0xAA, 192};
  masterVolume.radius = 67; masterVolume.positions = {{leftMostX + masterVolume.radius + 10, 240}};
  hitsoundVolume.radius = 45; hitsoundVolume.positions = {{leftMostX + hitsoundVolume.radius + 10, 100}};
  musicVolume.radius = 45; musicVolume.positions = {{leftMostX + musicVolume.radius + 10, 380}};
  masterVolume.init(); hitsoundVolume.init(); musicVolume.init();
  masterVolume.sliderValue = (float)Global.masterVolume;
  hitsoundVolume.sliderValue = (float)Global.hitVolume;
  musicVolume.sliderValue = (float)Global.volume;
  masterVolume.internalBox.SetBox({masterVolume.positions[0].x - masterVolume.radius, masterVolume.positions[0].y - masterVolume.radius, masterVolume.radius*2, masterVolume.radius*2});
  hitsoundVolume.internalBox.SetBox({hitsoundVolume.positions[0].x - hitsoundVolume.radius, hitsoundVolume.positions[0].y - hitsoundVolume.radius, hitsoundVolume.radius*2, hitsoundVolume.radius*2});
  musicVolume.internalBox.SetBox({musicVolume.positions[0].x - musicVolume.radius, musicVolume.positions[0].y - musicVolume.radius, musicVolume.radius*2, musicVolume.radius*2});
  masterVolume.internalBox.SetText("Master");
  hitsoundVolume.internalBox.SetText("Hit");
  musicVolume.internalBox.SetText("Music");
  masterVolume.internalBox.SetFontSize(MenuFontSize(20));
  hitsoundVolume.internalBox.SetFontSize(MenuFontSize(20));
  musicVolume.internalBox.SetFontSize(MenuFontSize(20));
  Global.doingTimeConsumingOp = false;
  MutexLock(RENDER_BLOCK, UPDATETHREAD_ID);
  MutexLock(SWITCHING_STATE, UPDATETHREAD_ID);
  // MutexLock(SWITCHING_STATE);
}
void OsuGame::update() {

  if (IsKeyDown(Global.AUDIO_SETUP_KEY)) {
    masterVolume.renderObject = true;
    hitsoundVolume.renderObject = true;
    musicVolume.renderObject = true;
  } else {
    masterVolume.renderObject = false;
    hitsoundVolume.renderObject = false;
    musicVolume.renderObject = false;
  }
  masterVolume.sliderValue = (float)Global.masterVolume;
  hitsoundVolume.sliderValue = (float)Global.hitVolume;
  musicVolume.sliderValue = (float)Global.volume;
  masterVolume.update();
  hitsoundVolume.update();
  musicVolume.update();
  if (masterVolume.renderObject) {
    bool changed = !AreSame((float)Global.masterVolume, masterVolume.sliderValue) ||
                   !AreSame((float)Global.hitVolume, hitsoundVolume.sliderValue) ||
                   !AreSame((float)Global.volume, musicVolume.sliderValue);
    Global.masterVolume = masterVolume.sliderValue;
    Global.hitVolume = hitsoundVolume.sliderValue;
    Global.volume = musicVolume.sliderValue;
    if (changed) Global.volumeChanged = true;
  }

  if (initializationStage == STATE_INITIALIZED) {
    // Global.enableMouse = false;

    // MutexLock(SWITCHING_STATE);

    if (IsKeyPressed(Global.GO_BACK_KEY) ||
        !(!WindowShouldClose() and _os_should_program_run())) {
      Global.CurrentState->initializationStage = STATE_FORCED_EXIT;
    }
    MutexLock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
    if(Global.ScaleUpdated){
      float leftMostX = 0 - Global.ZeroPoint.x / Global.Scale;
    masterVolume.positions[0] = {leftMostX + masterVolume.radius + 10, 240};
    masterVolume.internalBox.SetBox(
        {masterVolume.positions[0].x - masterVolume.radius,
         masterVolume.positions[0].y - masterVolume.radius,
         masterVolume.radius * 2, masterVolume.radius * 2});
    hitsoundVolume.positions[0] = {leftMostX + hitsoundVolume.radius + 10, 100};
    hitsoundVolume.internalBox.SetBox(
        {hitsoundVolume.positions[0].x - hitsoundVolume.radius,
         hitsoundVolume.positions[0].y - hitsoundVolume.radius,
         hitsoundVolume.radius * 2, hitsoundVolume.radius * 2});
    musicVolume.positions[0] = {leftMostX + musicVolume.radius + 10, 380};
    musicVolume.internalBox.SetBox(
        {musicVolume.positions[0].x - musicVolume.radius,
         musicVolume.positions[0].y - musicVolume.radius,
         musicVolume.radius * 2, musicVolume.radius * 2});
    }
    Global.osuGameManager->run();
    MutexUnlock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  } else {
    if (initializationStage == STATE_UNINITIALIZED or
        Global.GameTextures == TEXTUREOPS_LOADED) {
      initializationStage = STATE_COUNTDOWN;
    }
    if (initializationStage == STATE_COUNTDOWN and
        getTimer() - initStartTime > 0.0f) {
      std::cout << "\e[1;38;5;236m[INFO] \e[38;5;40m" << "init done in "
                << getTimer() - initStartTime << " msecs\n";
      initializationStage = STATE_INITIALIZED;
    }
  }
}
void OsuGame::render() {

  if (initializationStage == STATE_INITIALIZED) {
    // Global.enableMouse = false;
    MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
    Global.osuGameManager->render();
    // Global.mutex.lock();
    if (IsMusicStreamPlaying(&Global.osuGameManager->backgroundMusic)) {
      if(Global.settings.showTimePlayed)
      DrawTextEx(
          &Global.DefaultFont,
          TextFormat("Playing: %.3f/%.3f", (Global.currentOsuTime / 1000.0),
                     GetMusicTimeLength(&Global.osuGameManager->backgroundMusic)),
          {static_cast<float>((int)Scale(5)),
           static_cast<float>((int)Scale(25))},
          Scale(20.05), Scale(2), WHITE);
      // DrawTextEx(Global.DefaultFont, TextFormat("Timer: %.3f ms",
      // getTimer()), {ScaleCordX(5), ScaleCordY(55)}, Scale(10) , Scale(1),
      // WHITE); DrawTextEx(Global.DefaultFont, TextFormat("Last Error: %.3f
      // ms", Global.errorLast/1000.0f), {ScaleCordX(5), ScaleCordY(65)},
      // Scale(10) , Scale(1), WHITE);
    } else {
      if(Global.settings.showTimePlayed)
      DrawTextEx(
          &Global.DefaultFont,
          Global.startTime < 0 ? TextFormat("Starting in: %.3f",
                     -Global.startTime / 1000.0) : TextFormat("Paused: %.3f/%.3f",
                     GetMusicTimePlayed(&Global.osuGameManager->backgroundMusic) *
                         1000000.0f,
                     GetMusicTimeLength(&Global.osuGameManager->backgroundMusic)),
          {static_cast<float>((int)Scale(5)),
           static_cast<float>((int)Scale(25))},
          Scale(20.05), Scale(2), WHITE);
      if (Global.errorDiv != 0)
        DrawTextEx(&Global.DefaultFont,
                   TextFormat("Error Avg: %ld ms",
                              (Global.errorSum / Global.errorDiv) / 1000),
                   {static_cast<float>((int)Scale(5)),
                    static_cast<float>((int)Scale(40))},
                   Scale(20.05), Scale(2), WHITE);
    }
    if (GetMusicTimeLength(&Global.osuGameManager->backgroundMusic) != 0) {
      DrawLineEx(
          {0, GetScreenHeight() - Scale(2)},
          {static_cast<float>(
               GetScreenWidth() *
               ((Global.currentOsuTime / 1000.0) /
                GetMusicTimeLength(&Global.osuGameManager->backgroundMusic))),
           GetScreenHeight() - Scale(2)},
          Scale(3), Fade(WHITE, 0.8));
    }
    MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);

    // Global.mutex.unlock();
  } else if (initializationStage == STATE_COUNTDOWN) {
    std::string message;
    if (getTimer() - initStartTime < 2000.0f)
      message = "Loaded OsuGame!";
    else if (getTimer() - initStartTime < 2500.0f)
      message = "3...";
    else if (getTimer() - initStartTime < 3000.0f)
      message = "2...";
    else if (getTimer() - initStartTime < 3500.0f)
      message = "1...";
    else if (getTimer() - initStartTime < 4000.0f)
      message = "GO!";
    DrawRectangle(ScaleCordX(580), ScaleCordY(450), Scale(20), Scale(20),
                  (Color){0, (unsigned char)(255 * (int)Global.Key1P),
                          (unsigned char)(255 * (int)Global.Key1D), 100});
    DrawRectangle(ScaleCordX(610), ScaleCordY(450), Scale(20), Scale(20),
                  (Color){0, (unsigned char)(255 * (int)Global.Key2P),
                          (unsigned char)(255 * (int)Global.Key2D), 100});
    // Global.mutex.lock();
    DrawTextEx(
        &Global.DefaultFont, message.c_str(),
        {static_cast<float>((int)ScaleCordX(320 - message.size() * 7.5f)),
         static_cast<float>((int)ScaleCordY(220))},
        Scale(20.05), Scale(2), WHITE);
    // Global.mutex.unlock();
  } else if (initializationStage == STATE_LOADING_GAME) {
    // Global.mutex.lock();
    std::string message;
    message = "Loading OsuGame...";

    if (Global.loadingState == LOADINGSTATE_PRECALC_HITOBJECT) {
      // std::cout << "Precalculating HitObjects" << std::endl;
      message = "Precalculating HitObjects";
    } else if (Global.loadingState == LOADINGSTATE_LOADING_BACKGROUND_MUSIC) {
      // std::cout << "Loading Background Music" << std::endl;
      message = "Loading Background Music";
    } else if (Global.loadingState == LOADINGSTATE_LOADING_COMBOBREAK) {
      // std::cout << "Loading ComboBreak Sound" << std::endl;
      message = "Loading ComboBreak Sound";
    } else if (Global.loadingState == LOADINGSTATE_LISTING_HITSOUNDS) {
      // std::cout << "Loading Hit Sounds" << std::endl;
      message = "Loading Hitsounds";
    } else if (Global.loadingState == LOADINGSTATE_PARSING_LINES) {
      message = "Parsing line " + std::to_string(Global.parsedLines) + " of " +
                std::to_string(Global.numberLines);
    } else if (Global.loadingState == LOADINGSTATE_LOADING_SOUNDS) {
      message = "Parsing Sounds";
    } else if (Global.loadingState == LOADINGSTATE_LOADING_TEXTURES) {
      message = "Loading Textures";
    }
    DrawTextEx(
        &Global.DefaultFont, message.c_str(),
        {static_cast<float>((int)ScaleCordX(320 - message.size() * 7.5f)),
         static_cast<float>((int)ScaleCordY(220))},
        Scale(20.05), Scale(2), WHITE);
    // Global.mutex.unlock();
  }
  if (IsKeyDown(Global.AUDIO_SETUP_KEY)) {
    masterVolume.render();
    musicVolume.render();
    hitsoundVolume.render();
  }
}
void OsuGame::unload() {
  // MutexLock(SWITCHING_STATE);
  // MutexLock(ACCESSING_OBJECTS);
  Global.doingTimeConsumingOp = true;
  initializationStage = STATE_UNINITIALIZED;
  Global.osuGameManager->unloadGame();
  Global.doingTimeConsumingOp = false;
  Global.NeedForBackgroundClear = true;
  // MutexUnlock(ACCESSING_OBJECTS);
  // MutexUnlock(SWITCHING_STATE);
}
void OsuGame::textureOps() {
  if(initializationStage == STATE_UNINITIALIZED)
    Global.skipRendering = true;

  // std::cout << "Trying to acquire Lock for accessing objects\n";

  // std::cout << "Got Permission!\n";

  if (Global.sliderTexNeedDeleting) {
    MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
    Global.osuGameManager->unloadSliderTextures();
    MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
  }

  if (Global.GameTextures == TEXTUREOPS_START_LOADING || Global.GameTextures == TEXTUREOPS_LOADING_IN_PROGRESS) {
    MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
    Global.osuGameManager->loadGameTextures();
    if(Global.meshSliders)
      MeshSliderInit();
    MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
  }

  if (Global.GameTextures == TEXTUREOPS_START_UNLOADING) {
    Global.skipRendering = true;
    std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m"
              << "trying to get lock for object access for game texture unload"
              << std::endl;
    MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
    std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m"
              << "got lock for object access for game texture unload"
              << std::endl;
    Global.osuGameManager->unloadGameTextures();
    if(Global.meshSliders) 
      MeshSliderFreeResources();
    MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
    std::cout << "\e[1;38;5;236m[INFO] \e[38;5;236m"
              << "unloaded textures and unlocked access lock" << std::endl;
  }
}