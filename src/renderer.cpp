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

// 繪製具備立體底座厚度的電玩鍵帽徽章
static void DrawKeyCap(Font font, const char *keyText, float x, float y, float w, float h, Color accentCol)
{
    // 1. 鍵帽底部立體陰影層
    DrawRectangleRec({x, y + 2.0f, w, h}, Color{10, 13, 22, 255});
    // 2. 鍵帽主體面
    DrawRectangleRec({x, y, w, h - 1.0f}, Color{36, 45, 68, 255});
    DrawRectangleLinesEx({x, y, w, h - 1.0f}, 1.2f, accentCol);

    float fontSize = 12.0f;
    float tw = MeasureGameTextW(font, keyText, fontSize);
    DrawGameText(font, keyText, x + (w - tw) * 0.5f, y + (h - fontSize) * 0.5f - 1.0f, fontSize, RAYWHITE);
}

// 繪製左側欄中下部的「事件圖案預留格」與「操作教學卡」
static void DrawLeftSidebarExtras(const Layout &L, const UIState &ui)
{
    Color cardBg = Color{12, 16, 26, 225};
    Color cardBorder = Color{62, 76, 108, 220};

    // =========================================================
    // 1. 事件／關卡圖案預留空間格 (L.eventArtBox)
    // =========================================================
    DrawRectangleRec(L.eventArtBox, cardBg);
    DrawRectangleLinesEx(L.eventArtBox, 1.5f, cardBorder);

    DrawGameText(ui.font, "EVENT EMBLEM", L.eventArtBox.x + 10.0f, L.eventArtBox.y + 8.0f, 13.0f, SKYBLUE);

    // 預留貼圖畫布區域（內縮保留標題列空間）
    Rectangle canvas = {
        L.eventArtBox.x + 12.0f,
        L.eventArtBox.y + 28.0f,
        L.eventArtBox.width - 24.0f,
        L.eventArtBox.height - 38.0f};

    // 四角取景框線 (Viewfinder Corner Brackets)
    float brk = 10.0f;
    Color brkCol = Color{95, 135, 185, 190};
    // 左上
    DrawLineEx({canvas.x, canvas.y}, {canvas.x + brk, canvas.y}, 2.0f, brkCol);
    DrawLineEx({canvas.x, canvas.y}, {canvas.x, canvas.y + brk}, 2.0f, brkCol);
    // 右上
    DrawLineEx({canvas.x + canvas.width - brk, canvas.y}, {canvas.x + canvas.width, canvas.y}, 2.0f, brkCol);
    DrawLineEx({canvas.x + canvas.width, canvas.y}, {canvas.x + canvas.width, canvas.y + brk}, 2.0f, brkCol);
    // 左下
    DrawLineEx({canvas.x, canvas.y + canvas.height - brk}, {canvas.x, canvas.y + canvas.height}, 2.0f, brkCol);
    DrawLineEx({canvas.x, canvas.y + canvas.height}, {canvas.x + brk, canvas.y + canvas.height}, 2.0f, brkCol);
    // 右下
    DrawLineEx({canvas.x + canvas.width - brk, canvas.y + canvas.height}, {canvas.x + canvas.width, canvas.y + canvas.height}, 2.0f, brkCol);
    DrawLineEx({canvas.x + canvas.width, canvas.y + canvas.height - brk}, {canvas.x + canvas.width, canvas.y + canvas.height}, 2.0f, brkCol);

    // 中心徽章佔位幾何輪廓與浮水印
    Vector2 c = {canvas.x + canvas.width * 0.5f, canvas.y + canvas.height * 0.5f};
    float r = (canvas.height < canvas.width ? canvas.height : canvas.width) * 0.28f;
    if (r > 12.0f)
    {
        Color polyCol = Color{70, 88, 122, 160};
        DrawLineEx({c.x, c.y - r}, {c.x + r, c.y}, 1.5f, polyCol);
        DrawLineEx({c.x + r, c.y}, {c.x, c.y + r}, 1.5f, polyCol);
        DrawLineEx({c.x, c.y + r}, {c.x - r, c.y}, 1.5f, polyCol);
        DrawLineEx({c.x - r, c.y}, {c.x, c.y - r}, 1.5f, polyCol);
    }
    const char *slotHint = "STAGE ART SLOT";
    float hintW = MeasureGameTextW(ui.font, slotHint, 12.0f);
    DrawGameText(ui.font, slotHint, c.x - hintW * 0.5f, c.y - 6.0f, 12.0f, Color{110, 125, 155, 190});

    // =========================================================
    // 2. 操作教學卡片區 (L.controlsBox)
    // =========================================================
    DrawRectangleRec(L.controlsBox, cardBg);
    DrawRectangleLinesEx(L.controlsBox, 1.5f, cardBorder);

    DrawGameText(ui.font, "CONTROLS", L.controlsBox.x + 10.0f, L.controlsBox.y + 8.0f, 13.0f, GOLD);

    float rowX = L.controlsBox.x + 10.0f;
    float rowY = L.controlsBox.y + 30.0f;
    float rowStep = 25.0f;
    float keyH = 20.0f;
    Color textCol = Color{205, 215, 235, 240};

    // 第 1 列：左右控制方向
    DrawKeyCap(ui.font, "<", rowX, rowY, 22.0f, keyH, SKYBLUE);
    DrawKeyCap(ui.font, ">", rowX + 26.0f, rowY, 22.0f, keyH, SKYBLUE);
    DrawGameText(ui.font, "Move Dropper", rowX + 58.0f, rowY + 3.0f, 13.5f, textCol);

    // 第 2 列：空白鍵放球與連發
    rowY += rowStep;
    DrawKeyCap(ui.font, "SPACE", rowX, rowY, 52.0f, keyH, GOLD);
    DrawGameText(ui.font, "Drop (Hold: Auto)", rowX + 60.0f, rowY + 3.0f, 13.5f, textCol);

    // 第 3 列：滑鼠與數字鍵選購
    rowY += rowStep;
    DrawKeyCap(ui.font, "MOUSE", rowX, rowY, 52.0f, keyH, SKYBLUE);
    DrawGameText(ui.font, "Shop / Select", rowX + 60.0f, rowY + 3.0f, 13.5f, textCol);

    // 第 4 列：重置與選單
    rowY += rowStep;
    DrawKeyCap(ui.font, "R", rowX, rowY, 22.0f, keyH, Color{130, 145, 180, 255});
    DrawKeyCap(ui.font, "ESC", rowX + 26.0f, rowY, 32.0f, keyH, Color{130, 145, 180, 255});
    DrawGameText(ui.font, "Reset / Pause", rowX + 66.0f, rowY + 3.0f, 13.5f, textCol);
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
    // 【新增】左側欄底部三層比例計算（由下往上堆疊：設定按鈕 -> 操作教學 -> 事件圖案格）
    float leftInnerX = L.leftPanel.x + 14.0f;
    float leftInnerW = L.leftPanel.width - 28.0f;
    float gap = 10.0f;

    float gearSize = 36.0f;
    float gearY = L.leftPanel.y + L.leftPanel.height - 14.0f - gearSize;
    L.gearBtn = {leftInnerX, gearY, gearSize, gearSize};

    float controlsH = 134.0f;
    float controlsY = gearY - gap - controlsH;
    L.controlsBox = {leftInnerX, controlsY, leftInnerW, controlsH};

    float artH = L.leftPanel.height * 0.17f;
    if (artH < 108.0f)
        artH = 108.0f;
    if (artH > 165.0f)
        artH = 165.0f;
    float artY = controlsY - gap - artH;
    L.eventArtBox = {leftInnerX, artY, leftInnerW, artH};
    return L;
}

void RenderGameFrame(
    int sw, int sh,
    const Layout &L,
    const UIState &ui,
    bool hasBg, Texture2D bgTex,
    const std::vector<std::string> &eventLogs,
    const float slotFlash[COLS],
    const std::vector<ExitEffect> &exitEffects)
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

    float logY = L.leftPanel.y + 50.0f;
    float maxLogY = L.eventArtBox.y - 26.0f;
    for (size_t k = 0; k < eventLogs.size(); k++)
    {
        if (logY > maxLogY)
            break;
        Color c = (k == 0) ? RAYWHITE : Color{170, 180, 200, 220};
        DrawGameText(ui.font, eventLogs[k].c_str(), L.leftPanel.x + 16.0f, logY, 15.5f, c);
        logY += 23.0f;
    }

    // 【檢查這裡】必須有這一行，事件圖案預留格與操作教學卡才會畫出來
    DrawLeftSidebarExtras(L, ui);

    // 左下角設定齒輪按鈕與右側文字標籤
    Vector2 mp = GetMousePosition();
    bool gearHover = CheckCollisionPointRec(mp, ui.gearBtn);
    Color gearBtnBg = gearHover ? Color{45, 58, 86, 245} : Color{28, 35, 54, 235};
    Color gearBtnBorder = gearHover ? GOLD : Color{95, 110, 145, 255};
    DrawRectangleRec(ui.gearBtn, gearBtnBg);
    DrawRectangleLinesEx(ui.gearBtn, 2.0f, gearBtnBorder);
    DrawGearIcon(
        {ui.gearBtn.x + ui.gearBtn.width * 0.5f, ui.gearBtn.y + ui.gearBtn.height * 0.5f},
        10.5f,
        gearHover ? GOLD : LIGHTGRAY,
        gearBtnBg);
    DrawGameText(
        ui.font,
        "SETTINGS",
        ui.gearBtn.x + ui.gearBtn.width + 10.0f,
        ui.gearBtn.y + (ui.gearBtn.height - 14.0f) * 0.5f,
        14.0f,
        gearHover ? GOLD : Color{150, 165, 195, 220});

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

    // 掉槽滑入與淡出動畫（從最後一排釘子平滑滑入目標得分槽）
    for (size_t i = 0; i < exitEffects.size(); i++)
    {
        float progress = 1.0f - (exitEffects[i].timer / ui.exitDuration);
        if (progress < 0.0f)
            progress = 0.0f;
        if (progress > 1.0f)
            progress = 1.0f;

        float interpRow = static_cast<float>(ROWS - 1) + progress * 1.45f;
        float interpCol = static_cast<float>(exitEffects[i].startCol) +
                          (static_cast<float>(exitEffects[i].endCol) - static_cast<float>(exitEffects[i].startCol)) * progress;

        Vector2 pos = GridToScreen(L, interpRow, interpCol);
        float r = ballRadius * (1.0f - 0.35f * progress);
        unsigned char alphaByte = static_cast<unsigned char>(255.0f * (1.0f - progress * 0.85f));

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