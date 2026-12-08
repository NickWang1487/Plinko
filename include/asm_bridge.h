#pragma once

extern "C"
{
    extern int g_Score;
    extern int g_ActiveBalls;
    extern int g_DropCount;
    extern int g_SlotValues[9];
    extern int g_BoardPins[8 * 9];
    extern int g_ShopCosts[3];
    extern int g_ShopCosts[3];
    extern int g_EventCount;
    extern int g_EventCodes[64];
    extern int g_EventVals[64];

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