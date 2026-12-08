#pragma once
#include "raylib.h"
#include <string>
#include <vector>

constexpr int ROWS = 8;
constexpr int COLS = 9;
constexpr int MAX_BALLS = 128;

constexpr int PIN_NORMAL = 0;
constexpr int PIN_SPLIT = 1;
constexpr int PIN_COIN = 2;

struct Layout
{
    Rectangle leftPanel;
    Rectangle centerPanel;
    Rectangle rightPanel;
    Rectangle boardArea;
    float cellW;
    float cellH;
    float slotY;
    float slotH;
};

struct DropVisual
{
    bool wasActive = false;
    int lastPrevRow = 0;
    int lastPrevCol = 0;
    int lastCurrRow = 0;
    int lastCurrCol = 0;
    float exitTimer = 0.0f;
};

struct UIState
{
    Font font;
    int spawnCol;
    float alpha;
    float exitDuration;
    bool showSettings;
    Rectangle gearBtn;
    Rectangle modalBox;
    Rectangle btnContinue;
    Rectangle btnDesktop;
    Rectangle shopBoxes[3];
};

Layout ComputeLayout(int sw, int sh);
void RenderGameFrame(
    int sw, int sh,
    const Layout &L,
    const UIState &ui,
    bool hasBg, Texture2D bgTex,
    const std::vector<std::string> &eventLogs,
    const float slotFlash[COLS],
    const DropVisual ballVis[MAX_BALLS]);