#pragma once

#include "cachebuilder/metadataParser.hpp"
#include "gui.hpp"
#include "menuElements.hpp"
#include "menuOverlay.hpp"
#include "parser.hpp"
#include "platformspesifics.hpp"
#include "raylib.h"
#include "time_util.hpp"
#include <globals.hpp>
#include <list>

class Slider;

enum INITSTATE {
  STATE_FORCED_EXIT = 4,
  STATE_UNLOAD = 3,
  STATE_UNINITIALIZED = 0,
  STATE_INITIALIZED = 1,
  STATE_LOADING_GAME = -2,
  STATE_COUNTDOWN = -1
};

class State {
private:
public:
  State() = default;
  virtual ~State() = default;
  enum INITSTATE initializationStage = STATE_UNINITIALIZED;
  double initStartTime = 0;

  int animationStart = 0;
  bool animationDone = false;
  double animationStartTime = 0;
  double animationMs = 10;

  virtual void init() = 0;
  virtual void render() = 0;
  virtual void update() = 0;
  virtual void unload() = 0;
  virtual void textureOps() = 0;
};

class PlayMenu : public State {
private:
  SelectableList dir_list;
  CircularSliderElement masterVolume;
  CircularSliderElement hitsoundVolume;
  CircularSliderElement musicVolume;
  Button select;
  Button back;
  Button close;
  Button options;
  TextBox bg;
  TextBox path;
  TextBox description;
  TextBox name;
  Switch skin;
  Switch sound;
  Switch beatmapSkinToggle;
  Button beatmapSkinButton;
  TextBox usedskin;
  TextBox usedsound;
  TextBox usedbeatmapskin;
  std::string cachedSkinBeatmapDir;
  bool cachedHasBeatmapSkin = false;
  std::string temp;
  MenuOverlay menu;
  std::vector<SetFileMetadata> beatmapSets;
  TextBoxSmart leftSideBox;
  std::string leftSideFormatted = "";
  int lastSelection = 0;
  bool showOptions = false;
  bool inBeatmapView = false; // are we showing beatmaps of a set?
  bool needBackground = true;
  std::vector<FileMetadata> currentBeatmaps; // beatmaps of the selected set

  enum TextureState {
    TEX_STATE_FREE = 0,
    TEX_STATE_NEEDS_DISK_LOAD = 1,
    TEX_STATE_DISK_LOADED = 2,
    TEX_STATE_READY = 3,
    TEX_STATE_NEEDS_UNLOAD = 4,
    TEX_NOT_FOUND = 5
  };

  struct LoadedTexture {
    Texture2D texture{};
    Image image{};
    std::atomic<int> state{0};
    std::atomic<int> setid{-1};
    float opacity = 0.0f;

    LoadedTexture() = default;

    // Move constructor (allows std::vector::resize)
    LoadedTexture(LoadedTexture &&other) noexcept {
      texture = other.texture;
      image = other.image;
      state.store(other.state.load());
      setid.store(other.setid.load());
      opacity = other.opacity;

      // Reset source
      other.texture = {};
      other.image = {};
      other.state.store(TEX_STATE_FREE);
      other.setid.store(-1);
      other.opacity = 0.0f;
    }

    // Move assignment
    LoadedTexture &operator=(LoadedTexture &&other) noexcept {
      if (this != &other) {
        texture = other.texture;
        image = other.image;
        state.store(other.state.load());
        setid.store(other.setid.load());
        opacity = other.opacity;

        // Reset source
        other.texture = {};
        other.image = {};
        other.state.store(TEX_STATE_FREE);
        other.setid.store(-1);
        other.opacity = 0.0f;
      }
      return *this;
    }

    // Explicitly prevent accidental copies
    LoadedTexture(const LoadedTexture &) = delete;
    LoadedTexture &operator=(const LoadedTexture &) = delete;
  };
  std::atomic<bool> loaderShouldStop;
  std::atomic<bool> textureOpsDone;

  std::vector<LoadedTexture> icons;
  std::vector<std::atomic<int>> iconStates;
  MULTITHREAD_THREAD backgroundLoader;
  static PlayMenu *instance;
  static void workerThreadEntryPoint(void *arg);
  void workerThreadImpl();
  bool loaderLoaded = false;
  void unloadLoaderThread(bool lockedMutexes);
  void unloadLoaderThread(bool lockedMutexes, int setid);
  void loadLoaderThread();
  int lastselectionoficon = -1;

public:
  PlayMenu();
  std::string lastPos = "";
  int lastIndex = -3;
  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class ResultsMenu : public State {
private:
  Button close;
  TextBox name;
  TextBox maxCombo;
  TextBox hit300;
  TextBox hit100;
  TextBox hit50;
  TextBox hit0;
  TextBox accuracy;
  Texture2D symbol;
  enum TextureState {
    TEX_LOAD = 0,
    TEX_LOADED = 1,
    TEX_FREE = 2,
    TEX_FREED = 3,
    TEX_FAIL
  };
  enum RANK {
    RANK_A = 0,
    RANK_B = 1,
    RANK_C = 2,
    RANK_D = 3,
    RANK_S,
    RANK_SS
  };
  int rank = RANK_D;
  std::atomic<int> textureOpsState;

public:
  ResultsMenu();
  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
  void drawAccuracyGraph(Rectangle area);
  std::vector<float> accuracies;
};

class SettingsMenu : public State {
private:
  enum SETTINGS_ELEMENTS {
    SCROLLER = 0,
    SAVE_BUTTON = 1,
    CHANGE_BUTTON = 2
  };
  MenuOverlay menu;
  ClickableObject topBar;
  ClickableObject bottomCard;
  Button close;
  TextBoxSmart leftSideBox;
  std::string leftSideFormatted = "";
  std::string statusText = "";

public:
  SettingsMenu();
  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class SkinSelectorMenu : public State {
private:
  Button back;
  Button selectButton;
  ClickableObject topBar;
  ClickableObject bottomCard;
  TextBox title;
  TextBox description;
  TextBoxSmart info;
  SelectableList skinList;
  std::vector<std::string> skins;
  std::string infoFormatted;
  std::string statusText;

  void rebuildList();

public:
  SkinSelectorMenu();
  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class SkinScaleMenu : public State {
private:
  Button back;
  Button reset;
  Button pageButtons[3];
  int previewPage = 0;
  ClickableObject topBar;
  ClickableObject bottomCard;
  TextBox title;
  TextBox description;
  struct Row {
    std::string name;
    std::string keyLabel;
    float *value = nullptr;
    float step = 0.01f;
    float minV = 0.05f;
    float maxV = 5.f;
    Button minus;
    Button plus;
    Button resetOne;
    HoldRepeat minusRepeat;
    HoldRepeat plusRepeat;
  };
  std::vector<Row> rows;
  int scroll = 0;
  int maxScroll = 0;

  // Preview animation state (resources owned by file-scope preview state).
  double previewAnimTime = 0.0;
  int previewHitStage = 0;      // 0=0,1=50,2=100,3=300 loop
  double previewHitTimer = 0.0; // time since last "click"
  float previewSpinnerAngle = 0.0f;
  float previewSpinnerAccum = 0.0f;
  bool beatmapSkinMode = false;

  void layoutRows();
  void ensurePreviewSlider();
  void updatePreviewSliderAnim();
public:
  SkinScaleMenu(bool beatmapSkinMode = false);
  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class GeneralSettingsMenu : public State {
private:
  Button back;
  ClickableObject topBar;
  ClickableObject bottomCard;
  TextBox title;
  TextBox description;
  int category = 1;
  enum SETTINGS_TYPE{
    SET_INT = 0,
    SET_DOUBLE,
    SET_FLOAT,
    SET_UNKWN
  };
  struct ToggleRow {
    std::string label;
    std::string explanation;
    bool *value = nullptr;
    Button toggle;
  };
  struct ValueRow {
    std::string label;
    std::string explanation;
    void *value = nullptr; // ooo dumbfuckeryyyy
    SETTINGS_TYPE type = SET_UNKWN;
    float step = 0.01f;
    float minV = 0.0f;
    float maxV = 1.0f;
    Button minus;
    Button plus;
    HoldRepeat minusRepeat;
    HoldRepeat plusRepeat;
  };
  std::vector<ToggleRow> toggles;
  std::vector<ValueRow> values;
  int scroll = 0;
  int maxScroll = 0;
  void layoutRows();
public:
  GeneralSettingsMenu(int category = 1);
  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class LoadMenu : public State {
private:
  SelectableList dir_list;
  Button select;
  Button back;
  Button close;
  TextBox bg;
  TextBox path;
  TextBox description;
  TextBox title;

  std::string statusMessage;
  Color statusColor = {120, 220, 140, 255};
  double statusUntil = 0.0;
  bool mapDbPending = false;
  std::string pendingReport;
  Color pendingReportColor = {120, 220, 140, 255};

  void rebuildDirList();

public:
  LoadMenu();

  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class MainMenu : public State {
private:
  ClickableObject topBar;
  Button play;
  Button wip;
  Button wip2;
  Button load;
  CircularSliderElement masterVolume;
  CircularSliderElement musicVolume;
  CircularSliderElement hitsoundVolume;
  Popup popup;
  Popup confirmPopup;
  bool dialogInputGuard = false;
  bool dbReloading = false;
  ImageObject logo;
  TextBox description;

public:
  MainMenu();

  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;

  int animation;
};

class StartMenu : public State {
private:
  Popup popup;
  ImageObject logo;
  TextBox description;

  bool focused = false;
  bool focusbreak = false;
  bool clicked = false;
  bool action = false;

public:
  StartMenu();

  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;

  int animation;
};

class WipMenu2 : public State {
private:
  struct MenuItem {
    int location = 0;
    bool folder = true;
    int folderID = 0;
    int itemID = 0;
  };
  float lastMouse = 0.0f;
  int position;
  int minimumPosition = -240;
  int maximumPosition = -240;
  float graphicalPosition = -240;
  int addStuffAt = -1;
  int removeStuffAt = -1;
  int lastStuffAt = -1;
  bool canAddStuff = false;
  bool canRemoveStuff = false;
  std::vector<std::string> folderNames;
  std::vector<std::string> itemNames;
  float accel = 0.0f;
  std::list<MenuItem> locations;
  // std::mutex scaryMulti;

public:
  WipMenu2();

  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class Game : public State {
private:
  CircularSliderElement masterVolume;
  CircularSliderElement musicVolume;
  CircularSliderElement hitsoundVolume;

public:
  Game();

  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};

class WIPMenu : public State {
private:
public:
  WIPMenu();
  Parser parser = Parser();
  GameFile gameFile; // = parser.parse(filename);
  std::vector<std::pair<std::string, std::string>> subObjects;
  Texture2D logo;
  Texture2D menu;
  Texture2D back;
  float angle = 0;
  float posangle = 0;
  int adjust = 0;
  float accel = 0;
  float lastMouse = 0;
  float mouseMovement = 0;
  float absMouseMovement = 0;
  bool moving = false;
  int selectedIndex = -1;
  int selectedAngleIndex = -1;
  std::vector<std::string> dir;
  bool applyMouse = false;
  std::string Path = Global.BeatmapLocation + "/";
  bool CanGoBack = false;
  bool renderMetadata = false;
  bool metadataAvailable = false;
  float animtime = 0.0f;
  std::vector<std::string> Metadata;
  std::vector<std::string> TempMeta;
  void init() override;
  void render() override;
  void update() override;
  void unload() override;
  void textureOps() override;
};
