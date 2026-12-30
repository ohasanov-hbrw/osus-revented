#include "state.hpp"
#include "fastrender.hpp"
#include "fs.hpp"
#include "gamemanager.hpp"
#include "globals.hpp"
#include "menuElements.hpp"
#include "raylib.h"
#include "rlgl.h"
#include "settingsParser.hpp"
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

StartMenu::StartMenu() {
  description = TextBox({320, 440}, {520, 40}, {240, 98, 161, 0},
                        "Click the circles!", WHITE, 50, 50);
  popup =
      Popup({320, 240}, {300, 120}, GRAY, "Test Popup", WHITE, 20, 1 << 0, -1);
  logo = ImageObject({320, 200}, {400, 400}, WHITE, 1, 0, &Global.OsusLogo);
}

void StartMenu::init() {
  // MutexLock(SWITCHING_STATE);
  Global.NeedForBackgroundClear = true;
  Global.LastFrameTime = getGlobalTimer();
  Global.FrameTime = 0.5;
  Global.useAuto = false;
  action = false;

  setlocale(LC_ALL, "en_US.utf8");
  popup.block = !Global.errors.empty();
  popup.update();
  animation = 0;
  // MutexUnlock(SWITCHING_STATE);
  initializationStage = STATE_INITIALIZED;
}

void StartMenu::update() {

  if (animation == 1) {
    double position = (getGlobalTimer() - animationStartTime) / animationMs;
    description.textcolor.a =
        (unsigned char)((int)clip(255 - (position * 255.0), 0, 255));
    if (getGlobalTimer() - animationStartTime > animationMs) {
      animation = -1;
      animationDone = true;
    }
    if (!animationDone)
      return;
    else {
      MutexLock(RENDER_BLOCK, UPDATETHREAD_ID);
      MutexLock(SWITCHING_STATE, UPDATETHREAD_ID);
      Global.CurrentState->unload();
      Global.CurrentState.reset(new MainMenu());
      ((MainMenu *)(Global.CurrentState.get()))->animation = 1;
      Global.CurrentState->init();
      MutexUnlock(SWITCHING_STATE, UPDATETHREAD_ID);
      MutexUnlock(RENDER_BLOCK, UPDATETHREAD_ID);
      return;
    }
  }

  // MutexLock(SWITCHING_STATE);
  // MutexLock(ACCESSING_OBJECTS);
  MutexLock(ACCESSING_OBJECTS, UPDATETHREAD_ID);
  Global.enableMouse = true;

  popup.update();

  if (popup.action) {
    if (popup.ans == 2) {
      Global.errors.pop();
    }
  }

  if (!popup.block) {
    bool hover =
        CheckCollisionPointCircle(Global.MousePosition, {320, 200}, 175);
    bool click = Global.MouseInFocus and Global.Key1P;

    if (hover and click) {
      focused = true;
      clicked = true;
      focusbreak = false;
    } else if (hover) {
      focused = true;
      clicked = false;
    } else {
      focused = false;
      clicked = false;
      focusbreak = true;
    }

    if (hover and !focusbreak and Global.Key1R)
      action = true;
    else
      action = false;
  }

  if (Global.errors.empty()) {
    popup.block = false;
  }

  MutexUnlock(ACCESSING_OBJECTS, UPDATETHREAD_ID);

  if (action) {
    animationStartTime = getGlobalTimer();
    animation = 1;
    animationDone = false;
    animationMs = 0; // 200
    return;
  }
}
void StartMenu::render() {
  if (initializationStage != STATE_INITIALIZED)
    return;
  // Global.mutex.lock();
  // MutexLock(SWITCHING_STATE);
  // MutexLock(ACCESSING_OBJECTS);
  MutexLock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
  // DrawTextureCenter(&Global.OsusLogo, 320, 200, 400.0 /
  // (float)Global.OsusLogo.width, WHITE);
  logo.render();
  description.render();
  popup.render();
  MutexUnlock(ACCESSING_OBJECTS, RENDERTHREAD_ID);
  // MutexUnlock(SWITCHING_STATE);
  // MutexUnlock(ACCESSING_OBJECTS);
  // test.render();
  // Global.mutex.unlock();
}
void StartMenu::unload() {
  initializationStage = STATE_UNINITIALIZED;
  // MutexLock(SWITCHING_STATE);
  // MutexUnlock(SWITCHING_STATE);
}
void StartMenu::textureOps() {
  // NEED FIXING>>> UNLOADING DOESNT STOP RENDEWRING
}
