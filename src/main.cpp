#include "raylib.h"
#include "asm_bridge.h"
#include "game_types.h"
#include "sound_fx.h"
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

static void ConsumeAsmEvents(std::vector<std::string> &logs, GameAudio &audio)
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
            if (audio.initialized && !audio.muted)
            {
                PlaySound(audio.sfxSlotLow);
            }
        }

        else if (code == 2)
        {
            PushEvent(logs, "SPLIT PIN triggered!");
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxSplit);
        }
        else if (code == 3)
        {
            PushEvent(logs, TextFormat("Coin Pin +%d pts!", val));
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxCoin);
        }
        else if (code == 4)
        {
            if (val == 1)
                PushEvent(logs, "Upgrade: Slot +2!");
            else if (val == 2)
                PushEvent(logs, "Upgrade: +1 Split Pin!");
            else if (val == 3)
                PushEvent(logs, TextFormat("Healed! HP: %d/3", g_HP));
            else if (val == 4)
                PushEvent(logs, TextFormat("Fed Pet! Eat Count: %d", g_EatCount));
            else if (val == 5)
                PushEvent(logs, "Rerolled 8 Split Pins!");

            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxBuy);
        }
        else if (code == 5)
        {
            if (val == -1)
                PushEvent(logs, "HP is already FULL (3/3)!");
            else if (val == -2)
                PushEvent(logs, "Split Pins MAX (8/8)!");
            else
                PushEvent(logs, TextFormat("Need %d pts!", val));

            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxError);
        }
        else if (code == 6)
        {
            PushEvent(logs, TextFormat("RESCUE! -1 HP -> +150 pts (%d HP left)", val));
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxDamage);
        }
        else if (code == 7)
        {
            PushEvent(logs, "GAME OVER! Out of HP & Points!");
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxGameOver);
        }
        else if (code == 8)
        {
            PushEvent(logs, TextFormat("BOSS WAVE %d! Goal: %d pts!", g_BossWave, val));
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxBossAlert);
        }
        else if (code == 9)
        {
            PushEvent(logs, TextFormat("BOSS DEFEATED! +%d pts (No heal)", val));
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxBossWin);
        }
        else if (code == 10)
        {
            PushEvent(logs, TextFormat("BOSS FAILED! -1 HP (%d HP left)", g_HP));
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxDamage);
        }
        else if (code == 11)
        {
            PushEvent(logs, "12 BOSSES DEFEATED! Victory!");
            if (audio.initialized && !audio.muted)
                PlaySound(audio.sfxBossWin);
        }
    }

    Asm_ClearEvent();
}

void DisableGameIME();

int main()
{
    DisableGameIME();
    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "Plinko MASM x64 + Raylib");
    SetExitKey(0);

    GameAudio audio{};
    Audio_Init(audio);

    int monW = GetMonitorWidth(0);
    int monH = GetMonitorHeight(0);
    SetWindowPosition(0, 0);
    SetWindowSize(monW, monH);
    SetTargetFPS(60);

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

    Texture2D dogKingTex = {0};
    bool hasDogKingTex = false;
    const char *boss4Path = FileExists("boss/boss_4.png") ? "boss/boss_4.png"
                          : (FileExists("../boss/boss_4.png") ? "../boss/boss_4.png" : nullptr);
    if (boss4Path != nullptr)
    {
        dogKingTex = LoadTexture(boss4Path);
        hasDogKingTex = (dogKingTex.id != 0);
    }

    Texture2D whiteBearTex = {0};
    bool hasWhiteBearTex = false;
    const char *boss8Path = FileExists("boss/boss_8.png") ? "boss/boss_8.png"
                          : (FileExists("../boss/boss_8.png") ? "../boss/boss_8.png" : nullptr);
    if (boss8Path != nullptr)
    {
        whiteBearTex = LoadTexture(boss8Path);
        hasWhiteBearTex = (whiteBearTex.id != 0);
    }

    Texture2D boss3Tex = {0};
    bool hasBoss3Tex = false;
    const char *boss12Path = FileExists("boss/boss_12.png") ? "boss/boss_12.png"
                           : (FileExists("../boss/boss_12.png") ? "../boss/boss_12.png" : nullptr);
    if (boss12Path != nullptr)
    {
        boss3Tex = LoadTexture(boss12Path);
        hasBoss3Tex = (boss3Tex.id != 0);
    }

    Texture2D petTex[MAX_PET_STAGES]{};
    bool hasPetTex[MAX_PET_STAGES]{};

    const char *petBaseNames[MAX_PET_STAGES] = {
        "pet_1",
        "pet_2",
        "pet_3",
        "pet_4",
        "pet_5",
        "pet_6",
        "pet_7",
        "pet_8"};

    const char *petExts[] = {".png", ".webp"};
    const char *petPrefixes[] = {"pet/", "../pet/"};

    for (int i = 0; i < MAX_PET_STAGES; ++i)
    {
        for (const char *prefix : petPrefixes)
        {
            for (const char *ext : petExts)
            {
                std::string path = std::string(prefix) + petBaseNames[i] + ext;
                if (FileExists(path.c_str()))
                {
                    Texture2D tex = LoadTexture(path.c_str());
                    if (tex.id != 0)
                    {
                        petTex[i] = tex;
                        hasPetTex[i] = true;
                        break;
                    }
                }
            }
            if (hasPetTex[i])
                break;
        }
    }

    Asm_Init();

    int spawnCol = COLS / 2;
    float stepTimer = 0.0f;
    constexpr float STEP_INTERVAL = 0.14f;
    constexpr float EXIT_DURATION = 0.22f;

    float slotFlash[COLS] = {0.0f};
    DropVisual ballVis[MAX_BALLS];
    std::vector<ExitEffect> exitEffects;
    float fireCooldown = 0.0f;
    constexpr float FIRE_INTERVAL = 0.12f;
    std::vector<std::string> eventLogs;
    bool showSettings = false;
    bool quitRequested = false;
    bool isBorderlessFull = true;

    PushEvent(eventLogs, "Start: 150 pts, 3 HP. [M] Mute Audio.");

    while (!WindowShouldClose() && !quitRequested)
    {
        float dt = GetFrameTime();
        Audio_Update(audio, dt, (g_BossActive != 0), (g_GameOver != 0));

        int sw = GetScreenWidth();
        int sh = GetScreenHeight();
        Layout L = ComputeLayout(sw, sh);

        UIState ui{};
        ui.font = gameFont;
        ui.spawnCol = spawnCol;
        ui.exitDuration = EXIT_DURATION;
        ui.showSettings = showSettings;
        ui.gearBtn = L.gearBtn;
        ui.dogKingTex = dogKingTex;
        ui.whiteBearTex = whiteBearTex;
        ui.hasDogKingTex = hasDogKingTex;
        ui.hasWhiteBearTex = hasWhiteBearTex;
        ui.boss3Tex = boss3Tex;
        ui.hasBoss3Tex = hasBoss3Tex;

        for (int i = 0; i < MAX_PET_STAGES; ++i)
    {
    ui.petTex[i] = petTex[i];
    ui.hasPetTex[i] = hasPetTex[i];
    }

        float modalW = 320.0f;
        float modalH = 220.0f;
        ui.modalBox = {(sw - modalW) * 0.5f, (sh - modalH) * 0.5f, modalW, modalH};
        ui.btnContinue = {ui.modalBox.x + 30.0f, ui.modalBox.y + 72.0f, modalW - 60.0f, 48.0f};
        ui.btnDesktop = {ui.modalBox.x + 30.0f, ui.modalBox.y + 136.0f, modalW - 60.0f, 48.0f};

        float itemW = L.rightPanel.width - 28.0f;
        for (int s = 0; s < 4; s++)
        {
            ui.shopBoxes[s] = {L.rightPanel.x + 14.0f, L.rightPanel.y + 76.0f + s * 64.0f, itemW, 56.0f};
        }

        ui.splitRerollBtn = {
            ui.shopBoxes[1].x + ui.shopBoxes[1].width - 84.0f,
            ui.shopBoxes[1].y + 12.0f,
            74.0f,
            32.0f};

        float btnW = 220.0f;
        float btnH = 48.0f;
        float gapY = 16.0f;
        float boxH = 310.0f;
        float goBoxY = (static_cast<float>(sh) - boxH) * 0.5f + 16.0f;
        float totalBtnH = btnH * 2.0f + gapY;
        float btnX = (static_cast<float>(sw) - btnW) * 0.5f;
        float btnStartY = goBoxY + boxH - totalBtnH - 28.0f;

        ui.restartBtn = {btnX, btnStartY, btnW, btnH};
        ui.quitBtn    = {btnX, btnStartY + btnH + gapY, btnW, btnH};

        if (IsKeyPressed(KEY_M))
        {
            Audio_ToggleMute(audio);
            PushEvent(eventLogs, audio.muted ? "Audio: MUTED" : "Audio: ON");
        }

        if (IsKeyPressed(KEY_N))
        {
            Audio_NextTrack(audio);
            PushEvent(eventLogs, "BGM: Next Track");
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

            if (IsKeyPressed(KEY_R))
            {
                Asm_Init();
                for (int i = 0; i < MAX_BALLS; i++)
                    ballVis[i] = DropVisual{};
                for (int c = 0; c < COLS; c++)
                    slotFlash[c] = 0.0f;
                exitEffects.clear();
                eventLogs.clear();
                PushEvent(eventLogs, "Reset! 150 pts, 3 HP.");
            }

            if (g_GameOver == 0)
            {
                if (IsKeyPressed(KEY_LEFT) && spawnCol > 0)
                    spawnCol--;
                if (IsKeyPressed(KEY_RIGHT) && spawnCol < COLS - 1)
                    spawnCol++;

                if (fireCooldown > 0.0f)
                {
                    fireCooldown -= dt;
                }
                if (IsKeyPressed(KEY_SPACE))
                {
                    Asm_SpawnBall(spawnCol);
                    if (audio.initialized && !audio.muted)
                        PlaySound(audio.sfxDrop);
                    ConsumeAsmEvents(eventLogs, audio);
                    fireCooldown = FIRE_INTERVAL;
                }
                else if (IsKeyDown(KEY_SPACE) && fireCooldown <= 0.0f)
                {
                    Asm_SpawnBall(spawnCol);
                    if (audio.initialized && !audio.muted)
                        PlaySound(audio.sfxDrop);
                    ConsumeAsmEvents(eventLogs, audio);
                    fireCooldown += FIRE_INTERVAL;
                }

                int buyChoice = 0;
                if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1))
                    buyChoice = 1;
                if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2))
                    buyChoice = 2;
                if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3))
                    buyChoice = 3;
                if (IsKeyPressed(KEY_FOUR) || IsKeyPressed(KEY_KP_4))
                    buyChoice = 4;

                int ch = GetCharPressed();
                while (ch > 0)
                {
                    if (ch == '1') buyChoice = 1;
                    else if (ch == '2') buyChoice = 2;
                    else if (ch == '3') buyChoice = 3;
                    else if (ch == '4') buyChoice = 4;
                    ch = GetCharPressed();
                }

                if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
                {
                    Vector2 mp = GetMousePosition();
                    int splitCnt = 0;
                    for (int idx = 0; idx < ROWS * COLS; idx++)
                    {
                        if (g_BoardPins[idx] == PIN_SPLIT)
                            splitCnt++;
                    }

                    if (splitCnt >= 8 && CheckCollisionPointRec(mp, ui.splitRerollBtn))
                    {
                        Asm_RerollSplitPins();
                        ConsumeAsmEvents(eventLogs, audio);
                    }
                    else
                    {
                        for (int s = 0; s < 4; s++)
                        {
                            if (CheckCollisionPointRec(mp, ui.shopBoxes[s]))
                                buyChoice = s + 1;
                        }
                    }
                }

                if (buyChoice != 0)
                {
                    Asm_BuyUpgrade(buyChoice);
                    ConsumeAsmEvents(eventLogs, audio);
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
                    ConsumeAsmEvents(eventLogs, audio);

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
            }
            else
            {
                if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
                {
                    Vector2 mp = GetMousePosition();
                    if (CheckCollisionPointRec(mp, ui.continueBtn))
                    {
                        Asm_ContinueGame();
                        eventLogs.clear();
                        PushEvent(eventLogs, "Continued! Boss cycle continues.");
                    }
                    else if (CheckCollisionPointRec(mp, ui.restartBtn))
                    {
                        Asm_Init();
                        for (int i = 0; i < MAX_BALLS; i++)
                            ballVis[i] = DropVisual{};
                        for (int c = 0; c < COLS; c++)
                            slotFlash[c] = 0.0f;
                        exitEffects.clear();
                        eventLogs.clear();
                        PushEvent(eventLogs, "Reset! 150 pts, 3 HP.");
                    }
                    else if (CheckCollisionPointRec(mp, ui.quitBtn))
                    {
                        quitRequested = true;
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

    Audio_Close(audio);
    if (hasCustomFont)
    {
        UnloadFont(gameFont);
    }
    if (hasBg)
    {
        UnloadTexture(bgTex);
    }
    if (hasDogKingTex)
    {
        UnloadTexture(dogKingTex);
    }
    if (hasWhiteBearTex)
    {
        UnloadTexture(whiteBearTex);
    }
    if (hasBoss3Tex)
    {
        UnloadTexture(boss3Tex);
    }
    for (int i = 0; i < MAX_PET_STAGES; ++i)
    {
    if (hasPetTex[i])
    {
        UnloadTexture(petTex[i]);
    }
    }
    CloseWindow();
    return 0;
}