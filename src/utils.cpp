#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctype.h>
#include <gamemanager.hpp>
#include <globals.hpp>
#include <iostream>
#include <parser.hpp>
#include <utils.hpp>
#include <vector>

#include "rlgl.h"

// Multithreading mutex initializations
void InitilizeLocks() {
  for (int i = 0; i < 32; i++)
    for (int j = 0; j < 32; j++)
      __mutex_threads_locks[i][j] = false;
  _multithread_mutex_init(&stateLock);
  _multithread_mutex_init(&accessLock);
  _multithread_mutex_init(&osuGameLock);
  _multithread_mutex_init(&wholeRenderLock);
  _multithread_mutex_init(&audioEngineLock);
  return;
}

// Lock spesific mutexes
void MutexLock(int i, int j) {
  if (i > 31)
    i = 31;
  if (i < 0)
    i = 0;
  if (__mutex_threads_locks[i][j]) {
    std::cout << "\e[38;5;196m[CRIT] " << "Thread ";
    switch(j){
      case UPDATETHREAD_ID:
        std::cout << "UPDATE_THREAD";
        break;
      case MUSICTHREAD_ID:
        std::cout << "MUSIC_THREAD";
        break;
      case RENDERTHREAD_ID:
        std::cout << "RENDER_THREAD";
        break;
      default:
        std::cout << j;
    }
    std::cout << " tried to relock ";

    switch(i){
      case RENDER_BLOCK:
        std::cout << "RENDER_BLOCK" << std::endl;
        break;
      case ACCESSING_OBJECTS:
        std::cout << "ACCESSING_OBJECTS" << std::endl;
        break;
      case SWITCHING_STATE:
        std::cout << "SWITCHING_STATE" << std::endl;
        break;
      case LOADER_BLOCK:
        std::cout << "LOADER_BLOCK" << std::endl;
        break;
      case OSU_UPDATE:
        std::cout << "OSU_UPDATE" << std::endl;
        break;
      case MUSIC_BLOCK:
        std::cout << "MUSIC_BLOCK" << std::endl;
        break;

      default:
        std::cout << i << std::endl;
    }
    

    
    return;
  }
  __mutex_threads_locks[i][j] = true;
  switch (i) {
  case SWITCHING_STATE:
    _multithread_mutex_lock(&stateLock);
    break;
  case ACCESSING_OBJECTS:
    _multithread_mutex_lock(&accessLock);
    break;
  case OSU_UPDATE:
    _multithread_mutex_lock(&osuGameLock);
    break;
  case RENDER_BLOCK:
    _multithread_mutex_lock(&wholeRenderLock);
    break;
  case MUSIC_BLOCK:
    //_multithread_mutex_lock(&audioEngineLock);
    break;
  case LOADER_BLOCK:
    _multithread_mutex_lock(&backgroundLoaderLock);
    break;
  default:
    // code block
    break;
  }
}

// Unlock Spesific mutexes
void MutexUnlock(int i, int j) {
  if (i > 31)
    i = 31;
  if (i < 0)
    i = 0;
  if (!__mutex_threads_locks[i][j]) {
    std::cout << "\e[38;5;196m[CRIT] " << "Thread ";
    switch(j){
      case UPDATETHREAD_ID:
        std::cout << "UPDATE_THREAD";
        break;
      case MUSICTHREAD_ID:
        std::cout << "MUSIC_THREAD";
        break;
      case RENDERTHREAD_ID:
        std::cout << "RENDER_THREAD";
        break;
      default:
        std::cout << j;
    }
    std::cout << " tried to reunlock ";

    switch(i){
      case RENDER_BLOCK:
        std::cout << "RENDER_BLOCK" << std::endl;
        break;
      case ACCESSING_OBJECTS:
        std::cout << "ACCESSING_OBJECTS" << std::endl;
        break;
      case SWITCHING_STATE:
        std::cout << "SWITCHING_STATE" << std::endl;
        break;
      case LOADER_BLOCK:
        std::cout << "LOADER_BLOCK" << std::endl;
        break;
      case OSU_UPDATE:
        std::cout << "OSU_UPDATE" << std::endl;
        break;
      case MUSIC_BLOCK:
        std::cout << "MUSIC_BLOCK" << std::endl;
        break;

      default:
        std::cout << i << std::endl;
    }
    return;
  }
  __mutex_threads_locks[i][j] = false;
  switch (i) {
  case SWITCHING_STATE:
    _multithread_mutex_unlock(&stateLock);
    break;
  case ACCESSING_OBJECTS:
    _multithread_mutex_unlock(&accessLock);
    break;
  case OSU_UPDATE:
    _multithread_mutex_unlock(&osuGameLock);
    break;
  case RENDER_BLOCK:
    _multithread_mutex_unlock(&wholeRenderLock);
    break;
  case MUSIC_BLOCK:
    //_multithread_mutex_unlock(&audioEngineLock);
    break;
  case LOADER_BLOCK:
    _multithread_mutex_unlock(&backgroundLoaderLock);
    break;
  default:
    // code block
    break;
  }
}

// Get input up down movement
void updateUpDown() {
  // Get the current state of the mouse wheel
  Global.Wheel = GetMouseWheelMove();
  if (IsKeyPressed(Global.DOWN_KEY)) {
    // If the down key is pressed, start a timer so that we can simulate a fast
    // mouse wheel movement
    Global.Wheel = -1;
    Global.FrameTimeCounterWheel = -170;
  }
  if (IsKeyPressed(Global.UP_KEY)) {
    // The same deal as above but for the up key
    Global.Wheel = 1;
    Global.FrameTimeCounterWheel = -170;
  }
  Global.FrameTimeCounterWheel += Global.FrameTime;
  while (Global.FrameTimeCounterWheel > 50.0f) {
    // If the keys are still down, trigger a wheel movement every 50
    // milliseconds
    Global.FrameTimeCounterWheel -= 50.0f;
    if (IsKeyDown(Global.UP_KEY))
      Global.Wheel = 1;
    if (IsKeyDown(Global.DOWN_KEY))
      Global.Wheel = -1;
  }
}

// Calculate global scaling
void GetScale() {
  // Get the scale and also get the current offset for the zero point of the
  // game area
  Global.ScaleUpdated = false;
#ifndef THREEDS_BUILD
  if (Global.lastWindowHeight != GetScreenHeight()) {
    Global.ScaleUpdated = true;
    Global.lastWindowHeight = GetScreenHeight();
  }
  if (Global.lastWindowWidth != GetScreenWidth()) {
    Global.ScaleUpdated = true;
    Global.lastWindowWidth = GetScreenWidth();
  }
#endif
  Global.Scale =
      std::min(GetScreenWidth() / 640.0f, GetScreenHeight() / 480.0f);
  Global.ZeroPoint = {GetScreenWidth() / 2.0f - (Global.Scale * 320.0f),
                      GetScreenHeight() / 2.0f - (Global.Scale * 240.0f)};
}

// Mouse position on the main 640*480 grid
void GetMouse() {
  // Get the mouse position and also check if it is in the game area
  Global.MouseInFocus = CheckCollisionPointRec(
      GetMousePosition(),
      (Rectangle){0, 0, static_cast<float>(GetScreenWidth()),
                  static_cast<float>(GetScreenHeight())});
  if (!Global.MouseInFocus) {
    Global.MousePosition = {0, 0};
  } else {
    if (Global.useAuto)
      Global.MousePosition = Global.AutoMousePosition;
    else
      Global.MousePosition =
          (Vector2){(GetMouseX() - Global.ZeroPoint.x) / Global.Scale,
                    (GetMouseY() - Global.ZeroPoint.y) / Global.Scale};
  }
}

// Scan inputs
void GetKeys() {
  // Get all of the keys an store this data into some variables
  if (IsKeyPressed(Global.P1_KEY) or
      (Global.enableMouse and IsMouseButtonPressed(SDL_BUTTON_LEFT)))
    Global.Key1P = true;
  else
    Global.Key1P = false;
  if (IsKeyPressed(Global.P2_KEY) or
      (Global.enableMouse and IsMouseButtonPressed(SDL_BUTTON_RIGHT)))
    Global.Key2P = true;
  else
    Global.Key2P = false;
  if (IsKeyDown(Global.P1_KEY) or
      (Global.enableMouse and IsMouseButtonDown(SDL_BUTTON_LEFT)))
    Global.Key1D = true;
  else
    Global.Key1D = false;
  if (IsKeyDown(Global.P2_KEY) or
      (Global.enableMouse and IsMouseButtonDown(SDL_BUTTON_RIGHT)))
    Global.Key2D = true;
  else
    Global.Key2D = false;
  if (IsKeyReleased(Global.P1_KEY) or
      (Global.enableMouse and IsMouseButtonReleased(SDL_BUTTON_LEFT)))
    Global.Key1R = true;
  else
    Global.Key1R = false;
  if (IsKeyReleased(Global.P2_KEY) or
      (Global.enableMouse and IsMouseButtonReleased(SDL_BUTTON_RIGHT)))
    Global.Key2R = true;
  else
    Global.Key2R = false;
}

// Scale based on global scale
float Scale(float a) {
  // Basic scaling function
  return a * Global.Scale;
}

// Scale and move the rectangle mainly for rendering
Rectangle ScaleRect(Rectangle a) {
  // Scale the size and also move the rectangle depending on the offset
  return {a.x * Global.Scale + Global.ZeroPoint.x,
          a.y * Global.Scale + Global.ZeroPoint.y, a.width * Global.Scale,
          a.height * Global.Scale};
}

// Scale and move coordinates mainly for rendering
Vector2 ScaleCords(Vector2 a) {
  // Scale so that the coordinates are correct for our window size and also move
  // them based on the offset
  return {a.x * Global.Scale + Global.ZeroPoint.x,
          a.y * Global.Scale + Global.ZeroPoint.y};
}

// Seperate functions for ScaleCords
float ScaleCordX(float a) {
  // Do the same thing as the ScaleCords function but only for the x axis
  return a * Global.Scale + Global.ZeroPoint.x;
}

// Seperate functions for ScaleCords
float ScaleCordY(float a) {
  // Do the same thing as the ScaleCords function but only for the y axis
  return a * Global.Scale + Global.ZeroPoint.y;
}

// Rendering help to get center of rectangle
Vector2 GetCenter(Rectangle a) {
  // Get the center of a rectangle
  return {a.x + a.width / 2, a.y + a.height / 2};
}

// Convert center of rectangle to top left as expected by raylib
Vector2 GetRaylibOrigin(Rectangle a) {
  // Move the coordinates so that the center of the rectangle is where we want
  // it to be for the rendering process
  return {a.x - a.width / 2, a.y - a.height / 2};
}

// Convert center of rectangle to top left as expected by raylib, give a full
// rectangle
Rectangle GetRaylibOriginR(Rectangle a) {
  // Do the same thing as the RaylibOrigin function but this time just take the
  // whole rectangle
  return {a.x - a.width / 2, a.y - a.height / 2, a.width, a.height};
}

// Clamp numbers within limits
float clip(float n, float lower, float upper) {
  n = (n > lower) * n + !(n > lower) * lower;
  return (n < upper) * n + !(n < upper) * upper;
}

// Get a zwischenpunkt between two points
Vector2 lerp(Vector2 a, Vector2 b, float t) {
  // Thank you geeksforgeeks
  return {.x = (1 - t) * a.x + t * b.x, .y = (1 - t) * a.y + t * b.y};
}

// Number to Vector2
Vector2 vectorize(float i) {
  // Really dumb but raylib needs it
  return Vector2{i, i};
}

// Calculate distance between two points
float distance(Vector2 &p0, Vector2 &p1) {
  // Its a bit heavy of a process but we dont do this frequently anyway
  return std::sqrt(std::pow(std::abs(p0.x - p1.x), 2) +
                   std::pow(std::abs(p0.y - p1.y), 2));
}

// Search for an object in a float vector
int Search(std::vector<float> *arr, float x, int l, int r) {
  // Basic binary search implementation
  if (r >= l) {
    int mid = (l + r) / 2;
    if ((*arr)[mid] == x || l == r)
      return mid;
    if ((*arr)[mid] > x)
      return Search(arr, x, l, mid - 1);
    else
      return Search(arr, x, mid + 1, r);
  } else
    return l;
}

// Automatically scale and offset a Slider texture based on its size
void DrawTextureSlider(Texture2D *tex, float x, float y, Color color, float s) {
  // Same thing as the DrawTextureCenter() function above
  DrawTextureEx(tex,
                ScaleCords({x - s / 2.0f - 4.0f * Global.sliderTexSize,
                            y - s / 2.0f - 4.0f * Global.sliderTexSize}),
                0, Scale(1.0f / Global.sliderTexSize), color);
}

// Get a single digit from a number
int nthDigit(int v, int n) {
  // Find the nth digit of a number... Dumb but this is probably one of the best
  // ways :D
  while (n > 0) {
    v /= 10;
    n--;
  }
  return "0123456789"[v % 10] - '0'; // hehe.
}

static Texture2D *resolveDigitTexture(Texture2D *nums, GameManager *gm, int digit) {
  if (nums != nullptr && nums[digit].id != 0)
    return &nums[digit];
  if (gm->numbers[digit].id != 0)
    return &gm->numbers[digit];
  if (gm->hitCircleNumbers[digit].id != 0)
    return &gm->hitCircleNumbers[digit];
  if (gm->scoreNumbers[digit].id != 0)
    return &gm->scoreNumbers[digit];
  return nullptr;
}

// osu!'s overlap is in SD skin pixels: positive overlap pulls digits closer,
// negative adds a gap. Step between digit centres is (digitWidth - overlap) * s.
static float digitStep(Texture2D *nums, GameManager *gm, float s, float overlap,
                       int digit) {
  Texture2D *tex = resolveDigitTexture(nums, gm, digit);
  float width = (tex != nullptr && tex->width > 0) ? (float)tex->width : 500.0f; // punish the user if skin bad.
  return (width - overlap) * s;
}

// Draw a number with the font of the osu skin
void DrawCNumbersCenter(int n, float x, float y, float s, Color color,
                        Texture2D *nums, float overlap) {
  GameManager *gm = GameManager::getInstance();
  if (gm == nullptr)
    return;
  if (nums == nullptr)
    nums = gm->numbers;
  int digits = 1;
  if (n <= 0) {
    n = 0;
  } else {
    digits = (int)std::log10((double)n) + 1;
  }
  float step = digitStep(nums, gm, s, overlap, 8);
  float startX = x - (digits - 1) * 0.5f * step;
  for (int k = 0; k < digits; k++) {
    Texture2D *tex = resolveDigitTexture(nums, gm, nthDigit(n, digits - k - 1));
    if (tex == nullptr)
      continue;
    DrawTextureCenter(tex, startX + k * step, y, s, color);
  }
}

// Get name of sample from the id, used for debug
std::string getSampleSetFromInt(int s) {
  // simple map for sound loading
  if (s == 1)
    return "normal";
  else if (s == 2)
    return "soft";
  else if (s == 3)
    return "drum";
  return "normal";
}

// Scale a screen-space rectangle around the logical screen centre.
Rectangle scaleRectAboutCentre(Rectangle r, float mul) {
  if (mul <= 0.0f) mul = 0.001f;
  float w = r.width * mul;
  float h = r.height * mul;
  return Rectangle{320.0f + (r.x + r.width / 2.0f - 320.0f) * mul - w / 2.0f,
                   240.0f + (r.y + r.height / 2.0f - 240.0f) * mul - h / 2.0f,
                   w, h};
}

// Spinner Object background gauge
void DrawSpinnerMeter(Texture2D *tex, float per, float scaleMul) {
  // currently broken, TODO
  per = clip(per, 0.001f, 0.999f);
  float x = 0;
  float y = 0;
  float ratio = (float)tex->width / (float)tex->height;
  float defaultRatio = 640.0f / 480.0f;
  if (defaultRatio > ratio) {
    x = 640.0f - 480.0f * ratio;
  } else {
    y = 480.0f - 640.0f / ratio;
  }
  Rectangle source = {0, tex->height * (1.0f - per),
                      static_cast<float>(tex->width), tex->height * per};
  DrawTexturePro(
      tex,
      Rectangle{0, 0, static_cast<float>(tex->width),
                static_cast<float>(tex->height)},
      ScaleRect(scaleRectAboutCentre(
          Rectangle{0 + x / 2.0f, 0 + y / 2.0f, 640 - x, 480 - y}, scaleMul)),
      Vector2{0, Global.skinScale.spinnerMeterOffset}, 0, BLACK);
  DrawTexturePro(
      tex, source,
      ScaleRect(scaleRectAboutCentre(
          Rectangle{0 + x / 2.0f, (480.0f - y) * (1.0f - per) + y / 2.0f,
                    640 - x, (480.0f - y) * per}, scaleMul)),
      Vector2{0, Global.skinScale.spinnerMeterOffset}, 0, WHITE);
}

// Spinner Object static background
void DrawSpinnerBack(Texture2D *tex, Color color, float scaleMul) {
  // currently broken, TODO
  float x = 0;
  float y = 0;
  float ratio = (float)tex->width / (float)tex->height;
  float defaultRatio = 640.0f / 480.0f;
  if (defaultRatio > ratio) {
    x = 640.0f - 480.0f * ratio;
  } else {
    y = 480.0f - 640.0f / ratio;
  }
  Rectangle source = {0, 0, static_cast<float>(tex->width),
                      static_cast<float>(tex->height)};
  DrawTexturePro(
      tex, source,
      ScaleRect(scaleRectAboutCentre(
          Rectangle{0 + x / 2.0f, y / 2.0f, 640 - x, (480.0f - y)}, scaleMul)),
      Vector2{0, Global.skinScale.spinnerMeterOffset}, 0, color);
}

// Get the point of a circle depending on an angle (degrees)
Vector2 getPointOnCircle(float x, float y, float radius, float angle) {
  // gets a point on a circle with a defined radius
  angle = (angle * M_PI) / 180;
  float xdiff = radius * cos(angle);
  float ydiff = radius * sin(angle);
  return Vector2{x + xdiff, y + ydiff};
}

// Drawing a texture on a predefined point of a circle (degrees)
void DrawTextureOnCircle(Texture2D *tex, float x, float y, float rad, float s,
                         float r, float ang, Color color) {
  // draw texture on a circular path
  Vector2 pos = getPointOnCircle(x, y, rad, ang);
  DrawTextureRotate(tex, pos.x, pos.y, s, r, color);
}

// Centered text based on the measurement of the text
// TODO: switch the text options, especially spacing, to be configurable
void DrawTextCenter(const char *text, float x, float y, float s, Color color) {
  // draw centered text
  Vector2 size = MeasureTextEx(&Global.DefaultFont, text, s, 2);
  Vector2 pos = ScaleCords(Vector2{x - size.x / 2.0f, y - size.y / 2.0f});
#ifdef THREEDS_BUILD
  pos.x = (float)((int)pos.x);
  pos.y = (float)((int)pos.y);
#endif
  DrawTextPro(&Global.DefaultFont, text, pos, Vector2{0, 0}, 0, Scale(s),
              Scale(2), color);
}

// Lay text from the left
void DrawTextLeft(const char *text, float x, float y, float s, Color color) {
  // draw text LTR
  Vector2 size = MeasureTextEx(&Global.DefaultFont, text, s, 2);
  Vector2 pos = ScaleCords(Vector2{x, y - size.y / 2.0f});
#ifdef THREEDS_BUILD
  pos.x = (float)((int)pos.x);
  pos.y = (float)((int)pos.y);
#endif
  DrawTextPro(&Global.DefaultFont, text, pos, Vector2{0, 0}, 0, Scale(s),
              Scale(2), color);
}

// Draw a number from the left using the osu skin assets
void DrawCNumbersLeft(int n, float x, float y, float s, Color color,
                      Texture2D *nums, float overlap) {
  GameManager *gm = GameManager::getInstance();
  if (gm == nullptr)
    return;
  if (nums == nullptr)
    nums = gm->numbers;
  int digits = 1;
  if (n <= 0) {
    n = 0;
  } else {
    digits = (int)std::log10((double)n) + 1;
  }
  float step = digitStep(nums, gm, s, overlap, 8);
  for (int k = 0; k < digits; k++) {
    Texture2D *tex = resolveDigitTexture(nums, gm, nthDigit(n, digits - k - 1));
    if (tex == nullptr)
      continue;
    DrawTextureCenter(tex, x + k * step, y, s, color);
  }
}

void DrawCNumbersRight(int n, float x, float y, float s, Color color,
                       Texture2D *nums, float overlap) {
  GameManager *gm = GameManager::getInstance();
  if (gm == nullptr)
    return;
  if (nums == nullptr)
    nums = gm->numbers;
  int digits = 1;
  if (n <= 0) {
    n = 0;
  } else {
    digits = (int)std::log10((double)n) + 1;
  }
  float step = digitStep(nums, gm, s, overlap, 8);
  for (int k = 0; k < digits; k++) {
    Texture2D *tex = resolveDigitTexture(nums, gm, nthDigit(n, digits - k - 1));
    if (tex == nullptr)
      continue;
    DrawTextureCenter(tex, x - (digits - k - 1) * step, y, s, color);
  }
}

// Just return the number, was a test ground for animation effects
float easeInOutCubic(float x) {
  // ease function
  // return x < 0.5f ? 4.0f * x * x * x : 1.0f - std::pow(-2.0f * x + 2.0f, 3)
  // / 2.0f;
  /*x = x / 2;
  x += 0.25;
  return ((x * x * (3.0f - 2.0f * x)) - 0.25) * 2.0f;*/
  // return 1.0f - ((1.0f - x) * (1.0f - x));
  return x;
  // return std::sin((x * M_PI) / 2.0);
}

// Basic ease function
float easeOutQuad(float x) {
  // ease function
  // return x < 0.5f ? 4.0f * x * x * x : 1.0f - std::pow(-2.0f * x + 2.0f, 3)
  // / 2.0f;
  /*x = x / 2;
  x += 0.25;
  return ((x * x * (3.0f - 2.0f * x)) - 0.25) * 2.0f;*/
  return 1.0f - ((1.0f - x) * (1.0f - x));
  // return x;
  // return std::sin((x * M_PI) / 2.0);
}

// double / float comparison
bool AreSame(double a, double b) {
  // float errors
  return std::fabs(a - b) < 0.0001f;
}

// Try to parse the name of the osu beatmap folder
std::vector<std::string> ParseNameFolder(std::string folder) {
  // parse the normal osu folder names, they give a lot of info WIP
  std::vector<std::string> output;
  if (folder[folder.size() - 1] == '/') {
    folder.pop_back();
  }
  int end = folder.size() - 1;
  int begin = folder.size() - 1;
  while (begin >= 0 and folder[begin] != '-')
    begin--;
  begin = std::max(0, begin);
  if (folder[begin] == '-') {
    output.push_back("");
    for (int i = begin + 2; i <= end; i++)
      output[output.size() - 1].push_back(folder[i]);
    end = std::max(0, begin - 2);
    begin = std::max(0, begin - 2);
    while (begin >= 0 and !isdigit(folder[begin]))
      begin--;
    begin = std::max(0, begin);
    if (isdigit(folder[begin])) {
      output.push_back("");
      for (int i = begin + 2; i <= end; i++)
        output[output.size() - 1].push_back(folder[i]);
      end = std::max(0, begin);
      begin = std::max(0, begin);
      begin = 0;
      if (isdigit(folder[begin])) {
        output.push_back("");
        for (int i = begin; i <= end; i++)
          output[output.size() - 1].push_back(folder[i]);
        end = std::max(0, begin - 2);
        begin = std::max(0, begin - 2);
      }
    } else if (begin == 0) {
      output.push_back("");
      for (int i = begin; i <= end; i++)
        output[output.size() - 1].push_back(folder[i]);
      end = std::max(0, begin);
      begin = std::max(0, begin);
    }
  } else {
    output.push_back(folder);
  }

  if (output.size() == 0) {
    output.push_back(folder);
  }
  return output;
}

// Try to get some metadata id from the beatmap file
std::vector<std::string> ParseNameFile(std::string file) {
  // get get metadata from file WIP
  std::vector<std::string> output;
  Parser parser = Parser();
  GameFile geym = parser.parseMetadata(file);
  output.push_back(geym.configMetadata["Title"]);
  output.push_back(geym.configMetadata["Artist"]);
  output.push_back(geym.configMetadata["Creator"]);
  output.push_back(geym.configMetadata["Version"]);
  output.push_back(geym.configMetadata["BeatmapSetID"]);
  output.push_back(geym.configMetadata["BeatmapID"]);
  return output;
}

// Initialize the system timer
void initTimer() {
  // init the timer
  Global.start = std::chrono::steady_clock::now();
}

// za warudo?
void pauseTimer() {
  // currently not in use
}

// anti za warudo.
void resumeTimer() {
  // currently not in use
}

// Get time time elapsed since initializing the timer
double getTimer() {
  // get the current time elapsed
  Global.end = std::chrono::steady_clock::now();
  auto duration = Global.end - Global.start;
  std::chrono::duration<double, std::milli> milli = duration;
  return milli.count();
}

// Get time time elapsed globally
double getGlobalTimer() {
  auto duration = std::chrono::steady_clock::now() - Global.globalstart;
  std::chrono::duration<double, std::milli> milli = duration;
  return milli.count();
}

// Add an offset to the game timer, so that the time the game has been paused
// isnt an issue
// TODO: make this actually work, and try to incorperate this into the music
// playback... (audio buffer is cringe)
void addOffsetTimer(unsigned long long int time) {
  // currently not in use
}

// It is already up to date
void updateTimer() {
  // currently not in use
}

// Check if texture is ready to be rendered
bool IsTextureReady(Texture2D *texture) {
  if(texture == NULL)
    return false;
  return ((texture->id > 0) &&
          (texture->width > 0) &&
          (texture->height > 0) &&
          (texture->format > 0) &&
          (texture->mipmaps > 0));
}

// Check if an offscreen buffer is ready to be used
bool IsRenderTextureReady(RenderTexture2D *target) {
  return (target->texture.id > 0);
}

// Get radian angle of a line defined by two points
float getAngle(Vector2 p1, Vector2 p2) {
  // get angle from two points
  return atan2(p1.y - p2.y, p1.x - p2.x);
}

// Create filenames from sound ids based on the information present on the osu
// wiki
std::vector<std::string> getAudioFilenames(int timingSet, int timingSampleIndex,
                                           int defaultSampleSet, int normalSet,
                                           int additionSet, int hitSound,
                                           int index, std::string filename) {
  // simple function to get filenames from basic integers
  int defaultSampleSetForObject = 0;
  int defaultSampleIndexForObject = timingSampleIndex;

  if (timingSet == 1)
    defaultSampleSetForObject = 0;
  else if (timingSet == 2)
    defaultSampleSetForObject = 1;
  else if (timingSet == 3)
    defaultSampleSetForObject = 2;
  else
    defaultSampleSetForObject = defaultSampleSet;

  int NormalSetForObject = 0;

  int HitSoundForObject = 0;
  int SampleIndexForObject = 0;

  if (normalSet == 1)
    NormalSetForObject = 0;
  else if (normalSet == 2)
    NormalSetForObject = 1;
  else if (normalSet == 3)
    NormalSetForObject = 2;
  else
    NormalSetForObject = defaultSampleSetForObject;

  if (hitSound == 2)
    HitSoundForObject = 1;
  else if (hitSound == 4)
    HitSoundForObject = 2;
  else if (hitSound == 8)
    HitSoundForObject = 3;
  else
    HitSoundForObject = 0;

  if (index != 0)
    SampleIndexForObject = index;
  else
    SampleIndexForObject = defaultSampleIndexForObject;

  std::string HitSoundIndex = "";

  if (!(SampleIndexForObject == 0)) {
    HitSoundIndex = std::to_string(SampleIndexForObject);
  }

  std::string NormalFileName;

  if (NormalSetForObject == 0)
    NormalFileName = "normal-hitnormal";
  else if (NormalSetForObject == 1)
    NormalFileName = "soft-hitnormal";
  else
    NormalFileName = "drum-hitnormal";

  std::vector<std::string> out;

  out.push_back(NormalFileName + HitSoundIndex);
  out.push_back(NormalFileName);

  std::string AdditionFilename;

  int AdditionSetForObject = 0;

  if (additionSet == 1)
    AdditionSetForObject = 0;
  else if (additionSet == 2)
    AdditionSetForObject = 1;
  else if (additionSet == 3)
    AdditionSetForObject = 2;
  else
    AdditionSetForObject = NormalSetForObject;

  if (AdditionSetForObject == 0)
    AdditionFilename = "normal-hit";
  else if (AdditionSetForObject == 1)
    AdditionFilename = "soft-hit";
  else
    AdditionFilename = "drum-hit";

  if (filename.size() > 4) {
    if (filename[filename.size() - 5] == '.') {
      for (int i = 0; i < 4; i++)
        filename.pop_back();
    }
    out.push_back(filename);
    out.push_back(AdditionFilename);
  } else {
    if ((hitSound & (1 << 1)) != 0) {
      out.push_back(AdditionFilename + "whistle" + HitSoundIndex);
      out.push_back(AdditionFilename + "whistle");
    }
    if ((hitSound & (1 << 2)) != 0) {
      out.push_back(AdditionFilename + "finish" + HitSoundIndex);
      out.push_back(AdditionFilename + "finish");
    }
    if ((hitSound & (1 << 3)) != 0) {
      out.push_back(AdditionFilename + "clap" + HitSoundIndex);
      out.push_back(AdditionFilename + "clap");
    }
  }

  return out;
}

void DrawCoolBackground(Vector2 **tris, Color *colors, Vector2 *velocity,
                        int number, double delta) {
  if (delta > 17)
    delta = 17;
  if (delta < 0)
    delta = 0.001;
  // case RL_BLEND_MULTIPLIED: glBlendFunc(GL_DST_COLOR,
  // GL_ONE_MINUS_SRC_ALPHA); glBlendEquation(GL_FUNC_ADD); break;
  // BeginBlendMode(BLEND_MULTIPLIED);

  rlSetBlendFactorsSeparate(RL_DST_COLOR, RL_ONE_MINUS_SRC_ALPHA, RL_DST_COLOR,
                            RL_ONE_MINUS_SRC_ALPHA, RL_BLEND_ADD_COLORS,
                            RL_BLEND_ADD_COLORS);
  rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);

  for (int i = 0; i < number; i++) {
    DrawTriangle(ScaleCords(tris[i][0]), ScaleCords(tris[i][1]),
                 ScaleCords(tris[i][2]), colors[i]);
    tris[i][0].x += velocity[i].x * delta;
    tris[i][0].y += velocity[i].y * delta;
    tris[i][1].x += velocity[i].x * delta;
    tris[i][1].y += velocity[i].y * delta;
    tris[i][2].x += velocity[i].x * delta;
    tris[i][2].y += velocity[i].y * delta;
    // std::cout << "Drawing Tri: " << i << std::endl;
    double sizex =
        std::max(tris[i][1].x - tris[i][0].x, tris[i][2].x - tris[i][0].x);
    bool upFacing = true;
    if (AreSame(tris[i][0].y, tris[i][1].y))
      upFacing = false;

    double sizey = tris[i][1].y - tris[i][0].y;
    if (upFacing)
      sizey = -(tris[i][2].y - tris[i][0].y);

    if (tris[i][0].x > 640 + 640 / 2) {
      tris[i][0].x -= 640 * 2 + sizex;
      tris[i][1].x -= 640 * 2 + sizex;
      tris[i][2].x -= 640 * 2 + sizex;
    } else if (tris[i][0].x + sizex < -640 / 2) {
      tris[i][0].x += 640 * 2;
      tris[i][1].x += 640 * 2;
      tris[i][2].x += 640 * 2;
    }
    if (upFacing) {
      if (tris[i][0].y - sizey > 480 + 480 / 2) {
        tris[i][0].y -= 480 * 2;
        tris[i][1].y -= 480 * 2;
        tris[i][2].y -= 480 * 2;
      } else if (tris[i][0].y < -480 / 2) {
        tris[i][0].y += 480 * 2 + sizey;
        tris[i][1].y += 480 * 2 + sizey;
        tris[i][2].y += 480 * 2 + sizey;
      }
    } else {
      if (tris[i][0].y > 480 + 480 / 2) {
        tris[i][0].y -= 480 * 2 + sizey;
        tris[i][1].y -= 480 * 2 + sizey;
        tris[i][2].y -= 480 * 2 + sizey;
      } else if (tris[i][0].y + sizey < -480 / 2) {
        tris[i][0].y += 480 * 2;
        tris[i][1].y += 480 * 2;
        tris[i][2].y += 480 * 2;
      }
    }
  }

  EndBlendMode();
  return;
}

//----------------------------------------------------------------------------------
// Module Functions Definition
//----------------------------------------------------------------------------------
// Draw text using inline styling
// PARAM: color is the default text color, background color is BLANK by default
// NOTE: Using input color as the base alpha multiplied to inline styles
void DrawTextStyled(Font *font, const char *text, Vector2 position,
                    float fontSize, float spacing, Color color) {
  // Text inline styling strategy used: [ ] delimiters for format
  // - Define foreground color:      [cRRGGBBAA]
  // - Define background color:      [bRRGGBBAA]
  // - Reset formating:              [r]
  // Example: [bAA00AAFF][cFF0000FF]red text on gray background[r] normal text
  #ifdef THREEDS_BUILD
  position.x = (int)position.x;
  position.y = (int)position.y;
  #endif
  if (font->texture.id == 0)
    font = &Global.DefaultFont;

  int textLen = TextLength(text);

  Color colFront = color;
  Color colBack = BLANK;
  int backRecPadding = 4; // Background rectangle padding

  float textOffsetY = 0.0f;
  float textOffsetX = 0.0f;
  float textLineSpacing = 0.0f;
  float scaleFactor = fontSize / font->baseSize;

  for (int i = 0; i < textLen;) {
    int codepointByteCount = 0;
    int codepoint = GetCodepointNext(&text[i], &codepointByteCount);

    if (codepoint == '\n') {
      textOffsetY += (fontSize + textLineSpacing);
      textOffsetX = 0.0f;
    } else {
      if (codepoint == '[') // Process pipe styling
      {
        if (((i + 2) < textLen) && (text[i + 1] == 'r') &&
            (text[i + 2] == ']')) // Reset styling
        {
          colFront = color;
          colBack = BLANK;

          i += 3;   // Skip "[r]"
          continue; // Do not draw characters
        } else if (((i + 1) < textLen) &&
                   ((text[i + 1] == 'c') || (text[i + 1] == 'b'))) {
          i += 2; // Skip "[c" or "[b" to start parsing color

          // Parse following color
          char colHexText[9] = {0};
          const char *textPtr =
              &text[i]; // Color should start here, let's see...

          int colHexCount = 0;
          while ((textPtr != NULL) && (textPtr[colHexCount] != '\0') &&
                 (textPtr[colHexCount] != ']')) {
            if (((textPtr[colHexCount] >= '0') &&
                 (textPtr[colHexCount] <= '9')) ||
                ((textPtr[colHexCount] >= 'A') &&
                 (textPtr[colHexCount] <= 'F')) ||
                ((textPtr[colHexCount] >= 'a') &&
                 (textPtr[colHexCount] <= 'f'))) {
              colHexText[colHexCount] = textPtr[colHexCount];
              colHexCount++;
            } else
              break; // Only affects while loop
          }

          // Convert hex color text into actual Color
          unsigned int colHexValue = strtoul(colHexText, NULL, 16);
          if (text[i - 1] == 'c') {
            colFront = GetColor(colHexValue);
            // colFront.a *= (unsigned char)(colFront.a*(float)color.a/255.0f);
            // // TODO: Review
          } else if (text[i - 1] == 'b') {
            colBack = GetColor(colHexValue);
            // colBack.a *= (unsigned char)(colFront.a*(float)color.a/255.0f);
          }

          i += (colHexCount + 1); // Skip color value retrieved and ']'
          continue;               // Do not draw characters
        }
      }

      int index = GetGlyphIndex(font, codepoint);
      float increaseX = 0.0f;

      if (font->glyphs[index].advanceX == 0)
        increaseX = ((float)font->recs[index].width * scaleFactor + spacing);
      else
        increaseX +=
            ((float)font->glyphs[index].advanceX * scaleFactor + spacing);

      float glyphX = position.x + textOffsetX;
      float glyphY = position.y + textOffsetY;
#ifdef THREEDS_BUILD
      // Snap each glyph to whole pixels; accumulated fractional offsets make
      // later characters render inconsistently with the point-filtered font.
      glyphX = (float)((int)glyphX);
      glyphY = (float)((int)glyphY);
#endif

      // Draw background rectangle color (if required)
      if (colBack.a > 0)
        DrawRectangleRec((Rectangle){glyphX, glyphY - backRecPadding, increaseX,
                                     fontSize + 2 * backRecPadding},
                         colBack);

      if ((codepoint != ' ') && (codepoint != '\t')) {
        DrawTextCodepoint(font, codepoint, (Vector2){glyphX, glyphY}, fontSize,
                          colFront);
      }

      textOffsetX += increaseX;
    }

    i += codepointByteCount;
  }
}



