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
    Rectangle eventArtBox; // 【新增】事件／關卡圖案預留框
    Rectangle controlsBox; // 【新增】操作教學卡片區
    Rectangle gearBtn;     // 【新增】左下角設定按鈕區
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
};

// 獨立的進洞滑入與淡出動畫物件（不受 MAX_BALLS 陣列索引回收影響）
struct ExitEffect
{
    int startCol;
    int endCol;
    float timer;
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
    const std::vector<ExitEffect> &exitEffects);