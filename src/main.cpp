#include "raylib.h"
#include "asm_bridge.h"
#include "game_types.h"
#include <ctime>
#include <string>
#include <vector>

static void PushEvent(std::vector<std::string> &logs, const std::string &msg)
{
    logs.insert(logs.begin(), msg);
    if (logs.size() > 16)
    {
        logs.pop_back();
    }
}

static void ConsumeAsmEvents(std::vector<std::string> &logs)
{
    int count = g_EventCount;
    if (count <= 0)
        return;
    if (count > 64)
        count = 64;

    for (int i = 0; i < count; i++)
    {
        int code = g_EventCodes[i];
        int val = g_EventVals[i];

        if (code == 1)
        {
            PushEvent(logs, TextFormat("Slot +%d pts (Score: %d)", val, g_Score));
        }
        else if (code == 2)
        {
            PushEvent(logs, "SPLIT PIN triggered!");
        }
        else if (code == 3)
        {
            PushEvent(logs, TextFormat("Coin Pin +%d pts!", val));
        }
        else if (code == 4)
        {
            if (val == 1)
                PushEvent(logs, "Upgrade: Slot +2!");
            else if (val == 2)
                PushEvent(logs, "Upgrade: +1 Split Pin!");
            else if (val == 3)
                PushEvent(logs, TextFormat("Upgrade: Drop x%d!", g_DropCount));
        }
        else if (code == 5)
        {
            PushEvent(logs, TextFormat("Need %d pts!", val));
        }
    }

    Asm_ClearEvent();
}

int main()
{
    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "Plinko x86 Logic + Raylib");
    SetExitKey(0);

    int monW = GetMonitorWidth(0);
    int monH = GetMonitorHeight(0);
    SetWindowPosition(0, 0);
    SetWindowSize(monW, monH);
    SetTargetFPS(60);

    // 載入字型（優先讀取 assets/font.ttf，否則使用 Windows 內建 Consolas Bold）
    Font gameFont = GetFontDefault();
    bool hasCustomFont = false;
    if (FileExists("assets/font.ttf"))
    {
        gameFont = LoadFontEx("assets/font.ttf", 64, nullptr, 0);
        hasCustomFont = (gameFont.texture.id != 0);
    }
    else if (FileExists("C:/Windows/Fonts/consolab.ttf"))
    {
        gameFont = LoadFontEx("C:/Windows/Fonts/consolab.ttf", 64, nullptr, 0);
        hasCustomFont = (gameFont.texture.id != 0);
    }

    Texture2D bgTex = {0};
    bool hasBg = false;
    if (FileExists("assets/bg.png"))
    {
        bgTex = LoadTexture("assets/bg.png");
        hasBg = (bgTex.id != 0);
    }

    Asm_Init(static_cast<unsigned int>(std::time(nullptr)));

    int spawnCol = COLS / 2;
    float stepTimer = 0.0f;
    constexpr float STEP_INTERVAL = 0.14f;
    constexpr float EXIT_DURATION = 0.22f;

    float slotFlash[COLS] = {0.0f};
    DropVisual ballVis[MAX_BALLS];
    std::vector<ExitEffect> exitEffects;
    float fireCooldown = 0.0f;
    constexpr float FIRE_INTERVAL = 0.10f; // 按住空白鍵每秒穩定發射 10 次
    std::vector<std::string> eventLogs;
    bool showSettings = false;
    bool quitRequested = false;
    bool isBorderlessFull = true;

    PushEvent(eventLogs, "Ready! SPACE: Drop, 1-3: Shop");

    while (!WindowShouldClose() && !quitRequested)
    {
        float dt = GetFrameTime();
        int sw = GetScreenWidth();
        int sh = GetScreenHeight();
        Layout L = ComputeLayout(sw, sh);

        UIState ui{};
        ui.font = gameFont;
        ui.spawnCol = spawnCol;
        ui.exitDuration = EXIT_DURATION;
        ui.showSettings = showSettings;
        ui.gearBtn = L.gearBtn;
        float modalW = 320.0f;
        float modalH = 220.0f;
        ui.modalBox = {(sw - modalW) * 0.5f, (sh - modalH) * 0.5f, modalW, modalH};
        ui.btnContinue = {ui.modalBox.x + 30.0f, ui.modalBox.y + 72.0f, modalW - 60.0f, 48.0f};
        ui.btnDesktop = {ui.modalBox.x + 30.0f, ui.modalBox.y + 136.0f, modalW - 60.0f, 48.0f};

        float itemW = L.rightPanel.width - 32.0f;
        for (int s = 0; s < 3; s++)
        {
            ui.shopBoxes[s] = {L.rightPanel.x + 16.0f, L.rightPanel.y + 82.0f + s * 74.0f, itemW, 60.0f};
        }

        if (fireCooldown > 0.0f)
        {
            fireCooldown -= dt;
        }
        if (IsKeyPressed(KEY_SPACE))
        {
            Asm_SpawnBall(spawnCol);
            PushEvent(eventLogs, TextFormat("Drop x%d at col %d", g_DropCount, spawnCol + 1));
            fireCooldown = FIRE_INTERVAL;
        }
        else if (IsKeyDown(KEY_SPACE) && fireCooldown <= 0.0f)
        {
            Asm_SpawnBall(spawnCol);
            PushEvent(eventLogs, TextFormat("Drop x%d at col %d", g_DropCount, spawnCol + 1));
            fireCooldown += FIRE_INTERVAL;
        }
        if (IsKeyPressed(KEY_ESCAPE))
        {
            showSettings = !showSettings;
        }
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(GetMousePosition(), ui.gearBtn))
        {
            showSettings = !showSettings;
        }

        if (showSettings)
        {
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                Vector2 mp = GetMousePosition();
                if (CheckCollisionPointRec(mp, ui.btnContinue))
                    showSettings = false;
                else if (CheckCollisionPointRec(mp, ui.btnDesktop))
                    quitRequested = true;
            }
        }
        else
        {
            if (IsKeyPressed(KEY_F11))
            {
                isBorderlessFull = !isBorderlessFull;
                if (isBorderlessFull)
                {
                    SetWindowState(FLAG_WINDOW_UNDECORATED);
                    SetWindowPosition(0, 0);
                    SetWindowSize(GetMonitorWidth(0), GetMonitorHeight(0));
                }
                else
                {
                    ClearWindowState(FLAG_WINDOW_UNDECORATED);
                    int winW = 1280;
                    int winH = 800;
                    SetWindowSize(winW, winH);
                    SetWindowPosition((GetMonitorWidth(0) - winW) / 2, (GetMonitorHeight(0) - winH) / 2);
                }
            }
            if (IsKeyPressed(KEY_LEFT) && spawnCol > 0)
                spawnCol--;
            if (IsKeyPressed(KEY_RIGHT) && spawnCol < COLS - 1)
                spawnCol++;
            if (IsKeyPressed(KEY_SPACE))
            {
                Asm_SpawnBall(spawnCol);
                PushEvent(eventLogs, TextFormat("Drop x%d at col %d", g_DropCount, spawnCol + 1));
            }
            if (IsKeyPressed(KEY_R))
            {
                Asm_Init(static_cast<unsigned int>(std::time(nullptr)));
                for (int i = 0; i < MAX_BALLS; i++)
                    ballVis[i] = DropVisual{};
                for (int c = 0; c < COLS; c++)
                    slotFlash[c] = 0.0f;
                eventLogs.clear();
                PushEvent(eventLogs, "Reset complete.");
            }

            int buyChoice = 0;
            if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1))
                buyChoice = 1;
            if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2))
                buyChoice = 2;
            if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3))
                buyChoice = 3;

            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                Vector2 mp = GetMousePosition();
                for (int s = 0; s < 3; s++)
                {
                    if (CheckCollisionPointRec(mp, ui.shopBoxes[s]))
                        buyChoice = s + 1;
                }
            }

            if (buyChoice != 0)
            {
                Asm_BuyUpgrade(buyChoice);
                ConsumeAsmEvents(eventLogs);
            }

            for (int i = 0; i < MAX_BALLS; i++)
            {
                if (g_Balls[i].active != 0)
                {
                    ballVis[i].wasActive = true;
                    ballVis[i].lastPrevRow = g_Balls[i].prev_row;
                    ballVis[i].lastPrevCol = g_Balls[i].prev_col;
                    ballVis[i].lastCurrRow = g_Balls[i].curr_row;
                    ballVis[i].lastCurrCol = g_Balls[i].curr_col;
                }
            }

            stepTimer += dt;
            while (stepTimer >= STEP_INTERVAL)
            {
                stepTimer -= STEP_INTERVAL;
                Asm_Step();
                ConsumeAsmEvents(eventLogs);

                for (int i = 0; i < MAX_BALLS; i++)
                {
                    if (g_Balls[i].active == 0 && ballVis[i].wasActive)
                    {
                        ballVis[i].wasActive = false;

                        int startCol = ballVis[i].lastCurrCol;
                        int landedCol = g_Balls[i].curr_col;
                        exitEffects.push_back(ExitEffect{startCol, landedCol, EXIT_DURATION});

                        if (landedCol >= 0 && landedCol < COLS)
                        {
                            slotFlash[landedCol] = 0.45f;
                        }
                    }
                }
            }

            for (int c = 0; c < COLS; c++)
            {
                if (slotFlash[c] > 0.0f)
                {
                    slotFlash[c] -= dt;
                    if (slotFlash[c] < 0.0f)
                        slotFlash[c] = 0.0f;
                }
            }
            for (size_t i = 0; i < exitEffects.size();)
            {
                exitEffects[i].timer -= dt;
                if (exitEffects[i].timer <= 0.0f)
                {
                    exitEffects.erase(exitEffects.begin() + i);
                }
                else
                {
                    i++;
                }
            }
        }

        ui.showSettings = showSettings;
        ui.alpha = stepTimer / STEP_INTERVAL;
        if (ui.alpha < 0.0f)
            ui.alpha = 0.0f;
        if (ui.alpha > 1.0f)
            ui.alpha = 1.0f;

        RenderGameFrame(sw, sh, L, ui, hasBg, bgTex, eventLogs, slotFlash, exitEffects);
    }

    if (hasCustomFont)
    {
        UnloadFont(gameFont);
    }
    if (hasBg)
    {
        UnloadTexture(bgTex);
    }
    CloseWindow();
    return 0;
}