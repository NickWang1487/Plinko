; NASM 64-bit (win64) + MinGW-w64
; 單顆彈珠結構（每顆 20 bytes = 5 * 4 bytes）
; +0: active, +4: prev_row, +8: prev_col, +12: curr_row, +16: curr_col

%define MAX_BALLS 128
%define ROWS      8
%define COLS      9
%define BALL_SIZE 20
%define PIN_COUNT (ROWS * COLS)

; 釘子型別
%define PIN_NORMAL 0
%define PIN_SPLIT  1
%define PIN_COIN   2

section .data
global g_Score
global g_ActiveBalls
global g_DropCount
global g_SlotValues
global g_BoardPins
global g_Balls
global g_ShopCosts
global g_LastEventCode
global g_LastEventVal

g_Score          dd 100            ; 初始給 100 分方便直接測試商店扣錢
g_ActiveBalls    dd 0
g_DropCount      dd 1              ; 每次投彈幾顆（可透過商店升級）
g_RngSeed        dd 123456789h

; 事件回報給 C++（0=無, 1=進槽得分, 2=觸發分裂, 3=金幣釘, 4=購買升級, 5=錢不夠）
g_LastEventCode  dd 0
g_LastEventVal   dd 0

; 商店三項商品的目前價格：[0]=槽位加分, [1]=增設分裂釘, [2]=連發數量+1
g_ShopCosts      dd 30, 45, 50

; 底部 9 個槽位的得分表
g_SlotValues     dd 2, 5, 10, 25, 100, 25, 10, 5, 2

; 盤面釘子往右彈跳權重表（8 列 x 9 欄 = 72 dwords，數值 0..100）
g_PinRightWeights dd 35, 25, 15, 10, 50, 90, 85, 75, 65   ; Row 0
                  dd 35, 25, 15, 10, 50, 90, 85, 75, 65   ; Row 1
                  dd 40, 28, 18, 12, 50, 88, 82, 72, 60   ; Row 2
                  dd 40, 28, 18, 12, 50, 88, 82, 72, 60   ; Row 3
                  dd 45, 32, 22, 15, 50, 85, 78, 68, 55   ; Row 4
                  dd 45, 32, 22, 15, 50, 85, 78, 68, 55   ; Row 5
                  dd 48, 35, 25, 18, 50, 82, 75, 65, 52   ; Row 6
                  dd 48, 35, 25, 18, 50, 82, 75, 65, 52   ; Row 7

; 盤面釘子陣列（8 * 9 = 72 dwords）
g_BoardPins      times PIN_COUNT dd 0

; 彈珠陣列（128 * 5 dwords）
g_Balls          times (MAX_BALLS * 5) dd 0

section .text
global Asm_Init
global Asm_SpawnBall
global Asm_Step
global Asm_BuyUpgrade
global Asm_ClearEvent

; ---------------------------------------------------------
; 簡易 32-bit LCG 亂數：回傳 0..7FFFFFFFh 在 EAX
; ---------------------------------------------------------
NextRand:
    push rdx
    mov eax, [rel g_RngSeed]
    mov edx, 1664525
    mul edx
    add eax, 1013904223
    mov [rel g_RngSeed], eax
    and eax, 7FFFFFFFh
    pop rdx
    ret

; ---------------------------------------------------------
; 內部輔助：在指定 (row=EAX, col=EBX) 生成一顆彈珠
; ---------------------------------------------------------
SpawnBallAt:
    push rbx
    push rcx
    push rsi

    ; 限制 row 在 0..ROWS-1
    cmp eax, 0
    jge .r_min_ok
    xor eax, eax
.r_min_ok:
    cmp eax, ROWS
    jl .r_max_ok
    mov eax, ROWS - 1
.r_max_ok:

    ; 限制 col 在 0..COLS-1
    cmp ebx, 0
    jge .c_min_ok
    xor ebx, ebx
.c_min_ok:
    cmp ebx, COLS
    jl .c_max_ok
    mov ebx, COLS - 1
.c_max_ok:

    lea rsi, [rel g_Balls]
    xor rcx, rcx

.find_free:
    cmp dword [rsi + 0], 0
    je .put_ball
    add rsi, BALL_SIZE
    inc rcx
    cmp rcx, MAX_BALLS
    jl .find_free
    jmp .spawn_end

.put_ball:
    mov dword [rsi + 0], 2        ; active = 1
    mov [rsi + 4], eax            ; prev_row = row
    mov [rsi + 8], ebx            ; prev_col = col
    mov [rsi + 12], eax           ; curr_row = row
    mov [rsi + 16], ebx           ; curr_col = col
    inc dword [rel g_ActiveBalls]

.spawn_end:
    pop rsi
    pop rcx
    pop rbx
    ret

; ---------------------------------------------------------
; void Asm_ClearEvent(void)
; ---------------------------------------------------------
Asm_ClearEvent:
    mov dword [rel g_LastEventCode], 0
    mov dword [rel g_LastEventVal], 0
    ret

; ---------------------------------------------------------
; void Asm_Init(unsigned int seed) -> ECX = seed
; ---------------------------------------------------------
Asm_Init:
    push rbp
    mov rbp, rsp
    push rbx
    push rdi

    mov eax, ecx
    test eax, eax
    jnz .got_seed
    mov eax, 2463534242
.got_seed:
    mov [rel g_RngSeed], eax
    mov dword [rel g_Score], 100
    mov dword [rel g_ActiveBalls], 0
    mov dword [rel g_DropCount], 1
    mov dword [rel g_LastEventCode], 0
    mov dword [rel g_LastEventVal], 0

    ; 重設商店價格
    lea rdi, [rel g_ShopCosts]
    mov dword [rdi + 0], 30
    mov dword [rdi + 4], 45
    mov dword [rdi + 8], 50

    ; 重設槽位數值
    lea rdi, [rel g_SlotValues]
    mov dword [rdi + 0], 2
    mov dword [rdi + 4], 5
    mov dword [rdi + 8], 10
    mov dword [rdi + 12], 25
    mov dword [rdi + 16], 100
    mov dword [rdi + 20], 25
    mov dword [rdi + 24], 10
    mov dword [rdi + 28], 5
    mov dword [rdi + 32], 2

    ; 清空 g_Balls 陣列
    lea rdi, [rel g_Balls]
    mov rcx, MAX_BALLS * 5
    xor eax, eax
    rep stosd

    ; 初始化釘子盤面（預設全為 PIN_NORMAL，再放幾顆初始分裂釘與金幣釘）
    lea rdi, [rel g_BoardPins]
    mov rcx, PIN_COUNT
    xor eax, eax
    rep stosd

    ; 放 3 顆初始分裂釘（row=2, col=4; row=4, col=2; row=4, col=6）
    lea rdi, [rel g_BoardPins]
    mov dword [rdi + (2 * COLS + 4) * 4], PIN_SPLIT
    mov dword [rdi + (4 * COLS + 2) * 4], PIN_SPLIT
    mov dword [rdi + (4 * COLS + 6) * 4], PIN_SPLIT

    ; 放 2 顆初始金幣釘（row=3, col=3; row=3, col=5）
    mov dword [rdi + (3 * COLS + 3) * 4], PIN_COIN
    mov dword [rdi + (3 * COLS + 5) * 4], PIN_COIN

    pop rdi
    pop rbx
    pop rbp
    ret

; ---------------------------------------------------------
; void Asm_SpawnBall(int start_col) -> ECX = start_col
; 依據 g_DropCount 一次投出 1..N 顆彈珠
; ---------------------------------------------------------
Asm_SpawnBall:
    push rbp
    mov rbp, rsp
    push rbx
    push rdi

    mov ebx, ecx                ; EBX = start_col
    mov edi, [rel g_DropCount]
    cmp edi, 1
    jge .cnt_ok
    mov edi, 1
.cnt_ok:

.drop_loop:
    test edi, edi
    jle .drop_done

    xor eax, eax                ; row = 0
    call SpawnBallAt

    dec edi
    jmp .drop_loop

.drop_done:
    pop rdi
    pop rbx
    pop rbp
    ret

; ---------------------------------------------------------
; void Asm_Step(void)
; ---------------------------------------------------------
Asm_Step:
    push rbp
    mov rbp, rsp
    push rbx
    push rsi
    push rdi
    sub rsp, 40

    lea rsi, [rel g_Balls]
    xor rcx, rcx                ; i = 0

.ball_loop:
    cmp rcx, MAX_BALLS
    jge .step_done

    cmp dword [rsi + 0], 1        ; active?
    jne .next_ball

    ; 備份 curr -> prev
    mov eax, [rsi + 12]           ; curr_row
    mov [rsi + 4], eax            ; prev_row = curr_row
    mov ebx, [rsi + 16]           ; curr_col
    mov [rsi + 8], ebx            ; prev_col = curr_col

    ; 往下走 1 層
    inc eax                       ; new_row = curr_row + 1
    mov [rsi + 12], eax

    ; 1. 計算彈珠撞擊前所在格子的索引：prev_row * 9 + prev_col
    mov eax, [rsi + 4]            ; eax = prev_row
    imul eax, COLS                ; eax = prev_row * 9
    add eax, [rsi + 8]            ; eax = prev_row * 9 + prev_col

    ; 2. 查表取得該格往右權重 (0..100)
    lea rdi, [rel g_PinRightWeights]
    movsxd r8, eax
    mov r9d, [rdi + r8*4]         ; r9d = 往右權重

    ; 3. 產生 0..99 亂數放入 EDX
    push rcx
    call NextRand
    pop rcx
    xor edx, edx
    mov r8d, 100
    div r8d                       ; edx = 0..99

    ; 4. 12% 機率垂直下墜（curr_col 不變，打破奇偶鎖定）
    cmp edx, 12
    jl .clamp_col

    ; 5. 依權重計算往右門檻：12 + (權重 * 88) / 100
    imul r9d, 88
    mov eax, r9d
    mov r10d, edx                 ; r10d 暫存亂數
    xor edx, edx
    mov r8d, 100
    div r8d                       ; eax = (權重 * 88) / 100
    add eax, 12                   ; eax = 往右門檻值

    cmp r10d, eax
    jl .go_right

.go_left:
    dec ebx
    jmp .clamp_col

.go_right:
    inc ebx

.clamp_col:
    cmp ebx, 0
    jge .check_right_bound
    xor ebx, ebx
    jmp .store_col

.check_right_bound:
    cmp ebx, COLS
    jl .store_col
    mov ebx, COLS - 1

.store_col:
    mov [rsi + 16], ebx           ; curr_col = ebx

    ; 檢查是否掉到底部槽位（curr_row >= ROWS）
    mov eax, [rsi + 12]
    cmp eax, ROWS
    jge .land_in_slot

    ; 還在盤面內（0 <= row < ROWS）：檢查該格釘子效果
    lea rdi, [rel g_BoardPins]
    mov eax, [rsi + 12]           ; row
    mov edx, COLS
    mul edx                       ; EAX = row * COLS
    add eax, ebx                  ; EAX = row * COLS + col
    movsxd rdx, eax
    mov eax, [rdi + rdx*4]        ; pin type

    cmp eax, PIN_SPLIT
    je .hit_split_pin

    cmp eax, PIN_COIN
    je .hit_coin_pin

    jmp .next_ball

.hit_split_pin:
    ; 在目前位置 (curr_row, curr_col) 再多生 1 顆彈珠
    push rcx
    mov eax, [rsi + 12]
    ; ebx 已是 curr_col
    call SpawnBallAt
    mov dword [rel g_LastEventCode], 2
    mov dword [rel g_LastEventVal], 1
    pop rcx
    jmp .next_ball

.hit_coin_pin:
    add dword [rel g_Score], 3
    add dword [rel g_LastEventVal], 3
    mov dword [rel g_LastEventCode], 3
    jmp .next_ball

.land_in_slot:
    ; 掉入槽位：查 g_SlotValues[ebx] 加分
    lea rdi, [rel g_SlotValues]
    movsxd rdx, ebx
    mov eax, [rdi + rdx*4]
    add [rel g_Score], eax
    mov [rel g_LastEventVal], eax
    mov dword [rel g_LastEventCode], 1

    ; 回收這顆彈珠
    mov dword [rsi + 0], 0
    dec dword [rel g_ActiveBalls]

.next_ball:
    add rsi, BALL_SIZE
    inc rcx
    jmp .ball_loop

.step_done:
    lea rsi, [rel g_Balls]
    xor rcx, rcx
.activate_new_loop:
    cmp rcx, MAX_BALLS
    jge .step_exit
    cmp dword [rsi + 0], 2
    jne .next_activate
    mov dword [rsi + 0], 1
.next_activate:
    add rsi, BALL_SIZE
    inc rcx
    jmp .activate_new_loop

.step_exit:
    add rsp, 40
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret

; ---------------------------------------------------------
; int Asm_BuyUpgrade(int item_id) -> ECX = item_id (1, 2, 3)
; 回傳：EAX = 1 成功扣款升級，EAX = 0 失敗（錢不夠或無效項目）
; ---------------------------------------------------------
Asm_BuyUpgrade:
    push rbp
    mov rbp, rsp
    push rbx
    push rsi
    push rdi
    sub rsp, 40

    cmp ecx, 1
    jl .buy_fail
    cmp ecx, 3
    jg .buy_fail

    ; 取得商品價格 g_ShopCosts[ecx - 1]
    lea rsi, [rel g_ShopCosts]
    mov eax, ecx
    dec eax                       ; 0, 1, 2
    movsxd rdx, eax
    mov ebx, [rsi + rdx*4]        ; EBX = 價格

    ; 檢查 g_Score >= EBX
    mov eax, [rel g_Score]
    cmp eax, ebx
    jl .not_enough_money

    ; 扣款
    sub eax, ebx
    mov [rel g_Score], eax

    ; 調漲下次價格
    add dword [rsi + rdx*4], 15

    cmp ecx, 1
    je .upg_slot_boost
    cmp ecx, 2
    je .upg_split_pin
    cmp ecx, 3
    je .upg_multi_drop
    jmp .buy_success

.upg_slot_boost:
    lea rdi, [rel g_SlotValues]
    xor rcx, rcx
.boost_loop:
    add dword [rdi + rcx*4], 2
    inc rcx
    cmp rcx, COLS
    jl .boost_loop
    mov dword [rel g_LastEventCode], 4
    mov dword [rel g_LastEventVal], 1
    jmp .buy_success

.upg_split_pin:
    ; 找第一顆 PIN_NORMAL 升級成 PIN_SPLIT（找不到就用亂數挑一格）
    lea rdi, [rel g_BoardPins]
    xor rcx, rcx
.find_normal_pin:
    cmp dword [rdi + rcx*4], PIN_NORMAL
    je .set_new_split
    inc rcx
    cmp rcx, PIN_COUNT
    jl .find_normal_pin

    call NextRand
    xor edx, edx
    mov ecx, PIN_COUNT
    div ecx                       ; EDX = 0..PIN_COUNT-1
    movsxd rcx, edx

.set_new_split:
    mov dword [rdi + rcx*4], PIN_SPLIT
    mov dword [rel g_LastEventCode], 4
    mov dword [rel g_LastEventVal], 2
    jmp .buy_success

.upg_multi_drop:
    mov eax, [rel g_DropCount]
    cmp eax, 6
    jge .cap_drop
    inc eax
    mov [rel g_DropCount], eax
.cap_drop:
    mov dword [rel g_LastEventCode], 4
    mov dword [rel g_LastEventVal], 3
    jmp .buy_success

.not_enough_money:
    mov dword [rel g_LastEventCode], 5
    mov dword [rel g_LastEventVal], ebx
    xor eax, eax
    jmp .buy_exit

.buy_fail:
    xor eax, eax
    jmp .buy_exit

.buy_success:
    mov eax, 1

.buy_exit:
    add rsp, 40
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret