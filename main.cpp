#include "raylib.h"
#include <cmath>
#include <ctime>
#include <string>
#include <vector>

extern "C"
{
    extern int g_Score;
    extern int g_ActiveBalls;
    extern int g_DropCount;
    extern int g_SlotValues[9];
    extern int g_BoardPins[8 * 9];
    extern int g_ShopCosts[3];
    extern int g_LastEventCode;
    extern int g_LastEventVal;

    struct BallState
    {
        int active;
        int prev_row;
        int prev_col;
        int curr_row;
        int curr_col;
    };
    extern BallState g_Balls[128];

    void Asm_Init(unsigned int seed);
    void Asm_SpawnBall(int start_col);
    void Asm_Step(void);
    int Asm_BuyUpgrade(int item_id);
    void Asm_ClearEvent(void);
}

namespace
{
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
}

static Layout ComputeLayout(int sw, int sh)
{
    Layout L{};
    float margin = 16.0f;
    float sideW = sw * 0.23f;
    if (sideW < 220.0f)
        sideW = 220.0f;
    if (sideW > 360.0f)
        sideW = 360.0f;

    float centerW = sw - sideW * 2.0f - margin * 4.0f;
    if (centerW < 360.0f)
        centerW = 360.0f;

    float panelH = sh - margin * 2.0f;
    if (panelH < 400.0f)
        panelH = 400.0f;

    L.leftPanel = {margin, margin, sideW, panelH};
    L.centerPanel = {margin * 2.0f + sideW, margin, centerW, panelH};
    L.rightPanel = {margin * 3.0f + sideW + centerW, margin, sideW, panelH};

    float topReserve = 125.0f;
    float slotH = 46.0f;
    float bottomReserve = slotH + 40.0f;

    float availW = L.centerPanel.width - 36.0f;
    float availH = L.centerPanel.height - topReserve - bottomReserve;

    float cellByW = availW / static_cast<float>(COLS);
    float cellByH = availH / static_cast<float>(ROWS);
    float cell = (cellByW < cellByH) ? cellByW : cellByH;
    if (cell < 28.0f)
        cell = 28.0f;
    if (cell > 68.0f)
        cell = 68.0f;

    L.cellW = cell;
    L.cellH = cell;
    float boardW = cell * COLS;
    float boardH = cell * ROWS;

    float boardX = L.centerPanel.x + (L.centerPanel.width - boardW) * 0.5f;
    float boardY = L.centerPanel.y + topReserve + (availH - boardH) * 0.5f;

    L.boardArea = {boardX, boardY, boardW, boardH};
    L.slotY = boardY + boardH + 10.0f;
    L.slotH = slotH;
    return L;
}

static Vector2 GridToScreen(const Layout &L, float row, float col)
{
    float x = L.boardArea.x + col * L.cellW + L.cellW * 0.5f;
    float y = L.boardArea.y + row * L.cellH + L.cellH * 0.5f;
    return {x, y};
}

static Color LerpColor(Color a, Color b, float t)
{
    if (t < 0.0f)
        t = 0.0f;
    if (t > 1.0f)
        t = 1.0f;
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)};
}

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
    if (g_LastEventCode == 0)
        return;

    if (g_LastEventCode == 1)
    {
        PushEvent(logs, TextFormat("Slot +%d pts (Score: %d)", g_LastEventVal, g_Score));
    }
    else if (g_LastEventCode == 2)
    {
        PushEvent(logs, "SPLIT PIN triggered!");
    }
    else if (g_LastEventCode == 3)
    {
        PushEvent(logs, TextFormat("Coin Pin +%d pts!", g_LastEventVal));
    }
    else if (g_LastEventCode == 4)
    {
        if (g_LastEventVal == 1)
            PushEvent(logs, "Upgrade: Slot +2!");
        else if (g_LastEventVal == 2)
            PushEvent(logs, "Upgrade: +1 Split Pin!");
        else if (g_LastEventVal == 3)
            PushEvent(logs, TextFormat("Upgrade: Drop x%d!", g_DropCount));
    }
    else if (g_LastEventCode == 5)
    {
        PushEvent(logs, TextFormat("Need %d pts!", g_LastEventVal));
    }

    Asm_ClearEvent();
}

static void DrawGearIcon(Vector2 center, float radius, Color gearCol, Color holeCol)
{
    // 1. 畫 8 個齒輪外齒（每隔 45 度）
    float toothW = radius * 0.34f;
    float toothH = radius * 2.05f;
    for (int i = 0; i < 4; i++)
    {
        Rectangle rec = {center.x, center.y, toothW, toothH};
        Vector2 origin = {toothW * 0.5f, toothH * 0.5f};
        DrawRectanglePro(rec, origin, i * 45.0f, gearCol);
    }

    // 2. 畫齒輪主體圓盤
    DrawCircleV(center, radius * 0.76f, gearCol);

    // 3. 畫中心鏤空圓孔
    DrawCircleV(center, radius * 0.34f, holeCol);
}

int main()
{
    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "Plinko x86 Logic + Raylib");
    SetExitKey(0); // 停用 ESC 直接關閉視窗，改用來開關設定選單

    // 2. 取得主螢幕解析度，設定為無邊框滿版全螢幕
    int monW = GetMonitorWidth(0);
    int monH = GetMonitorHeight(0);
    SetWindowPosition(0, 0);
    SetWindowSize(monW, monH);

    SetTargetFPS(60);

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

        // 左下角設定按鈕區域（放在左側欄內部左下角）
        Rectangle gearBtn = {L.leftPanel.x + 16.0f, L.leftPanel.y + L.leftPanel.height - 54.0f, 38.0f, 38.0f};

        // 商店按鈕矩形（移到 if/else 外面，讓點擊偵測與繪圖區都能共用）
        Rectangle shopBoxes[3];
        float itemW = L.rightPanel.width - 32.0f;
        for (int s = 0; s < 3; s++)
        {
            shopBoxes[s] = {L.rightPanel.x + 16.0f, L.rightPanel.y + 82.0f + s * 74.0f, itemW, 60.0f};
        }

        // 設定彈窗與內部兩個按鈕的矩形區域
        float modalW = 320.0f;
        float modalH = 220.0f;
        Rectangle modalBox = {(sw - modalW) * 0.5f, (sh - modalH) * 0.5f, modalW, modalH};
        Rectangle btnContinue = {modalBox.x + 30.0f, modalBox.y + 72.0f, modalW - 60.0f, 48.0f};
        Rectangle btnDesktop = {modalBox.x + 30.0f, modalBox.y + 136.0f, modalW - 60.0f, 48.0f};

        // 按 ESC 或點擊左下角齒輪切換設定選單
        if (IsKeyPressed(KEY_ESCAPE))
        {
            showSettings = !showSettings;
        }
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(GetMousePosition(), gearBtn))
        {
            showSettings = !showSettings;
        }

        if (showSettings)
        {
            // 設定選單開啟時，僅偵測 Continue 與 Back to Desktop 點擊
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                Vector2 mp = GetMousePosition();
                if (CheckCollisionPointRec(mp, btnContinue))
                {
                    showSettings = false;
                }
                else if (CheckCollisionPointRec(mp, btnDesktop))
                {
                    quitRequested = true;
                }
            }
        }
        else
        {
            if (IsKeyPressed(KEY_F11))
            {
                isBorderlessFull = !isBorderlessFull;
                int monitor = 0;
                if (isBorderlessFull)
                {
                    SetWindowState(FLAG_WINDOW_UNDECORATED);
                    SetWindowPosition(0, 0);
                    SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor));
                }
                else
                {
                    ClearWindowState(FLAG_WINDOW_UNDECORATED);
                    int winW = 1280;
                    int winH = 800;
                    SetWindowSize(winW, winH);
                    SetWindowPosition((GetMonitorWidth(monitor) - winW) / 2, (GetMonitorHeight(monitor) - winH) / 2);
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
                    if (CheckCollisionPointRec(mp, shopBoxes[s]))
                    {
                        buyChoice = s + 1;
                    }
                }
            }

            if (buyChoice != 0)
            {
                Asm_BuyUpgrade(buyChoice);
                ConsumeAsmEvents(eventLogs);
            }

            for (int i = 0; i < MAX_BALLS; i++)
            {
                if (g_Balls[i].active)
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
                    if (!g_Balls[i].active && ballVis[i].wasActive)
                    {
                        ballVis[i].wasActive = false;
                        ballVis[i].exitTimer = EXIT_DURATION;

                        // 直接讀取組語結算時寫入的最終落點欄位，而非彈跳前的舊欄位
                        int landedCol = g_Balls[i].curr_col;
                        ballVis[i].lastCurrCol = landedCol;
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
            for (int i = 0; i < MAX_BALLS; i++)
            {
                if (ballVis[i].exitTimer > 0.0f)
                {
                    ballVis[i].exitTimer -= dt;
                    if (ballVis[i].exitTimer < 0.0f)
                        ballVis[i].exitTimer = 0.0f;
                }
            }
        }

        float alpha = stepTimer / STEP_INTERVAL;
        if (alpha < 0.0f)
            alpha = 0.0f;
        if (alpha > 1.0f)
            alpha = 1.0f;

        BeginDrawing();
        if (hasBg)
        {
            Rectangle src = {0.0f, 0.0f, static_cast<float>(bgTex.width), static_cast<float>(bgTex.height)};
            Rectangle dst = {0.0f, 0.0f, static_cast<float>(sw), static_cast<float>(sh)};
            DrawTexturePro(bgTex, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        }
        else
        {
            ClearBackground(Color{18, 21, 30, 255});
        }

        // 左欄：事件欄
        DrawRectangleRec(L.leftPanel, Color{16, 20, 32, 215});
        DrawRectangleLinesEx(L.leftPanel, 2.0f, Color{80, 95, 130, 255});
        DrawText("EVENTS", static_cast<int>(L.leftPanel.x + 16), static_cast<int>(L.leftPanel.y + 14), 22, SKYBLUE);

        float logY = L.leftPanel.y + 52.0f;
        for (size_t k = 0; k < eventLogs.size(); k++)
        {
            if (logY > L.leftPanel.y + L.leftPanel.height - 72.0f) // 預留底部給設定按鈕
                break;
            Color c = (k == 0) ? RAYWHITE : Color{170, 180, 200, 220};
            DrawText(eventLogs[k].c_str(), static_cast<int>(L.leftPanel.x + 16), static_cast<int>(logY), 16, c);
            logY += 24.0f;
        }

        // 繪製左下角設定按鈕與齒輪圖示
        bool gearHover = CheckCollisionPointRec(GetMousePosition(), gearBtn);
        Color gearBtnBg = gearHover ? Color{45, 58, 86, 245} : Color{28, 35, 54, 235};
        Color gearBtnBorder = gearHover ? GOLD : Color{95, 110, 145, 255};
        DrawRectangleRec(gearBtn, gearBtnBg);
        DrawRectangleLinesEx(gearBtn, 2.0f, gearBtnBorder);
        DrawGearIcon(
            {gearBtn.x + gearBtn.width * 0.5f, gearBtn.y + gearBtn.height * 0.5f},
            11.0f,
            gearHover ? GOLD : LIGHTGRAY,
            gearBtnBg);

        // 中欄：彈珠台主面板
        DrawRectangleRec(L.centerPanel, Color{20, 24, 38, 205});
        DrawRectangleLinesEx(L.centerPanel, 2.0f, Color{95, 110, 145, 255});

        int hudX = static_cast<int>(L.centerPanel.x + 20);
        int hudY = static_cast<int>(L.centerPanel.y + 14);
        DrawText(TextFormat("SCORE: %d", g_Score), hudX, hudY, 28, GOLD);
        DrawText(TextFormat("BALLS: %d / %d  |  DROP: x%d", g_ActiveBalls, MAX_BALLS, g_DropCount), hudX, hudY + 34, 18, RAYWHITE);
        DrawText("Cyan=Split Pin  |  Gold=Coin Pin  |  SPACE: Drop  |  F11: Fullscreen", hudX, hudY + 58, 15, LIGHTGRAY);

        Vector2 aimPos = GridToScreen(L, -0.55f, static_cast<float>(spawnCol));
        float ballRadius = L.cellW * 0.17f;
        if (ballRadius < 6.0f)
            ballRadius = 6.0f;
        DrawCircleV(aimPos, ballRadius * 1.1f, SKYBLUE);

        float pinRadius = L.cellW * 0.10f;
        if (pinRadius < 3.5f)
            pinRadius = 3.5f;
        for (int r = 0; r < ROWS; r++)
        {
            for (int c = 0; c < COLS; c++)
            {
                float offsetCol = (r % 2 == 1) ? 0.25f : -0.25f;
                Vector2 p = GridToScreen(L, static_cast<float>(r), static_cast<float>(c) + offsetCol);
                int pinType = g_BoardPins[r * COLS + c];

                if (pinType == PIN_SPLIT)
                {
                    DrawCircleV(p, pinRadius * 1.35f, SKYBLUE);
                    DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y), pinRadius * 1.35f, WHITE);
                }
                else if (pinType == PIN_COIN)
                {
                    DrawCircleV(p, pinRadius * 1.25f, GOLD);
                }
                else
                {
                    DrawCircleV(p, pinRadius, LIGHTGRAY);
                }
            }
        }

        // 底部得分槽
        for (int c = 0; c < COLS; c++)
        {
            float x = L.boardArea.x + c * L.cellW + 3.0f;
            float w = L.cellW - 6.0f;
            float flashRatio = slotFlash[c] / 0.45f;
            if (flashRatio < 0.0f)
                flashRatio = 0.0f;
            if (flashRatio > 1.0f)
                flashRatio = 1.0f;

            Color baseFill = Color{42, 49, 68, 240};
            Color litFill = Color{255, 215, 70, 255};
            Color fillCol = LerpColor(baseFill, litFill, flashRatio);

            Color baseBorder = Color{110, 120, 145, 255};
            Color litBorder = WHITE;
            Color borderCol = LerpColor(baseBorder, litBorder, flashRatio);

            DrawRectangleRec({x, L.slotY, w, L.slotH}, fillCol);
            DrawRectangleLinesEx({x, L.slotY, w, L.slotH}, 2.0f + flashRatio * 1.5f, borderCol);

            const char *label = TextFormat("%d", g_SlotValues[c]);
            int fontSize = static_cast<int>(L.slotH * 0.38f);
            if (fontSize < 13)
                fontSize = 13;
            if (fontSize > 22)
                fontSize = 22;
            int textW = MeasureText(label, fontSize);
            Color textCol = (flashRatio > 0.4f) ? BLACK : YELLOW;
            DrawText(label, static_cast<int>(x + (w - textW) * 0.5f), static_cast<int>(L.slotY + (L.slotH - fontSize) * 0.5f), fontSize, textCol);
        }

        // 存活彈珠
        for (int i = 0; i < MAX_BALLS; i++)
        {
            if (!g_Balls[i].active)
                continue;

            float interpRow = static_cast<float>(g_Balls[i].prev_row) +
                              (static_cast<float>(g_Balls[i].curr_row) - static_cast<float>(g_Balls[i].prev_row)) * alpha;
            float interpCol = static_cast<float>(g_Balls[i].prev_col) +
                              (static_cast<float>(g_Balls[i].curr_col) - static_cast<float>(g_Balls[i].prev_col)) * alpha;

            Vector2 pos = GridToScreen(L, interpRow, interpCol);
            float arc = -std::sin(alpha * 3.14159265f) * (L.cellH * 0.11f);
            pos.y += arc;

            DrawCircleV(pos, ballRadius, ORANGE);
            DrawCircleLines(static_cast<int>(pos.x), static_cast<int>(pos.y), ballRadius, WHITE);
        }

        // 掉槽後多掉一段再消失
        for (int i = 0; i < MAX_BALLS; i++)
        {
            if (ballVis[i].exitTimer <= 0.0f)
                continue;

            float progress = 1.0f - (ballVis[i].exitTimer / EXIT_DURATION);
            if (progress < 0.0f)
                progress = 0.0f;
            if (progress > 1.0f)
                progress = 1.0f;

            Vector2 startPos = GridToScreen(L, static_cast<float>(ROWS) - 0.15f, static_cast<float>(ballVis[i].lastCurrCol));
            Vector2 pos = {
                startPos.x,
                startPos.y + progress * (L.cellH * 0.75f)};
            float r = ballRadius * (1.0f - 0.45f * progress);
            unsigned char alphaByte = static_cast<unsigned char>(255.0f * (1.0f - progress));

            DrawCircleV(pos, r, Color{255, 140, 20, alphaByte});
            DrawCircleLines(static_cast<int>(pos.x), static_cast<int>(pos.y), r, Color{255, 255, 255, alphaByte});
        }

        // 右欄：商店面板
        DrawRectangleRec(L.rightPanel, Color{16, 20, 32, 215});
        DrawRectangleLinesEx(L.rightPanel, 2.0f, Color{80, 95, 130, 255});
        DrawText("SHOP", static_cast<int>(L.rightPanel.x + 16), static_cast<int>(L.rightPanel.y + 14), 22, GOLD);
        DrawText("Click or press 1 / 2 / 3", static_cast<int>(L.rightPanel.x + 16), static_cast<int>(L.rightPanel.y + 44), 15, LIGHTGRAY);

        const char *names[3] = {
            "[1] Slot +2",
            "[2] +1 Split Pin",
            "[3] Drop +1 Ball"};

        for (int s = 0; s < 3; s++)
        {
            bool canAfford = (g_Score >= g_ShopCosts[s]);
            Color boxCol = canAfford ? Color{36, 48, 72, 235} : Color{28, 30, 38, 200};
            Color borderCol = canAfford ? GOLD : Color{85, 90, 105, 255};

            DrawRectangleRec(shopBoxes[s], boxCol);
            DrawRectangleLinesEx(shopBoxes[s], 2.0f, borderCol);

            DrawText(names[s], static_cast<int>(shopBoxes[s].x + 12), static_cast<int>(shopBoxes[s].y + 10), 16, RAYWHITE);
            DrawText(TextFormat("Cost: %d", g_ShopCosts[s]), static_cast<int>(shopBoxes[s].x + 12), static_cast<int>(shopBoxes[s].y + 34), 15, canAfford ? GOLD : LIGHTGRAY);
        }

        // 設定選單彈出視窗（最上層繪製）
        if (showSettings)
        {
            DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 165});
            DrawRectangleRec(modalBox, Color{22, 27, 42, 250});
            DrawRectangleLinesEx(modalBox, 2.5f, GOLD);

            const char *title = "SETTINGS";
            int titleW = MeasureText(title, 24);
            DrawText(title, static_cast<int>(modalBox.x + (modalW - titleW) * 0.5f), static_cast<int>(modalBox.y + 22.0f), 24, GOLD);

            Vector2 mp = GetMousePosition();

            // Continue 按鈕
            bool hoverCont = CheckCollisionPointRec(mp, btnContinue);
            DrawRectangleRec(btnContinue, hoverCont ? Color{48, 66, 98, 255} : Color{34, 44, 68, 255});
            DrawRectangleLinesEx(btnContinue, 2.0f, hoverCont ? SKYBLUE : Color{110, 125, 160, 255});
            const char *txtCont = "Continue";
            int contW = MeasureText(txtCont, 20);
            DrawText(txtCont, static_cast<int>(btnContinue.x + (btnContinue.width - contW) * 0.5f), static_cast<int>(btnContinue.y + 14.0f), 20, RAYWHITE);

            // Back to Desktop 按鈕
            bool hoverDesk = CheckCollisionPointRec(mp, btnDesktop);
            DrawRectangleRec(btnDesktop, hoverDesk ? Color{110, 42, 48, 255} : Color{72, 32, 38, 255});
            DrawRectangleLinesEx(btnDesktop, 2.0f, hoverDesk ? RED : Color{160, 90, 95, 255});
            const char *txtDesk = "Back to Desktop";
            int deskW = MeasureText(txtDesk, 20);
            DrawText(txtDesk, static_cast<int>(btnDesktop.x + (btnDesktop.width - deskW) * 0.5f), static_cast<int>(btnDesktop.y + 14.0f), 20, RAYWHITE);
        }

        EndDrawing();
    }

    if (hasBg)
    {
        UnloadTexture(bgTex);
    }
    CloseWindow();
    return 0;
}