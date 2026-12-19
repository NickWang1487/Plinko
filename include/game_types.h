#pragma once
#include "raylib.h"
#include <string>
#include <vector>

constexpr int MAX_BALLS = 128;
constexpr int ROWS = 8;
constexpr int COLS = 9;

constexpr int PIN_NORMAL = 0;
constexpr int PIN_SPLIT = 1;
constexpr int PIN_COIN = 2;
constexpr int MAX_PET_STAGES = 7;

struct DropVisual
{
    bool wasActive = false;
    int lastPrevRow = 0;
    int lastPrevCol = 0;
    int lastCurrRow = 0;
    int lastCurrCol = 0;
};

struct ExitEffect
{
    int startCol = 0;
    int endCol = 0;
    float timer = 0.0f;
};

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

    Rectangle eventArtBox;
    Rectangle controlsBox;
    Rectangle gearBtn;
    Rectangle petBox;
};

struct UIState
{
    Font font;
    int spawnCol = COLS / 2;
    float alpha = 0.0f;
    float exitDuration = 0.22f;
    bool showSettings = false;
    Rectangle gearBtn{};
    Rectangle modalBox{};
    Rectangle btnContinue{};
    Rectangle btnDesktop{};
    Rectangle shopBoxes[4];
    Rectangle splitRerollBtn;
    Texture2D dogKingTex;
    Texture2D whiteBearTex;
    Texture2D boss3Tex;
    bool hasBoss3Tex;
    bool hasDogKingTex;
    bool hasWhiteBearTex;
    Texture2D pet1Tex = {0};
    bool hasPet1Tex = false;
    Texture2D petTex[MAX_PET_STAGES]{};
    bool hasPetTex[MAX_PET_STAGES]{};
    Rectangle continueBtn;
    Rectangle restartBtn;
    Rectangle quitBtn; // 【新增】分裂釘買滿後的紅色重製小按鈕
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
