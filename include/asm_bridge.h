#pragma once

extern "C"
{
    extern int g_Score;
    extern int g_HP;
    extern int g_EatCount;
    extern int g_GameOver;
    extern int g_ActiveBalls;
    extern int g_DropCount;
    extern int g_SlotValues[9];
    extern int g_BoardPins[8 * 9];
    extern int g_ShopCosts[4];
    extern int g_EventCount;
    extern int g_EventCodes[64];
    extern int g_EventVals[64];

extern int g_BossActive;
    extern int g_BossTimer;
    extern int g_BossTarget;
    extern int g_BossProgress;
    extern int g_BossWave;
    extern int g_BossCooldown;
    extern int g_EndlessMode;
    extern int g_CoinPinActive;
    extern int g_CoinPinTimer;
    extern int g_CoinPinIdx;

    struct BallState
    {
        int active;
        int prev_row;
        int prev_col;
        int curr_row;
        int curr_col;
    };
    extern BallState g_Balls[128];

void Asm_Init(void);
    void Asm_SpawnBall(int col);
    void Asm_Step(void);
    int Asm_BuyUpgrade(int item_id);
    int Asm_RerollSplitPins(void);
    void Asm_ContinueGame(void);
    void Asm_ClearEvent(void);
}