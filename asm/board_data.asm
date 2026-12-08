; NASM 64-bit (win64) - 遊戲狀態與盤面權重資料區段

%define MAX_BALLS 128
%define ROWS      8
%define COLS      9
%define PIN_COUNT (ROWS * COLS)

section .data
global g_Score
global g_ActiveBalls
global g_DropCount
global g_RngSeed
global g_EventCount
global g_EventCodes
global g_EventVals
global g_ShopCosts
global g_SlotValues
global g_PinRightWeights
global g_BoardPins
global g_Balls

g_Score          dd 100
g_ActiveBalls    dd 0
g_DropCount      dd 1
g_RngSeed        dd 123456789h

; 事件回報給 C++（0=無, 1=進槽得分, 2=觸發分裂, 3=金幣釘, 4=購買升級, 5=錢不夠）
g_EventCount     dd 0
g_EventCodes     times 64 dd 0
g_EventVals      times 64 dd 0

; 商店三項商品價格：[0]=槽位加分, [1]=增設分裂釘, [2]=連發數量+1
g_ShopCosts      dd 30, 45, 50

; 底部 9 個槽位的得分表（正中心為 100 分大獎）
g_SlotValues     dd 2, 5, 10, 25, 100, 25, 10, 5, 2

; 盤面釘子往右彈跳權重表（8 列 x 9 欄，數值 0..100，中心排斥設計）
g_PinRightWeights dd 35, 25, 15, 10, 50, 90, 85, 75, 65   ; Row 0
                  dd 35, 25, 15, 10, 50, 90, 85, 75, 65   ; Row 1
                  dd 40, 28, 18, 12, 50, 88, 82, 72, 60   ; Row 2
                  dd 40, 28, 18, 12, 50, 88, 82, 72, 60   ; Row 3
                  dd 45, 32, 22, 15, 50, 85, 78, 68, 55   ; Row 4
                  dd 45, 32, 22, 15, 50, 85, 78, 68, 55   ; Row 5
                  dd 48, 35, 25, 18, 50, 82, 75, 65, 52   ; Row 6
                  dd 48, 35, 25, 18, 50, 82, 75, 65, 52   ; Row 7

; 盤面釘子型別陣列（8 * 9 = 72 dwords）
g_BoardPins      times PIN_COUNT dd 0

; 彈珠陣列（128 * 5 dwords）
g_Balls          times (MAX_BALLS * 5) dd 0