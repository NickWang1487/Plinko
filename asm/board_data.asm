; MASM 64-bit (ml64) - 遊戲狀態、經濟血量、BOSS 任務與盤面權重資料區段

MAX_BALLS EQU 128
ROWS      EQU 8
COLS      EQU 9
PIN_COUNT EQU (ROWS * COLS)

.data

PUBLIC g_Score
PUBLIC g_HighScore
PUBLIC g_HP
PUBLIC g_EatCount
PUBLIC g_GameOver
PUBLIC g_ActiveBalls
PUBLIC g_DropCount
PUBLIC g_RngSeed
PUBLIC g_EventCount
PUBLIC g_EventCodes
PUBLIC g_EventVals
PUBLIC g_ShopCosts
PUBLIC g_SlotValues
PUBLIC g_PinRightWeights
PUBLIC g_BoardPins
PUBLIC g_Balls

PUBLIC g_BossActive
PUBLIC g_BossTimer
PUBLIC g_BossTarget
PUBLIC g_BossProgress
PUBLIC g_BossWave
PUBLIC g_BossCooldown
PUBLIC g_EndlessMode
PUBLIC g_CoinCycleTimer

g_Score          DWORD 150
g_HighScore      DWORD 150
g_HP             DWORD 3
g_EatCount       DWORD 0
g_GameOver       DWORD 0
g_ActiveBalls    DWORD 0
g_DropCount      DWORD 1
g_RngSeed        DWORD 23456789h

; BOSS 限時任務狀態（單位：物理步數 tick，約 7 tick/秒）
g_BossActive     DWORD 0
g_BossTimer      DWORD 0
g_BossTarget     DWORD 120
g_BossProgress   DWORD 0
g_BossWave       DWORD 1
g_BossCooldown   DWORD 120
g_EndlessMode    DWORD 0

; 金幣釘 20 秒週期計時器（約 140 ticks = 20s：0..104 隱藏 15s，105..139 啟用 5s）
g_CoinCycleTimer DWORD 0

; 事件回報給 C++：
; 1=進槽得分, 2=觸發分裂, 3=金幣釘(val=最高槽分), 4=購買升級(val=1..5), 5=錢不夠/無法買
; 6=破產扣HP並補150分, 7=GAME OVER, 8=BOSS出現(val=目標分), 9=BOSS擊破(+80分), 10=BOSS超時(-1HP), 11=12隻通關
g_EventCount     DWORD 0
g_EventCodes     DWORD 64 DUP(0)
g_EventVals      DWORD 64 DUP(0)

; 商店四項商品價格：[0]=槽位+2, [1]=分裂釘, [2]=回血+1HP, [3]=Eat餵食
g_ShopCosts      DWORD 30, 75, 60, 25

; 底部 9 個槽位的得分表（正中心為 100 分大獎）
g_SlotValues     DWORD 2, 5, 10, 25, 100, 25, 10, 5, 2

; 盤面釘子往右彈跳權重表（8 列 x 9 欄，數值 0..100，中心排斥設計）
g_PinRightWeights DWORD 35, 25, 15, 10, 50, 90, 85, 75, 65   ; Row 0
                  DWORD 35, 25, 15, 10, 50, 90, 85, 75, 65   ; Row 1
                  DWORD 40, 28, 18, 12, 50, 88, 82, 72, 60   ; Row 2
                  DWORD 40, 28, 18, 12, 50, 88, 82, 72, 60   ; Row 3
                  DWORD 45, 32, 22, 15, 50, 85, 78, 68, 55   ; Row 4
                  DWORD 45, 32, 22, 15, 50, 85, 78, 68, 55   ; Row 5
                  DWORD 48, 35, 25, 18, 50, 82, 75, 65, 52   ; Row 6
                  DWORD 48, 35, 25, 18, 50, 82, 75, 65, 52   ; Row 7

; 盤面釘子型別陣列（8 * 9 = 72 dwords）
g_BoardPins      DWORD PIN_COUNT DUP(0)

; 彈珠陣列（128 * 5 dwords）
g_Balls          DWORD (MAX_BALLS * 5) DUP(0)

END
