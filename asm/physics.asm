; NASM 64-bit (win64) - 物理步進、權重判定與商店邏輯

%define MAX_BALLS 128
%define ROWS      8
%define COLS      9
%define BALL_SIZE 20
%define PIN_COUNT (ROWS * COLS)

%define PIN_NORMAL 0
%define PIN_SPLIT  1
%define PIN_COIN   2

; 匯入 board_data.asm 定義的資料
extern g_Score
extern g_ActiveBalls
extern g_DropCount
extern g_RngSeed
extern g_EventCount
extern g_EventCodes
extern g_EventVals
extern g_ShopCosts
extern g_SlotValues
extern g_PinRightWeights
extern g_BoardPins
extern g_Balls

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
; 內部輔助：在指定 (row=EAX, col=EBX) 生成一顆彈珠（狀態設為 2）
; ---------------------------------------------------------
SpawnBallAt:
    push rbx
    push rcx
    push rsi

    cmp eax, 0
    jge .r_min_ok
    xor eax, eax
.r_min_ok:
    cmp eax, ROWS
    jl .r_max_ok
    mov eax, ROWS - 1
.r_max_ok:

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
    mov dword [rsi + 0], 2        ; active = 2（本幀不重複移動，幀末轉為 1）
    mov [rsi + 4], eax            ; prev_row
    mov [rsi + 8], ebx            ; prev_col
    mov [rsi + 12], eax           ; curr_row
    mov [rsi + 16], ebx           ; curr_col
    inc dword [rel g_ActiveBalls]

.spawn_end:
    pop rsi
    pop rcx
    pop rbx
    ret

; ---------------------------------------------------------
; 內部輔助：將事件推入佇列 (EAX = code, EDX = val)
; ---------------------------------------------------------
PushAsmEvent:
    push rbx
    push rcx
    push rsi

    mov ecx, [rel g_EventCount]
    cmp ecx, 64
    jge .queue_full               ; 佇列已滿則安全略過

    movsxd rbx, ecx
    lea rsi, [rel g_EventCodes]
    mov [rsi + rbx*4], eax
    lea rsi, [rel g_EventVals]
    mov [rsi + rbx*4], edx

    inc ecx
    mov [rel g_EventCount], ecx

.queue_full:
    pop rsi
    pop rcx
    pop rbx
    ret

; ---------------------------------------------------------
; void Asm_ClearEvent(void)
; ---------------------------------------------------------
Asm_ClearEvent:
    mov dword [rel g_EventCount], 0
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
    mov dword [rel g_EventCount], 0
    mov dword [rel g_EventVals], 0

    lea rdi, [rel g_ShopCosts]
    mov dword [rdi + 0], 30
    mov dword [rdi + 4], 45
    mov dword [rdi + 8], 50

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

    lea rdi, [rel g_Balls]
    mov rcx, MAX_BALLS * 5
    xor eax, eax
    rep stosd

    lea rdi, [rel g_BoardPins]
    mov rcx, PIN_COUNT
    xor eax, eax
    rep stosd

    lea rdi, [rel g_BoardPins]
    mov dword [rdi + (2 * COLS + 4) * 4], PIN_SPLIT
    mov dword [rdi + (4 * COLS + 2) * 4], PIN_SPLIT
    mov dword [rdi + (4 * COLS + 6) * 4], PIN_SPLIT

    mov dword [rdi + (3 * COLS + 3) * 4], PIN_COIN
    mov dword [rdi + (3 * COLS + 5) * 4], PIN_COIN

    pop rdi
    pop rbx
    pop rbp
    ret

; ---------------------------------------------------------
; void Asm_SpawnBall(int start_col) -> ECX = start_col
; ---------------------------------------------------------
Asm_SpawnBall:
    push rbp
    mov rbp, rsp
    push rbx
    push rdi

    mov ebx, ecx
    mov edi, [rel g_DropCount]
    cmp edi, 1
    jge .cnt_ok
    mov edi, 1
.cnt_ok:

.drop_loop:
    test edi, edi
    jle .drop_done

    xor eax, eax
    call SpawnBallAt

    dec edi
    jmp .drop_loop

.drop_done:
    ; 將剛投出的彈珠 (active == 2) 立即轉為 1
    lea rdi, [rel g_Balls]
    xor rcx, rcx
.activate_spawned:
    cmp rcx, MAX_BALLS
    jge .spawn_func_end
    cmp dword [rdi + 0], 2
    jne .next_spawned
    mov dword [rdi + 0], 1
.next_spawned:
    add rdi, BALL_SIZE
    inc rcx
    jmp .activate_spawned

.spawn_func_end:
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
    xor rcx, rcx

.ball_loop:
    cmp rcx, MAX_BALLS
    jge .step_done

    cmp dword [rsi + 0], 1        ; 只移動 active == 1 的彈珠
    jne .next_ball

    ; 備份 curr -> prev
    mov eax, [rsi + 12]
    mov [rsi + 4], eax
    mov ebx, [rsi + 16]
    mov [rsi + 8], ebx

    ; 往下走 1 層
    inc eax
    mov [rsi + 12], eax

    ; 1. 取得該格往右權重 g_PinRightWeights[prev_row * 9 + prev_col]
    mov eax, [rsi + 4]
    imul eax, COLS
    add eax, [rsi + 8]
    lea rdi, [rel g_PinRightWeights]
    movsxd r8, eax
    mov r9d, [rdi + r8*4]

    ; 2. 產生 0..99 亂數
    push rcx
    call NextRand
    pop rcx
    xor edx, edx
    mov r8d, 100
    div r8d                       ; EDX = 0..99

    ; 3. 12% 機率垂直直落
    cmp edx, 12
    jl .clamp_col

    ; 4. 依權重計算往右門檻：12 + (權重 * 88) / 100
    imul r9d, 88
    mov eax, r9d
    mov r10d, edx
    xor edx, edx
    mov r8d, 100
    div r8d
    add eax, 12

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
    mov [rsi + 16], ebx

    ; 檢查是否掉到底部槽位
    mov eax, [rsi + 12]
    cmp eax, ROWS
    jge .land_in_slot

    ; 檢查釘子效果
    lea rdi, [rel g_BoardPins]
    mov eax, [rsi + 12]
    mov edx, COLS
    mul edx
    add eax, ebx
    movsxd rdx, eax
    mov eax, [rdi + rdx*4]

    cmp eax, PIN_SPLIT
    je .hit_split_pin

    cmp eax, PIN_COIN
    je .hit_coin_pin

    jmp .next_ball

.hit_split_pin:
    push rcx
    mov eax, [rsi + 12]
    call SpawnBallAt
    mov eax, 2
    mov edx, 1
    call PushAsmEvent
    pop rcx
    jmp .next_ball

.hit_coin_pin:
    add dword [rel g_Score], 3
    mov eax, 3
    mov edx, 3
    call PushAsmEvent
    jmp .next_ball

.land_in_slot:
    lea rdi, [rel g_SlotValues]
    movsxd rdx, ebx
    mov eax, [rdi + rdx*4]
    add [rel g_Score], eax
    mov edx, eax                  ; EDX = 獲得分數
    mov eax, 1                    ; EAX = 事件代碼 1（進槽得分）
    call PushAsmEvent

    mov dword [rsi + 0], 0
    dec dword [rel g_ActiveBalls]

.next_ball:
    add rsi, BALL_SIZE
    inc rcx
    jmp .ball_loop

.step_done:
    ; 將本幀新分裂出的彈珠 (active == 2) 轉為 1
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

    lea rsi, [rel g_ShopCosts]
    mov eax, ecx
    dec eax
    movsxd rdx, eax
    mov ebx, [rsi + rdx*4]

    mov eax, [rel g_Score]
    cmp eax, ebx
    jl .not_enough_money

    sub eax, ebx
    mov [rel g_Score], eax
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

    mov eax, 4
    mov edx, 1
    call PushAsmEvent
    jmp .buy_success

.upg_split_pin:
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
    div ecx
    movsxd rcx, edx

.set_new_split:
    mov dword [rdi + rcx*4], PIN_SPLIT
    mov eax, 4
    mov edx, 2
    call PushAsmEvent
    jmp .buy_success

.upg_multi_drop:
    mov eax, [rel g_DropCount]
    cmp eax, 6
    jge .cap_drop
    inc eax
    mov [rel g_DropCount], eax
.cap_drop:
    mov eax, 4
    mov edx, 3
    call PushAsmEvent
    jmp .buy_success

.not_enough_money:
    mov eax, 5
    mov edx, ebx
    call PushAsmEvent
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