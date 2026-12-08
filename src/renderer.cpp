#include "game_types.h"
#include "asm_bridge.h"
#include <cmath>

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

// 【新增】統一封裝自訂字型繪製（帶 1.5f 電玩字距）
static void DrawGameText(Font font, const char *text, float x, float y, float fontSize, Color color)
{
    DrawTextEx(font, text, {x, y}, fontSize, 1.5f, color);
}

// 【新增】統一計算自訂字型寬度（用於置中對齊）
static float MeasureGameTextW(Font font, const char *text, float fontSize)
{
    return MeasureTextEx(font, text, fontSize, 1.5f).x;
}

static void DrawGearIcon(Vector2 center, float radius, Color gearCol, Color holeCol)
{
    float toothW = radius * 0.34f;
    float toothH = radius * 2.05f;
    for (int i = 0; i < 4; i++)
    {
        Rectangle rec = {center.x, center.y, toothW, toothH};
        Vector2 origin = {toothW * 0.5f, toothH * 0.5f};
        DrawRectanglePro(rec, origin, i * 45.0f, gearCol);
    }
    DrawCircleV(center, radius * 0.76f, gearCol);
    DrawCircleV(center, radius * 0.34f, holeCol);
}

Layout ComputeLayout(int sw, int sh)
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

void RenderGameFrame(
    int sw, int sh,
    const Layout &L,
    const UIState &ui,
    bool hasBg, Texture2D bgTex,
    const std::vector<std::string> &eventLogs,
    const float slotFlash[COLS],
    const DropVisual ballVis[MAX_BALLS])
{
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
    DrawGameText(ui.font, "EVENTS", L.leftPanel.x + 16.0f, L.leftPanel.y + 14.0f, 24.0f, SKYBLUE);

    float logY = L.leftPanel.y + 52.0f;
    for (size_t k = 0; k < eventLogs.size(); k++)
    {
        if (logY > L.leftPanel.y + L.leftPanel.height - 72.0f)
            break;
        Color c = (k == 0) ? RAYWHITE : Color{170, 180, 200, 220};
        DrawGameText(ui.font, eventLogs[k].c_str(), L.leftPanel.x + 16.0f, logY, 16.0f, c);
        logY += 24.0f;
    }

    // 左下角設定齒輪按鈕
    Vector2 mp = GetMousePosition();
    bool gearHover = CheckCollisionPointRec(mp, ui.gearBtn);
    Color gearBtnBg = gearHover ? Color{45, 58, 86, 245} : Color{28, 35, 54, 235};
    Color gearBtnBorder = gearHover ? GOLD : Color{95, 110, 145, 255};
    DrawRectangleRec(ui.gearBtn, gearBtnBg);
    DrawRectangleLinesEx(ui.gearBtn, 2.0f, gearBtnBorder);
    DrawGearIcon(
        {ui.gearBtn.x + ui.gearBtn.width * 0.5f, ui.gearBtn.y + ui.gearBtn.height * 0.5f},
        11.0f,
        gearHover ? GOLD : LIGHTGRAY,
        gearBtnBg);

    // 中欄：彈珠台主面板
    DrawRectangleRec(L.centerPanel, Color{20, 24, 38, 205});
    DrawRectangleLinesEx(L.centerPanel, 2.0f, Color{95, 110, 145, 255});

    float hudX = L.centerPanel.x + 20.0f;
    float hudY = L.centerPanel.y + 14.0f;
    DrawGameText(ui.font, TextFormat("SCORE: %d", g_Score), hudX, hudY, 30.0f, GOLD);
    DrawGameText(ui.font, TextFormat("BALLS: %d / %d  |  DROP: x%d", g_ActiveBalls, MAX_BALLS, g_DropCount), hudX, hudY + 34.0f, 18.0f, RAYWHITE);
    DrawGameText(ui.font, "Cyan=Split Pin  |  Gold=Coin Pin  |  SPACE: Drop  |  F11: Window", hudX, hudY + 58.0f, 15.0f, LIGHTGRAY);

    Vector2 aimPos = GridToScreen(L, -0.55f, static_cast<float>(ui.spawnCol));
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

        Color fillCol = LerpColor(Color{42, 49, 68, 240}, Color{255, 215, 70, 255}, flashRatio);
        Color borderCol = LerpColor(Color{110, 120, 145, 255}, WHITE, flashRatio);

        DrawRectangleRec({x, L.slotY, w, L.slotH}, fillCol);
        DrawRectangleLinesEx({x, L.slotY, w, L.slotH}, 2.0f + flashRatio * 1.5f, borderCol);

        const char *label = TextFormat("%d", g_SlotValues[c]);
        float fontSize = L.slotH * 0.42f;
        if (fontSize < 14.0f)
            fontSize = 14.0f;
        if (fontSize > 23.0f)
            fontSize = 23.0f;
        float textW = MeasureGameTextW(ui.font, label, fontSize);
        Color textCol = (flashRatio > 0.4f) ? BLACK : YELLOW;
        DrawGameText(ui.font, label, x + (w - textW) * 0.5f, L.slotY + (L.slotH - fontSize) * 0.5f, fontSize, textCol);
    }

    // 存活彈珠
    for (int i = 0; i < MAX_BALLS; i++)
    {
        if (g_Balls[i].active == 0)
            continue;

        float interpRow = static_cast<float>(g_Balls[i].prev_row) +
                          (static_cast<float>(g_Balls[i].curr_row) - static_cast<float>(g_Balls[i].prev_row)) * ui.alpha;
        float interpCol = static_cast<float>(g_Balls[i].prev_col) +
                          (static_cast<float>(g_Balls[i].curr_col) - static_cast<float>(g_Balls[i].prev_col)) * ui.alpha;

        Vector2 pos = GridToScreen(L, interpRow, interpCol);
        float arc = -std::sin(ui.alpha * 3.14159265f) * (L.cellH * 0.11f);
        pos.y += arc;

        DrawCircleV(pos, ballRadius, ORANGE);
        DrawCircleLines(static_cast<int>(pos.x), static_cast<int>(pos.y), ballRadius, WHITE);
    }

    // 掉槽後淡出動畫
    for (int i = 0; i < MAX_BALLS; i++)
    {
        if (ballVis[i].exitTimer <= 0.0f)
            continue;

        float progress = 1.0f - (ballVis[i].exitTimer / ui.exitDuration);
        if (progress < 0.0f)
            progress = 0.0f;
        if (progress > 1.0f)
            progress = 1.0f;

        Vector2 startPos = GridToScreen(L, static_cast<float>(ROWS) - 0.15f, static_cast<float>(ballVis[i].lastCurrCol));
        Vector2 pos = {startPos.x, startPos.y + progress * (L.cellH * 0.75f)};
        float r = ballRadius * (1.0f - 0.45f * progress);
        unsigned char alphaByte = static_cast<unsigned char>(255.0f * (1.0f - progress));

        DrawCircleV(pos, r, Color{255, 140, 20, alphaByte});
        DrawCircleLines(static_cast<int>(pos.x), static_cast<int>(pos.y), r, Color{255, 255, 255, alphaByte});
    }

    // 右欄：商店面板
    DrawRectangleRec(L.rightPanel, Color{16, 20, 32, 215});
    DrawRectangleLinesEx(L.rightPanel, 2.0f, Color{80, 95, 130, 255});
    DrawGameText(ui.font, "SHOP", L.rightPanel.x + 16.0f, L.rightPanel.y + 14.0f, 24.0f, GOLD);
    DrawGameText(ui.font, "Click or press 1 / 2 / 3", L.rightPanel.x + 16.0f, L.rightPanel.y + 44.0f, 15.0f, LIGHTGRAY);

    const char *names[3] = {
        "[1] Slot +2",
        "[2] +1 Split Pin",
        "[3] Drop +1 Ball"};

    for (int s = 0; s < 3; s++)
    {
        bool canAfford = (g_Score >= g_ShopCosts[s]);
        Color boxCol = canAfford ? Color{36, 48, 72, 235} : Color{28, 30, 38, 200};
        Color borderCol = canAfford ? GOLD : Color{85, 90, 105, 255};

        DrawRectangleRec(ui.shopBoxes[s], boxCol);
        DrawRectangleLinesEx(ui.shopBoxes[s], 2.0f, borderCol);

        DrawGameText(ui.font, names[s], ui.shopBoxes[s].x + 12.0f, ui.shopBoxes[s].y + 10.0f, 17.0f, RAYWHITE);
        DrawGameText(ui.font, TextFormat("Cost: %d", g_ShopCosts[s]), ui.shopBoxes[s].x + 12.0f, ui.shopBoxes[s].y + 34.0f, 15.0f, canAfford ? GOLD : LIGHTGRAY);
    }

    // 設定彈窗（最上層）
    if (ui.showSettings)
    {
        DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 165});
        DrawRectangleRec(ui.modalBox, Color{22, 27, 42, 250});
        DrawRectangleLinesEx(ui.modalBox, 2.5f, GOLD);

        const char *title = "SETTINGS";
        float titleW = MeasureGameTextW(ui.font, title, 26.0f);
        DrawGameText(ui.font, title, ui.modalBox.x + (ui.modalBox.width - titleW) * 0.5f, ui.modalBox.y + 22.0f, 26.0f, GOLD);

        bool hoverCont = CheckCollisionPointRec(mp, ui.btnContinue);
        DrawRectangleRec(ui.btnContinue, hoverCont ? Color{48, 66, 98, 255} : Color{34, 44, 68, 255});
        DrawRectangleLinesEx(ui.btnContinue, 2.0f, hoverCont ? SKYBLUE : Color{110, 125, 160, 255});
        const char *txtCont = "Continue";
        float contW = MeasureGameTextW(ui.font, txtCont, 20.0f);
        DrawGameText(ui.font, txtCont, ui.btnContinue.x + (ui.btnContinue.width - contW) * 0.5f, ui.btnContinue.y + 14.0f, 20.0f, RAYWHITE);

        bool hoverDesk = CheckCollisionPointRec(mp, ui.btnDesktop);
        DrawRectangleRec(ui.btnDesktop, hoverDesk ? Color{110, 42, 48, 255} : Color{72, 32, 38, 255});
        DrawRectangleLinesEx(ui.btnDesktop, 2.0f, hoverDesk ? RED : Color{160, 90, 95, 255});
        const char *txtDesk = "Back to Desktop";
        float deskW = MeasureGameTextW(ui.font, txtDesk, 20.0f);
        DrawGameText(ui.font, txtDesk, ui.btnDesktop.x + (ui.btnDesktop.width - deskW) * 0.5f, ui.btnDesktop.y + 14.0f, 20.0f, RAYWHITE);
    }

    EndDrawing();
}