#include "game_types.h"
#include "asm_bridge.h"
#include <cmath>

extern "C" int g_CoinCycleTimer;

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

static void DrawGameText(Font font, const char *text, float x, float y, float fontSize, Color color)
{
    DrawTextEx(font, text, {x, y}, fontSize, 1.5f, color);
}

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

static void DrawKeyCap(Font font, const char *keyText, float x, float y, float w, float h, Color accentCol)
{
    DrawRectangleRec({x, y + 2.0f, w, h}, Color{10, 13, 22, 255});
    DrawRectangleRec({x, y, w, h - 1.0f}, Color{36, 45, 68, 255});
    DrawRectangleLinesEx({x, y, w, h - 1.0f}, 1.2f, accentCol);

    float fontSize = 12.0f;
    float tw = MeasureGameTextW(font, keyText, fontSize);
    DrawGameText(font, keyText, x + (w - tw) * 0.5f, y + (h - fontSize) * 0.5f - 1.0f, fontSize, RAYWHITE);
}

// 繪製愛心 HP 圖示
static void DrawHeartIcon(float cx, float cy, float size, bool filled)
{
    Color fillCol = filled ? Color{235, 64, 82, 255} : Color{45, 50, 65, 220};
    Color borderCol = filled ? Color{255, 160, 175, 255} : Color{95, 105, 130, 220};

    float r = size * 0.28f;
    DrawCircleV({cx - r * 0.85f, cy - r * 0.3f}, r, fillCol);
    DrawCircleV({cx + r * 0.85f, cy - r * 0.3f}, r, fillCol);
    DrawTriangle(
        {cx - size * 0.54f, cy - r * 0.05f},
        {cx, cy + size * 0.55f},
        {cx + size * 0.54f, cy - r * 0.05f},
        fillCol);
    DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy + size * 0.05f), size * 0.58f, borderCol);
}

// 繪製右側欄下方的角色進化成長卡片（依 g_EatCount 變換 7 階段豐富外觀）
static void DrawEvolutionPetCard(const Layout &L, const UIState &ui)
{
    DrawRectangleRec(L.petBox, Color{12, 16, 26, 230});
    DrawRectangleLinesEx(L.petBox, 1.5f, Color{85, 105, 145, 240});

    const int thresholds[7] = {0, 2, 4, 7, 10, 14, 18};
    const char *stageNames[7] = {
        "STG 1: KIMACHI",
        "STG 2: SAKKUKKU",
        "STG 3: HEURIMONG",
        "STG 4: ZUHARONG",
        "STG 5: HONGPPIPPI",
        "STG 6: FIM'S CLUB",
        "STG 7: CHAEWON"};
    Color stageCols[7] = {
        SKYBLUE,
        Color{120, 235, 160, 255},
        Color{80, 230, 145, 255},
        Color{255, 165, 75, 255},
        Color{190, 110, 255, 255},
        Color{255, 95, 130, 255},
        GOLD};

    int stage = 0;
    for (int i = 6; i >= 0; i--)
    {
        if (g_EatCount >= thresholds[i])
        {
            stage = i;
            break;
        }
    }

    const char *stageName = stageNames[stage];
    Color auraCol = stageCols[stage];
    float t = static_cast<float>(GetTime());
    float pulse = std::sin(t * 3.5f) * 2.5f;
    float bob = std::sin(t * 4.2f) * 2.5f;

    // 週期性眨眼（每約 3.2 秒眨眼一次）
    float blinkCycle = std::fmod(t, 3.2f);
    bool isBlinking = (blinkCycle > 3.05f);

    DrawGameText(ui.font, "COMPANION", L.petBox.x + 12.0f, L.petBox.y + 8.0f, 14.0f, auraCol);
    const char *eatBadge = TextFormat("EAT: %d", g_EatCount);
    float badgeW = MeasureGameTextW(ui.font, eatBadge, 13.0f);
    DrawGameText(ui.font, eatBadge, L.petBox.x + L.petBox.width - badgeW - 12.0f, L.petBox.y + 9.0f, 13.0f, GOLD);

    // 角色展示舞台中心
    float cx = L.petBox.x + L.petBox.width * 0.5f;
    float cy = L.petBox.y + L.petBox.height * 0.49f + bob;

    // 底座陰影與背景光環
    DrawEllipse(static_cast<int>(cx), static_cast<int>(cy + 27.0f - bob), 26.0f, 5.0f, Color{0, 0, 0, 110});
    DrawCircleV({cx, cy}, 33.0f + pulse, Color{auraCol.r, auraCol.g, auraCol.b, 32});
    DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), 33.0f + pulse, Color{auraCol.r, auraCol.g, auraCol.b, 145});

    if (stage >= 0 && stage < MAX_PET_STAGES && ui.hasPetTex[stage])
    {
        Texture2D pTex = ui.petTex[stage];
        float texW = static_cast<float>(pTex.width);
        float texH = static_cast<float>(pTex.height);
        Rectangle src = {0.0f, 0.0f, texW, texH};

        float scaleBounce = 1.0f + std::sin(t * 4.5f) * 0.04f;
        float maxW = L.petBox.width - 36.0f;
        float baseSize = 155.0f;
        if (baseSize > maxW)
        {
            baseSize = maxW;
        }
        baseSize *= scaleBounce;

        float drawW = baseSize;
        float drawH = baseSize;
        if (texW > 0.0f && texH > 0.0f)
        {
            float aspect = texW / texH;
            if (aspect > 1.0f)
            {
                drawH = drawW / aspect;
            }
            else if (aspect < 1.0f)
            {
                drawW = drawH * aspect;
            }
        }

        Rectangle dst = {cx - drawW * 0.5f, cy - drawH * 0.5f, drawW, drawH};
        DrawTexturePro(pTex, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
    }
    else if (stage == 0)
    {
        // Stage 0：蛋殼 + 裂紋 + 輕微搖晃
        float tilt = std::sin(t * 5.0f) * 6.0f;
        Rectangle eggRec = {cx, cy + 2.0f, 34.0f, 44.0f};
        DrawRectanglePro(eggRec, {17.0f, 22.0f}, tilt, auraCol);
        DrawCircleV({cx, cy - 8.0f}, 15.5f, auraCol);
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy + 2.0f), 18.0f, RAYWHITE);
        DrawLineEx({cx - 10.0f, cy - 1.0f}, {cx - 3.0f, cy + 3.0f}, 2.0f, RAYWHITE);
        DrawLineEx({cx - 3.0f, cy + 3.0f}, {cx + 4.0f, cy - 2.0f}, 2.0f, RAYWHITE);
        DrawLineEx({cx + 4.0f, cy - 2.0f}, {cx + 11.0f, cy + 2.0f}, 2.0f, RAYWHITE);
    }
    else if (stage == 1)
    {
        // Stage 1：發芽蛋 + 嫩芽雙葉
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy + 4.0f), 17.0f, 21.0f, auraCol);
        DrawEllipseLines(static_cast<int>(cx), static_cast<int>(cy + 4.0f), 17.0f, 21.0f, RAYWHITE);
        DrawLineEx({cx, cy - 16.0f}, {cx, cy - 26.0f}, 2.5f, Color{90, 220, 120, 255});
        DrawCircleV({cx - 6.0f, cy - 27.0f}, 5.5f, Color{110, 245, 140, 255});
        DrawCircleV({cx + 6.0f, cy - 27.0f}, 5.5f, Color{110, 245, 140, 255});
        DrawCircleV({cx - 5.0f, cy + 2.0f}, 2.5f, BLACK);
        DrawCircleV({cx + 5.0f, cy + 2.0f}, 2.5f, BLACK);
    }
    else if (stage == 2)
    {
        // Stage 2：史萊姆夥伴 + 高光 + 眨眼 + 腮紅
        DrawCircleV({cx, cy + 4.0f}, 21.0f, auraCol);
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy + 4.0f), 21.0f, WHITE);
        DrawCircleV({cx - 8.0f, cy - 5.0f}, 4.0f, Color{255, 255, 255, 170});
        DrawCircleV({cx - 11.0f, cy + 7.0f}, 3.5f, Color{255, 130, 150, 160});
        DrawCircleV({cx + 11.0f, cy + 7.0f}, 3.5f, Color{255, 130, 150, 160});
        if (isBlinking)
        {
            DrawLineEx({cx - 9.0f, cy + 2.0f}, {cx - 4.0f, cy + 2.0f}, 2.0f, BLACK);
            DrawLineEx({cx + 4.0f, cy + 2.0f}, {cx + 9.0f, cy + 2.0f}, 2.0f, BLACK);
        }
        else
        {
            DrawCircleV({cx - 6.5f, cy + 2.0f}, 2.8f, BLACK);
            DrawCircleV({cx + 6.5f, cy + 2.0f}, 2.8f, BLACK);
        }
        DrawLineEx({cx - 3.5f, cy + 8.0f}, {cx + 3.5f, cy + 8.0f}, 2.0f, BLACK);
    }
    else if (stage == 3)
    {
        // Stage 3：幼獸守衛 + 獸耳 + 徽章項圈
        DrawTriangle({cx - 16.0f, cy - 10.0f}, {cx - 12.0f, cy - 25.0f}, {cx - 4.0f, cy - 15.0f}, auraCol);
        DrawTriangle({cx + 16.0f, cy - 10.0f}, {cx + 12.0f, cy - 25.0f}, {cx + 4.0f, cy - 15.0f}, auraCol);
        DrawCircleV({cx, cy + 3.0f}, 21.0f, auraCol);
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy + 3.0f), 21.0f, WHITE);
        DrawCircleV({cx - 7.0f, cy + 1.0f}, 3.0f, BLACK);
        DrawCircleV({cx + 7.0f, cy + 1.0f}, 3.0f, BLACK);
        DrawCircleV({cx, cy + 6.0f}, 2.2f, BLACK);
        DrawLineEx({cx - 12.0f, cy + 20.0f}, {cx + 12.0f, cy + 20.0f}, 3.5f, GOLD);
        DrawCircleV({cx, cy + 20.0f}, 4.0f, RED);
    }
    else if (stage == 4)
    {
        // Stage 4：賽博騎士 + 頭盔 + 護目鏡 + 雙肩甲
        DrawRectangleRounded({cx - 26.0f, cy + 2.0f, 10.0f, 14.0f}, 0.3f, 4, Color{120, 140, 185, 255});
        DrawRectangleRounded({cx + 16.0f, cy + 2.0f, 10.0f, 14.0f}, 0.3f, 4, Color{120, 140, 185, 255});
        DrawRectangleRounded({cx - 17.0f, cy - 16.0f, 34.0f, 34.0f}, 0.28f, 6, auraCol);
        DrawRectangleRoundedLinesEx({cx - 17.0f, cy - 16.0f, 34.0f, 34.0f}, 0.28f, 6, 2.0f, WHITE);
        DrawRectangleRec({cx - 13.0f, cy - 5.0f, 26.0f, 8.0f}, Color{25, 30, 45, 255});
        DrawRectangleRec({cx - 10.0f, cy - 3.0f, 20.0f, 4.0f}, SKYBLUE);
        DrawTriangle({cx, cy - 16.0f}, {cx - 5.0f, cy - 27.0f}, {cx + 5.0f, cy - 27.0f}, GOLD);
    }
    else if (stage == 5)
    {
        // Stage 5：秘法幼龍 + 側翼 + 龍角 + 外環
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), 28.0f, Color{255, 130, 170, 120});
        DrawTriangle({cx - 16.0f, cy - 2.0f}, {cx - 32.0f, cy - 16.0f}, {cx - 24.0f, cy + 8.0f}, Color{255, 140, 170, 255});
        DrawTriangle({cx + 16.0f, cy - 2.0f}, {cx + 32.0f, cy - 16.0f}, {cx + 24.0f, cy + 8.0f}, Color{255, 140, 170, 255});
        DrawCircleV({cx, cy + 3.0f}, 20.0f, auraCol);
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy + 3.0f), 20.0f, WHITE);
        DrawTriangle({cx - 13.0f, cy - 13.0f}, {cx - 18.0f, cy - 26.0f}, {cx - 5.0f, cy - 16.0f}, GOLD);
        DrawTriangle({cx + 13.0f, cy - 13.0f}, {cx + 18.0f, cy - 26.0f}, {cx + 5.0f, cy - 16.0f}, GOLD);
        DrawCircleV({cx - 6.5f, cy + 1.0f}, 3.0f, YELLOW);
        DrawCircleV({cx + 6.5f, cy + 1.0f}, 3.0f, YELLOW);
    }
    else
    {
        // Stage 6：金龍 + 展開雙翼 + 皇冠雙角 + 雙層光環
        float wingFlap = std::sin(t * 7.0f) * 4.0f;
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), 30.0f + pulse * 0.6f, GOLD);
        DrawTriangle({cx - 15.0f, cy - 2.0f}, {cx - 36.0f, cy - 18.0f + wingFlap}, {cx - 26.0f, cy + 12.0f}, ORANGE);
        DrawTriangle({cx + 15.0f, cy - 2.0f}, {cx + 36.0f, cy - 18.0f + wingFlap}, {cx + 26.0f, cy + 12.0f}, ORANGE);
        DrawCircleV({cx, cy + 3.0f}, 21.0f, GOLD);
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy + 3.0f), 21.0f, WHITE);
        DrawTriangle({cx - 12.0f, cy - 15.0f}, {cx - 17.0f, cy - 30.0f}, {cx - 4.0f, cy - 18.0f}, RED);
        DrawTriangle({cx + 12.0f, cy - 15.0f}, {cx + 17.0f, cy - 30.0f}, {cx + 4.0f, cy - 18.0f}, RED);
        DrawTriangle({cx, cy - 17.0f}, {cx - 5.0f, cy - 28.0f}, {cx + 5.0f, cy - 28.0f}, SKYBLUE);
        DrawCircleV({cx - 7.0f, cy + 1.0f}, 3.2f, RED);
        DrawCircleV({cx + 7.0f, cy + 1.0f}, 3.2f, RED);
    }

    // 底部階段名稱與進化進度條
    float nameW = MeasureGameTextW(ui.font, stageName, 12.5f);
    DrawGameText(ui.font, stageName, cx - nameW * 0.5f, L.petBox.y + L.petBox.height - 34.0f, 12.5f, RAYWHITE);

    const char *nextTxt = (stage < 6)
                              ? TextFormat("NEXT: %d/%d", g_EatCount, thresholds[stage + 1])
                              : "MAX STAGE";
    float nextW = MeasureGameTextW(ui.font, nextTxt, 10.5f);
    DrawGameText(ui.font, nextTxt, cx - nextW * 0.5f, L.petBox.y + L.petBox.height - 22.0f, 10.5f, auraCol);

    float barX = L.petBox.x + 14.0f;
    float barY = L.petBox.y + L.petBox.height - 10.0f;
    float barW = L.petBox.width - 28.0f;
    float ratio = 1.0f;
    if (stage < 6)
    {
        int prevGoal = thresholds[stage];
        int nextGoal = thresholds[stage + 1];
        ratio = static_cast<float>(g_EatCount - prevGoal) / static_cast<float>(nextGoal - prevGoal);
        if (ratio < 0.0f)
            ratio = 0.0f;
        if (ratio > 1.0f)
            ratio = 1.0f;
    }

    DrawRectangleRec({barX, barY, barW, 5.0f}, Color{32, 38, 55, 255});
    DrawRectangleRec({barX, barY, barW * ratio, 5.0f}, auraCol);
}

static void DrawLeftSidebarExtras(const Layout &L, const UIState &ui)
{
    Color cardBg = Color{12, 16, 26, 225};
    Color cardBorder = Color{62, 76, 108, 220};

    // 1. 事件／BOSS 狀態徽章格 (L.eventArtBox)
    DrawRectangleRec(L.eventArtBox, cardBg);
    DrawRectangleLinesEx(L.eventArtBox, 1.5f, g_BossActive ? RED : cardBorder);

    DrawGameText(
        ui.font,
        g_BossActive ? "BOSS ALERT!" : "STAGE STATUS",
        L.eventArtBox.x + 10.0f,
        L.eventArtBox.y + 8.0f,
        13.0f,
        g_BossActive ? RED : SKYBLUE);

    Rectangle canvas = {
        L.eventArtBox.x + 12.0f,
        L.eventArtBox.y + 28.0f,
        L.eventArtBox.width - 24.0f,
        L.eventArtBox.height - 38.0f};

    float brk = 10.0f;
    Color brkCol = g_BossActive ? Color{235, 75, 85, 220} : Color{95, 135, 185, 190};
    DrawLineEx({canvas.x, canvas.y}, {canvas.x + brk, canvas.y}, 2.0f, brkCol);
    DrawLineEx({canvas.x, canvas.y}, {canvas.x, canvas.y + brk}, 2.0f, brkCol);
    DrawLineEx({canvas.x + canvas.width - brk, canvas.y}, {canvas.x + canvas.width, canvas.y}, 2.0f, brkCol);
    DrawLineEx({canvas.x + canvas.width, canvas.y}, {canvas.x + canvas.width, canvas.y + brk}, 2.0f, brkCol);
    DrawLineEx({canvas.x, canvas.y + canvas.height - brk}, {canvas.x, canvas.y + canvas.height}, 2.0f, brkCol);
    DrawLineEx({canvas.x, canvas.y + canvas.height}, {canvas.x + brk, canvas.y + canvas.height}, 2.0f, brkCol);
    DrawLineEx({canvas.x + canvas.width - brk, canvas.y + canvas.height}, {canvas.x + canvas.width, canvas.y + canvas.height}, 2.0f, brkCol);
    DrawLineEx({canvas.x + canvas.width, canvas.y + canvas.height - brk}, {canvas.x + canvas.width, canvas.y + canvas.height}, 2.0f, brkCol);

    Vector2 c = {canvas.x + canvas.width * 0.5f, canvas.y + canvas.height * 0.5f};
    if (g_BossActive)
    {
        int cycleBoss = ((g_BossWave - 1) % 12) + 1;
        const char *bossLabel = TextFormat("WAVE %d BOSS", g_BossWave);
        if (cycleBoss == 4)
            bossLabel = "Dog King";
        else if (cycleBoss == 8)
            bossLabel = "White Bear";
        else if (cycleBoss == 12)
            bossLabel = "???";

        auto drawBossArt = [&](Texture2D tex)
        {
            float labelReserve = 20.0f;
            float availW = canvas.width - 8.0f;
            float availH = canvas.height - labelReserve - 6.0f;
            if (availW < 10.0f)
                availW = 10.0f;
            if (availH < 10.0f)
                availH = 10.0f;

            float texW = static_cast<float>(tex.width);
            float texH = static_cast<float>(tex.height);
            float scaleW = availW / texW;
            float scaleH = availH / texH;
            float scale = (scaleW < scaleH) ? scaleW : scaleH;

            float drawW = texW * scale;
            float drawH = texH * scale;
            float drawX = canvas.x + (canvas.width - drawW) * 0.5f;
            float drawY = canvas.y + (availH - drawH) * 0.5f + 2.0f;

            Rectangle src = {0.0f, 0.0f, texW, texH};
            Rectangle dst = {drawX, drawY, drawW, drawH};
            DrawTexturePro(tex, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);

            float w1 = MeasureGameTextW(ui.font, bossLabel, 14.0f);
            DrawGameText(ui.font, bossLabel, c.x - w1 * 0.5f, canvas.y + canvas.height - 16.0f, 14.0f, GOLD);
        };

        if (cycleBoss == 4 && ui.hasDogKingTex)
        {
            drawBossArt(ui.dogKingTex);
        }
        else if (cycleBoss == 8 && ui.hasWhiteBearTex)
        {
            drawBossArt(ui.whiteBearTex);
        }
        else if (cycleBoss == 12 && ui.hasBoss3Tex)
        {
            drawBossArt(ui.boss3Tex);
        }
        else
        {
            const char *bGoal = TextFormat("%d / %d PTS", g_BossProgress, g_BossTarget);
            float w1 = MeasureGameTextW(ui.font, bossLabel, 15.0f);
            float w2 = MeasureGameTextW(ui.font, bGoal, 14.0f);
            DrawGameText(ui.font, bossLabel, c.x - w1 * 0.5f, c.y - 16.0f, 15.0f, GOLD);
            DrawGameText(ui.font, bGoal, c.x - w2 * 0.5f, c.y + 4.0f, 14.0f, RAYWHITE);
        }
    }
    else
    {
        int secLeft = (g_BossCooldown * 14) / 100 + 1;
        const char *waitTxt = TextFormat("NEXT BOSS: ~%ds", secLeft);
        float hintW = MeasureGameTextW(ui.font, waitTxt, 13.0f);
        DrawGameText(ui.font, waitTxt, c.x - hintW * 0.5f, c.y - 7.0f, 13.0f, Color{140, 160, 195, 220});
    }

    // 2. 操作教學卡片區 (L.controlsBox)
    DrawRectangleRec(L.controlsBox, cardBg);
    DrawRectangleLinesEx(L.controlsBox, 1.5f, cardBorder);

    DrawGameText(ui.font, "CONTROLS", L.controlsBox.x + 10.0f, L.controlsBox.y + 8.0f, 13.0f, GOLD);

    float rowX = L.controlsBox.x + 10.0f;
    float rowY = L.controlsBox.y + 30.0f;
    float rowStep = 25.0f;
    float keyH = 20.0f;
    Color textCol = Color{205, 215, 235, 240};

    DrawKeyCap(ui.font, "<", rowX, rowY, 22.0f, keyH, SKYBLUE);
    DrawKeyCap(ui.font, ">", rowX + 26.0f, rowY, 22.0f, keyH, SKYBLUE);
    DrawGameText(ui.font, "Move Dropper", rowX + 58.0f, rowY + 3.0f, 13.5f, textCol);

    rowY += rowStep;
    DrawKeyCap(ui.font, "SPACE", rowX, rowY, 52.0f, keyH, GOLD);
    DrawGameText(ui.font, "Drop (-10 pts)", rowX + 60.0f, rowY + 3.0f, 13.5f, textCol);

    rowY += rowStep;
    DrawKeyCap(ui.font, "1 - 4", rowX, rowY, 52.0f, keyH, SKYBLUE);
    DrawGameText(ui.font, "Buy / Heal / Eat", rowX + 60.0f, rowY + 3.0f, 13.5f, textCol);

    rowY += rowStep;
    DrawKeyCap(ui.font, "R", rowX, rowY, 22.0f, keyH, Color{130, 145, 180, 255});
    DrawKeyCap(ui.font, "ESC", rowX + 26.0f, rowY, 32.0f, keyH, Color{130, 145, 180, 255});
    DrawGameText(ui.font, "Reset / Pause", rowX + 66.0f, rowY + 3.0f, 13.5f, textCol);

    rowY += rowStep;
    DrawKeyCap(ui.font, "N", rowX, rowY, 22.0f, keyH, Color{130, 220, 160, 255});
    DrawGameText(ui.font, "Next Music", rowX + 30.0f, rowY + 3.0f, 13.5f, textCol);
}

Layout ComputeLayout(int sw, int sh)
{
    Layout L{};
    float margin = 16.0f;
    float sideW = sw * 0.23f;
    if (sideW < 230.0f)
        sideW = 230.0f;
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

    float topReserve = 138.0f;
    float slotH = 46.0f;
    float bottomReserve = slotH + 36.0f;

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

    // 左側欄底部比例計算
    float leftInnerX = L.leftPanel.x + 14.0f;
    float leftInnerW = L.leftPanel.width - 28.0f;
    float gap = 10.0f;

    float gearSize = 36.0f;
    float gearY = L.leftPanel.y + L.leftPanel.height - 14.0f - gearSize;
    L.gearBtn = {leftInnerX, gearY, gearSize, gearSize};

    float controlsH = 144.0f;
    float controlsY = gearY - gap - controlsH;
    L.controlsBox = {leftInnerX, controlsY, leftInnerW, controlsH};

    float artH = L.leftPanel.height * 0.20f;
    if (artH < 145.0f)
        artH = 145.0f;
    if (artH > 200.0f)
        artH = 200.0f;
    float artY = controlsY - gap - artH;
    L.eventArtBox = {leftInnerX, artY, leftInnerW, artH};

    // 右側欄底部角色進化展示框（位於 4 個商店按鈕下方）
    float shopBottomY = L.rightPanel.y + 76.0f + 4 * 64.0f + 6.0f;
    float petMaxBottom = L.rightPanel.y + L.rightPanel.height - 14.0f;
    float petH = petMaxBottom - shopBottomY;
    if (petH < 120.0f)
        petH = 120.0f;
    L.petBox = {L.rightPanel.x + 14.0f, shopBottomY, L.rightPanel.width - 28.0f, petH};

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

    float logY = L.leftPanel.y + 48.0f;
    float maxLogY = L.eventArtBox.y - 24.0f;
    for (size_t k = 0; k < eventLogs.size(); k++)
    {
        if (logY > maxLogY)
            break;
        Color c = (k == 0) ? RAYWHITE : Color{170, 180, 200, 220};
        DrawGameText(ui.font, eventLogs[k].c_str(), L.leftPanel.x + 16.0f, logY, 15.0f, c);
        logY += 22.0f;
    }

    DrawLeftSidebarExtras(L, ui);

    // 左下角設定齒輪按鈕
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
    DrawRectangleLinesEx(L.centerPanel, 2.0f, g_BossActive ? RED : Color{95, 110, 145, 255});

    float hudX = L.centerPanel.x + 20.0f;
    float hudY = L.centerPanel.y + 14.0f;
    DrawGameText(ui.font, TextFormat("SCORE: %d", g_Score), hudX, hudY, 30.0f, GOLD);

    // 右上角繪製 3 顆愛心 HP
    float heartStartX = L.centerPanel.x + L.centerPanel.width - 115.0f;
    for (int h = 0; h < 3; h++)
    {
        DrawHeartIcon(heartStartX + h * 36.0f, hudY + 14.0f, 22.0f, (h < g_HP));
    }

    DrawGameText(
        ui.font,
        TextFormat("ACTIVE BALLS: %d / %d  |  DROP COST: 10 PTS", g_ActiveBalls, MAX_BALLS),
        hudX,
        hudY + 34.0f,
        16.5f,
        RAYWHITE);

    // BOSS 限時任務血條（任務進行中顯示紅色倒數條，平常顯示提示字）
    float barW = L.centerPanel.width - 40.0f;
    if (g_BossActive)
    {
        float progRatio = static_cast<float>(g_BossProgress) / static_cast<float>(g_BossTarget);
        if (progRatio > 1.0f)
            progRatio = 1.0f;

        DrawRectangleRec({hudX, hudY + 58.0f, barW, 20.0f}, Color{45, 18, 24, 240});
        DrawRectangleRec({hudX, hudY + 58.0f, barW * progRatio, 20.0f}, Color{220, 55, 70, 240});
        DrawRectangleLinesEx({hudX, hudY + 58.0f, barW, 20.0f}, 1.5f, GOLD);

        int secRemain = (g_BossTimer * 14) / 100 + 1;
        DrawGameText(
            ui.font,
            TextFormat("BOSS WAVE %d: %d / %d PTS  (TIME: %ds)", g_BossWave, g_BossProgress, g_BossTarget, secRemain),
            hudX + 8.0f,
            hudY + 61.0f,
            14.0f,
            RAYWHITE);
    }
    else
    {
        DrawGameText(
            ui.font,
            "Cyan=Split Pin  |  Gold=Coin Pin (20s cycle)  |  No balls & <10 Pts = Bankruptcy",
            hudX,
            hudY + 60.0f,
            14.5f,
            LIGHTGRAY);
    }

    // 頂部發射準心
    Vector2 aimPos = GridToScreen(L, -0.55f, static_cast<float>(ui.spawnCol));
    float ballRadius = L.cellW * 0.17f;
    if (ballRadius < 6.0f)
        ballRadius = 6.0f;
    DrawCircleV(aimPos, ballRadius * 1.1f, (g_Score >= 10) ? SKYBLUE : GRAY);

    // 盤面釘子（金幣釘依 20s 週期後 5s 啟用視窗切換亮暗）
    bool coinActiveVisual = (g_CoinCycleTimer >= 105);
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
                if (coinActiveVisual)
                {
                    DrawCircleV(p, pinRadius * 1.35f, GOLD);
                    DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y), pinRadius * 1.35f, WHITE);
                }
                else
                {
                    DrawCircleV(p, pinRadius * 1.15f, Color{115, 92, 28, 220});
                }
            }
            else
            {
                DrawCircleV(p, pinRadius, LIGHTGRAY);
            }
        }
    }

    // 底部 9 個得分槽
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

    // 依寵物進化階段切換彈珠顏色（7 階段）
    const int ballThresholds[7] = {0, 2, 4, 7, 10, 14, 18};
    const Color ballColors[7] = {
        SKYBLUE,
        Color{120, 235, 160, 255},
        Color{80, 230, 145, 255},
        Color{255, 165, 75, 255},
        Color{190, 110, 255, 255},
        Color{255, 95, 130, 255},
        GOLD};
    int ballStage = 0;
    for (int i = 6; i >= 0; i--)
    {
        if (g_EatCount >= ballThresholds[i])
        {
            ballStage = i;
            break;
        }
    }
    Color activeBallCol = ballColors[ballStage];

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

        DrawCircleV(pos, ballRadius, activeBallCol);
        DrawCircleLines(static_cast<int>(pos.x), static_cast<int>(pos.y), ballRadius, WHITE);
    }

    // 掉槽滑入與淡出動畫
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
        Color fadeCol = {activeBallCol.r, activeBallCol.g, activeBallCol.b, alphaByte};

        DrawCircleV(pos, r, fadeCol);
        DrawCircleLines(static_cast<int>(pos.x), static_cast<int>(pos.y), r, Color{255, 255, 255, alphaByte});
    }

    // 右欄：4 項商店面板 + 角色進化展示區
    DrawRectangleRec(L.rightPanel, Color{16, 20, 32, 215});
    DrawRectangleLinesEx(L.rightPanel, 2.0f, Color{80, 95, 130, 255});
    DrawGameText(ui.font, "SHOP", L.rightPanel.x + 16.0f, L.rightPanel.y + 14.0f, 24.0f, GOLD);
    DrawGameText(ui.font, "Click or press 1 - 4", L.rightPanel.x + 16.0f, L.rightPanel.y + 44.0f, 15.0f, LIGHTGRAY);

    const char *names[4] = {
        "[1] Slot +2",
        "[2] +1 Split Pin",
        "[3] Heal +1 HP",
        "[4] Eat (Evolve)"};

    int splitPinCount = 0;
    for (int idx = 0; idx < ROWS * COLS; idx++)
    {
        if (g_BoardPins[idx] == PIN_SPLIT)
            splitPinCount++;
    }

    for (int s = 0; s < 4; s++)
    {
        bool isMaxSplit = (s == 1 && splitPinCount >= 8);
        bool isFullHeal = (s == 2 && g_HP >= 3);
        bool canAfford = (g_Score >= g_ShopCosts[s]) && !isMaxSplit && !isFullHeal && (g_GameOver == 0);
        Color boxCol = canAfford ? Color{36, 48, 72, 235} : Color{28, 30, 38, 200};
        Color borderCol = canAfford ? GOLD : Color{85, 90, 105, 255};

        DrawRectangleRec(ui.shopBoxes[s], boxCol);
        DrawRectangleLinesEx(ui.shopBoxes[s], 2.0f, borderCol);

        DrawGameText(ui.font, names[s], ui.shopBoxes[s].x + 12.0f, ui.shopBoxes[s].y + 8.0f, 16.5f, RAYWHITE);
        const char *costStr = isMaxSplit   ? "MAX (8/8)"
                              : isFullHeal ? "HP FULL (3/3)"
                                           : TextFormat("Cost: %d", g_ShopCosts[s]);
        DrawGameText(ui.font, costStr, ui.shopBoxes[s].x + 12.0f, ui.shopBoxes[s].y + 32.0f, 14.5f, canAfford ? GOLD : LIGHTGRAY);

        // 買滿 8 顆分裂釘時，在右側繪製紅色重製小按鈕
        if (isMaxSplit && g_GameOver == 0)
        {
            bool canReroll = (g_Score >= 50);
            bool hoverReroll = CheckCollisionPointRec(mp, ui.splitRerollBtn);
            Color rBg = !canReroll    ? Color{75, 28, 34, 210}
                        : hoverReroll ? Color{225, 55, 70, 255}
                                      : Color{175, 38, 52, 245};
            Color rBorder = canReroll ? Color{255, 170, 180, 255} : Color{130, 75, 80, 220};

            DrawRectangleRec(ui.splitRerollBtn, rBg);
            DrawRectangleLinesEx(ui.splitRerollBtn, 1.5f, rBorder);

            float t1W = MeasureGameTextW(ui.font, "REROLL", 11.5f);
            float t2W = MeasureGameTextW(ui.font, "50", 11.5f);
            DrawGameText(ui.font, "REROLL", ui.splitRerollBtn.x + (ui.splitRerollBtn.width - t1W) * 0.5f, ui.splitRerollBtn.y + 4.0f, 11.5f, RAYWHITE);
            DrawGameText(ui.font, "50", ui.splitRerollBtn.x + (ui.splitRerollBtn.width - t2W) * 0.5f, ui.splitRerollBtn.y + 17.0f, 11.5f, canReroll ? GOLD : LIGHTGRAY);
        }
    }

    DrawEvolutionPetCard(L, ui);

    // 遊戲結束 / 12 隻 BOSS 通關結算畫面（僅保留 Restart 與 Quit）
    if (g_GameOver != 0 && !ui.showSettings)
    {
        DrawRectangle(0, 0, sw, sh, Color{10, 5, 8, 195});
        float boxW = 440.0f;
        float boxH = 310.0f;
        Rectangle goBox = {(sw - boxW) * 0.5f, (sh - boxH) * 0.5f + 16.0f, boxW, boxH};
        DrawRectangleRec(goBox, Color{26, 18, 28, 250});
        DrawRectangleLinesEx(goBox, 3.0f, (g_GameOver == 2) ? GOLD : RED);

        const char *goTitle = (g_GameOver == 2) ? "VICTORY! (12 BOSSES)" : "GAME OVER";
        Color titleCol = (g_GameOver == 2) ? GOLD : RED;
        float wTitle = MeasureGameTextW(ui.font, goTitle, 32.0f);
        DrawGameText(ui.font, goTitle, goBox.x + (goBox.width - wTitle) * 0.5f, goBox.y + 24.0f, 32.0f, titleCol);

        const char *goStat = TextFormat("Score: %d  |  Wave: %d  |  Eat: %d", g_Score, g_BossWave, g_EatCount);
        float wStat = MeasureGameTextW(ui.font, goStat, 16.5f);
        DrawGameText(ui.font, goStat, goBox.x + (goBox.width - wStat) * 0.5f, goBox.y + 72.0f, 16.5f, RAYWHITE);

        float btnW = 220.0f;
        float btnH = 48.0f;
        float gapY = 16.0f;
        float totalBtnH = btnH * 2.0f + gapY;
        float btnX = (sw - btnW) * 0.5f;
        float btnStartY = goBox.y + goBox.height - totalBtnH - 28.0f;

        Rectangle btnRects[2] = {
            {btnX, btnStartY, btnW, btnH},
            {btnX, btnStartY + btnH + gapY, btnW, btnH}};
        const char *btnLabels[2] = {"Restart", "Quit"};

        for (int b = 0; b < 2; b++)
        {
            bool hover = CheckCollisionPointRec(mp, btnRects[b]);
            DrawRectangleRec(btnRects[b], hover ? Color{56, 76, 116, 255} : Color{36, 46, 70, 245});
            DrawRectangleLinesEx(btnRects[b], 2.0f, hover ? GOLD : SKYBLUE);
            float lw = MeasureGameTextW(ui.font, btnLabels[b], 19.0f);
            DrawGameText(ui.font, btnLabels[b], btnRects[b].x + (btnRects[b].width - lw) * 0.5f, btnRects[b].y + 14.0f, 19.0f, RAYWHITE);
        }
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
