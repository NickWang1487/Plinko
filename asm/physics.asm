; MASM 64-bit (ml64) - 物理步進、生存救援、BOSS 任務與 4 項商店邏輯

MAX_BALLS  EQU 128
ROWS       EQU 8
COLS       EQU 9
BALL_SIZE  EQU 20
PIN_COUNT  EQU (ROWS * COLS)
DROP_COST  EQU 10

PIN_NORMAL EQU 0
PIN_SPLIT  EQU 1
PIN_COIN   EQU 2

EXTERN g_Score:DWORD
EXTERN g_HP:DWORD
EXTERN g_EatCount:DWORD
EXTERN g_GameOver:DWORD
EXTERN g_ActiveBalls:DWORD
EXTERN g_DropCount:DWORD
EXTERN g_RngSeed:DWORD
EXTERN g_EventCount:DWORD
EXTERN g_EventCodes:DWORD
EXTERN g_EventVals:DWORD
EXTERN g_ShopCosts:DWORD
EXTERN g_SlotValues:DWORD
EXTERN g_PinRightWeights:DWORD
EXTERN g_BoardPins:DWORD
EXTERN g_Balls:DWORD

EXTERN g_BossActive:DWORD
EXTERN g_BossTimer:DWORD
EXTERN g_BossTarget:DWORD
EXTERN g_BossProgress:DWORD
EXTERN g_BossWave:DWORD
EXTERN g_BossCooldown:DWORD

.code

PUBLIC Asm_Init
PUBLIC Asm_SpawnBall
PUBLIC Asm_Step
PUBLIC Asm_BuyUpgrade
PUBLIC Asm_ClearEvent
PUBLIC Asm_RerollSplitPins

; ---------------------------------------------------------
; 簡易 32-bit LCG 亂數：回傳 0..7FFFFFFFh 在 EAX
; ---------------------------------------------------------
NextRand PROC
    push rdx
    mov eax, g_RngSeed
    mov edx, 1664525
    mul edx
    add eax, 1013904223
    mov g_RngSeed, eax
    and eax, 7FFFFFFFh
    pop rdx
    ret
NextRand ENDP

; ---------------------------------------------------------
; 內部輔助：在指定 (row=EAX, col=EBX) 生成一顆彈珠（狀態設為 2）
; ---------------------------------------------------------
SpawnBallAt PROC
    push rbx
    push rcx
    push rsi

    cmp eax, 0
    jge r_min_ok
    xor eax, eax
r_min_ok:
    cmp eax, ROWS
    jl r_max_ok
    mov eax, ROWS - 1
r_max_ok:

    cmp ebx, 0
    jge c_min_ok
    xor ebx, ebx
c_min_ok:
    cmp ebx, COLS
    jl c_max_ok
    mov ebx, COLS - 1
c_max_ok:

    lea rsi, g_Balls
    xor rcx, rcx

find_free:
    cmp DWORD PTR [rsi + 0], 0
    je put_ball
    add rsi, BALL_SIZE
    inc rcx
    cmp rcx, MAX_BALLS
    jl find_free
    jmp spawn_end

put_ball:
    mov DWORD PTR [rsi + 0], 2        ; active = 2（本幀不重複移動，幀末轉為 1）
    mov DWORD PTR [rsi + 4], eax      ; prev_row
    mov DWORD PTR [rsi + 8], ebx      ; prev_col
    mov DWORD PTR [rsi + 12], eax     ; curr_row
    mov DWORD PTR [rsi + 16], ebx     ; curr_col
    inc g_ActiveBalls

spawn_end:
    pop rsi
    pop rcx
    pop rbx
    ret
SpawnBallAt ENDP

; ---------------------------------------------------------
; 內部輔助：將事件推入佇列 (EAX = code, EDX = val)
; ---------------------------------------------------------
PushAsmEvent PROC
    push rbx
    push rcx
    push rsi

    mov ecx, g_EventCount
    cmp ecx, 64
    jge queue_full

    movsxd rbx, ecx
    lea rsi, g_EventCodes
    mov DWORD PTR [rsi + rbx*4], eax
    lea rsi, g_EventVals
    mov DWORD PTR [rsi + rbx*4], edx

    inc ecx
    mov g_EventCount, ecx

queue_full:
    pop rsi
    pop rcx
    pop rbx
    ret
PushAsmEvent ENDP

; ---------------------------------------------------------
; 內部輔助：檢查是否陷入無球且無錢投球的絕境（觸發 HP 救援或 Game Over）
; ---------------------------------------------------------
CheckSurvivalState PROC
    cmp g_GameOver, 0
    jne surv_done

    cmp g_ActiveBalls, 0
    jg surv_done

    cmp g_Score, DROP_COST
    jge surv_done

    ; 分數不足 10 且場上無球 -> 消耗 1 HP 救援或結束遊戲
    mov eax, g_HP
    cmp eax, 1
    jg do_rescue

    ; HP 只剩 1（或 0）-> 歸零並宣告 GAME OVER
    mov g_HP, 0
    mov g_GameOver, 1
    mov eax, 7
    xor edx, edx
    call PushAsmEvent
    jmp surv_done

do_rescue:
    dec eax
    mov g_HP, eax
    mov g_Score, 150
    mov eax, 6
    mov edx, g_HP
    call PushAsmEvent

surv_done:
    ret
CheckSurvivalState ENDP

; ---------------------------------------------------------
; void Asm_ClearEvent(void)
; ---------------------------------------------------------
Asm_ClearEvent PROC
    mov g_EventCount, 0
    ret
Asm_ClearEvent ENDP

; ---------------------------------------------------------
; void Asm_Init(unsigned int seed) -> ECX = seed
; ---------------------------------------------------------
Asm_Init PROC
    push rbp
    mov rbp, rsp
    push rbx
    push rdi

    mov eax, ecx
    test eax, eax
    jnz got_seed
    mov eax, 2463534242
got_seed:
    mov g_RngSeed, eax
    mov g_Score, 150
    mov g_HP, 3
    mov g_EatCount, 0
    mov g_GameOver, 0
    mov g_ActiveBalls, 0
    mov g_DropCount, 1
    mov g_EventCount, 0

    ; 重置 BOSS 任務狀態
    mov g_BossActive, 0
    mov g_BossTimer, 0
    mov g_BossTarget, 120
    mov g_BossProgress, 0
    mov g_BossWave, 1
    mov g_BossCooldown, 110           ; 約 15 秒後首次登場

    ; 初始化 4 項商店價格
    lea rdi, g_ShopCosts
    mov DWORD PTR [rdi + 0], 30       ; [1] Slot +2
    mov DWORD PTR [rdi + 4], 75       ; [2] +1 Split Pin
    mov DWORD PTR [rdi + 8], 60       ; [3] Heal +1 HP
    mov DWORD PTR [rdi + 12], 25      ; [4] Eat (+1 Stage)

    ; 初始化 9 個槽位分數
    lea rdi, g_SlotValues
    mov DWORD PTR [rdi + 0], 2
    mov DWORD PTR [rdi + 4], 5
    mov DWORD PTR [rdi + 8], 10
    mov DWORD PTR [rdi + 12], 25
    mov DWORD PTR [rdi + 16], 100
    mov DWORD PTR [rdi + 20], 25
    mov DWORD PTR [rdi + 24], 10
    mov DWORD PTR [rdi + 28], 5
    mov DWORD PTR [rdi + 32], 2

    lea rdi, g_Balls
    mov rcx, MAX_BALLS * 5
    xor eax, eax
    rep stosd

    lea rdi, g_BoardPins
    mov rcx, PIN_COUNT
    xor eax, eax
    rep stosd

    lea rdi, g_BoardPins
    mov DWORD PTR [rdi + (2 * COLS + 4) * 4], PIN_SPLIT
    mov DWORD PTR [rdi + (4 * COLS + 2) * 4], PIN_SPLIT
    mov DWORD PTR [rdi + (4 * COLS + 6) * 4], PIN_SPLIT

    mov DWORD PTR [rdi + (3 * COLS + 3) * 4], PIN_COIN
    mov DWORD PTR [rdi + (3 * COLS + 5) * 4], PIN_COIN

    pop rdi
    pop rbx
    pop rbp
    ret
Asm_Init ENDP

; ---------------------------------------------------------
; int Asm_SpawnBall(int start_col) -> ECX = start_col
; 回傳 1 代表成功投球並扣 10 分，回傳 0 代表餘額不足或已 Game Over
; ---------------------------------------------------------
Asm_SpawnBall PROC
    push rbp
    mov rbp, rsp
    push rbx
    push rdi

    cmp g_GameOver, 0
    jne spawn_rejected

    mov eax, g_Score
    cmp eax, DROP_COST
    jl spawn_not_enough

    ; 扣除 10 分投球費
    sub eax, DROP_COST
    mov g_Score, eax

    mov ebx, ecx
    mov edi, g_DropCount
    cmp edi, 1
    jge cnt_ok
    mov edi, 1
cnt_ok:

drop_loop:
    test edi, edi
    jle drop_done

    xor eax, eax
    call SpawnBallAt

    dec edi
    jmp drop_loop

drop_done:
    lea rdi, g_Balls
    xor rcx, rcx
activate_spawned:
    cmp rcx, MAX_BALLS
    jge spawn_ok
    cmp DWORD PTR [rdi + 0], 2
    jne next_spawned
    mov DWORD PTR [rdi + 0], 1
next_spawned:
    add rdi, BALL_SIZE
    inc rcx
    jmp activate_spawned

spawn_ok:
    mov eax, 1
    jmp spawn_func_end

spawn_not_enough:
    mov eax, 5
    mov edx, DROP_COST
    call PushAsmEvent

spawn_rejected:
    xor eax, eax

spawn_func_end:
    pop rdi
    pop rbx
    pop rbp
    ret
Asm_SpawnBall ENDP

; ---------------------------------------------------------
; void Asm_Step(void)
; ---------------------------------------------------------
Asm_Step PROC
    push rbp
    mov rbp, rsp
    push rbx
    push rsi
    push rdi
    sub rsp, 40

    cmp g_GameOver, 0
    jne step_exit

    ; 1. 處理限時 BOSS 任務計時器
    cmp g_BossActive, 0
    jne boss_tick_active

    ; BOSS 尚未出現 -> 倒數冷卻
    dec g_BossCooldown
    jg physics_start

    ; 冷卻歸零 -> 啟動限時任務 BOSS（限時 105 ticks ≈ 15 秒）
    mov g_BossActive, 1
    mov g_BossTimer, 105
    mov g_BossProgress, 0
    mov eax, 8
    mov edx, g_BossTarget
    call PushAsmEvent
    jmp physics_start

boss_tick_active:
    dec g_BossTimer
    jg physics_start

    ; BOSS 時間到仍未擊破 -> 失敗扣 1 HP
    mov g_BossActive, 0
    mov g_BossCooldown, 160           ; 約 23 秒後下一波
    mov eax, g_HP
    cmp eax, 1
    jg boss_fail_damage

    mov g_HP, 0
    mov g_GameOver, 1
    mov eax, 10
    xor edx, edx
    call PushAsmEvent
    mov eax, 7
    xor edx, edx
    call PushAsmEvent
    jmp step_exit

boss_fail_damage:
    dec eax
    mov g_HP, eax
    mov eax, 10
    mov edx, g_HP
    call PushAsmEvent

physics_start:
    lea rsi, g_Balls
    xor rcx, rcx

ball_loop:
    cmp rcx, MAX_BALLS
    jge step_done

    cmp DWORD PTR [rsi + 0], 1
    jne next_ball

    ; 備份 curr -> prev
    mov eax, DWORD PTR [rsi + 12]
    mov DWORD PTR [rsi + 4], eax
    mov ebx, DWORD PTR [rsi + 16]
    mov DWORD PTR [rsi + 8], ebx

    ; 往下走 1 層
    inc eax
    mov DWORD PTR [rsi + 12], eax

    ; 取得該格往右權重
    mov eax, DWORD PTR [rsi + 4]
    imul eax, COLS
    add eax, DWORD PTR [rsi + 8]
    lea rdi, g_PinRightWeights
    movsxd r8, eax
    mov r9d, DWORD PTR [rdi + r8*4]

    ; 產生 0..99 亂數
    push rcx
    call NextRand
    pop rcx
    xor edx, edx
    mov r8d, 100
    div r8d

    ; 12% 機率垂直直落
    cmp edx, 12
    jl clamp_col

    ; 依權重計算往右門檻
    imul r9d, 88
    mov eax, r9d
    mov r10d, edx
    xor edx, edx
    mov r8d, 100
    div r8d
    add eax, 12

    cmp r10d, eax
    jl go_right

go_left:
    dec ebx
    jmp clamp_col

go_right:
    inc ebx

clamp_col:
    cmp ebx, 0
    jge check_right_bound
    xor ebx, ebx
    jmp store_col

check_right_bound:
    cmp ebx, COLS
    jl store_col
    mov ebx, COLS - 1

store_col:
    mov DWORD PTR [rsi + 16], ebx

    ; 檢查是否掉到底部槽位
    mov eax, DWORD PTR [rsi + 12]
    cmp eax, ROWS
    jge land_in_slot

    ; 檢查釘子效果
    lea rdi, g_BoardPins
    mov eax, DWORD PTR [rsi + 12]
    mov edx, COLS
    mul edx
    add eax, ebx
    movsxd rdx, eax
    mov eax, DWORD PTR [rdi + rdx*4]

    cmp eax, PIN_SPLIT
    je hit_split_pin

    cmp eax, PIN_COIN
    je hit_coin_pin

    jmp next_ball

hit_split_pin:
    push rcx
    mov eax, DWORD PTR [rsi + 12]
    call SpawnBallAt
    mov eax, 2
    mov edx, 1
    call PushAsmEvent
    pop rcx
    jmp next_ball

hit_coin_pin:
    add g_Score, 3
    ; 若 BOSS 任務進行中，金幣釘得分也計入任務進度
    cmp g_BossActive, 0
    je coin_event
    add g_BossProgress, 3
    call CheckBossClear
coin_event:
    mov eax, 3
    mov edx, 3
    call PushAsmEvent
    jmp next_ball

land_in_slot:
    lea rdi, g_SlotValues
    movsxd rdx, ebx
    mov eax, DWORD PTR [rdi + rdx*4]
    add g_Score, eax

    mov edx, eax
    mov eax, 1
    call PushAsmEvent

    ; 若 BOSS 任務進行中，進槽得分計入任務進度
    cmp g_BossActive, 0
    je slot_cleanup
    add g_BossProgress, edx
    call CheckBossClear

slot_cleanup:
    mov DWORD PTR [rsi + 0], 0
    dec g_ActiveBalls

next_ball:
    add rsi, BALL_SIZE
    inc rcx
    jmp ball_loop

step_done:
    lea rsi, g_Balls
    xor rcx, rcx
activate_new_loop:
    cmp rcx, MAX_BALLS
    jge check_survival
    cmp DWORD PTR [rsi + 0], 2
    jne next_activate
    mov DWORD PTR [rsi + 0], 1
next_activate:
    add rsi, BALL_SIZE
    inc rcx
    jmp activate_new_loop

check_survival:
    call CheckSurvivalState

step_exit:
    add rsp, 40
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret
Asm_Step ENDP

; ---------------------------------------------------------
; 內部輔助：檢查 BOSS 任務進度是否達標
; ---------------------------------------------------------
CheckBossClear PROC
    mov eax, g_BossProgress
    cmp eax, g_BossTarget
    jl boss_not_yet

    ; 達成任務目標 -> 獎勵 +80 分、若 HP < 3 則回 1 血、提升下一波難度
    mov g_BossActive, 0
    mov g_BossCooldown, 175
    add g_Score, 80

    mov eax, g_HP
    cmp eax, 3
    jge boss_no_heal
    inc eax
    mov g_HP, eax
boss_no_heal:
    inc g_BossWave
    add g_BossTarget, 60

    mov eax, 9
    mov edx, 80
    call PushAsmEvent

boss_not_yet:
    ret
CheckBossClear ENDP

; ---------------------------------------------------------
; int Asm_BuyUpgrade(int item_id) -> ECX = item_id (1..4)
; [1]=Slot+2, [2]=+1 Split Pin, [3]=Heal +1 HP, [4]=Eat (+1 Stage)
; ---------------------------------------------------------
Asm_BuyUpgrade PROC
    push rbp
    mov rbp, rsp
    push rbx
    push rsi
    push rdi
    sub rsp, 40

    ; 若購買 [2] 分裂釘，先檢查場上是否已達上限 (8 顆)
    cmp ecx, 2
    jne check_heal_cap
    lea rdi, g_BoardPins
    xor rcx, rcx
    xor eax, eax
count_split_loop:
    cmp DWORD PTR [rdi + rcx*4], PIN_SPLIT
    jne next_count_split
    inc eax
next_count_split:
    inc rcx
    cmp rcx, PIN_COUNT
    jl count_split_loop
    cmp eax, 8
    jge split_already_max
    mov ecx, 2                        ; 還原 item_id = 2

check_heal_cap:
    ; 若購買 [3] 回血，先檢查是否已滿血 (HP >= 3)
    cmp ecx, 3
    jne check_cost
    cmp g_HP, 3
    jge hp_already_full

check_cost:
    lea rsi, g_ShopCosts
    mov eax, ecx
    dec eax
    movsxd rdx, eax
    mov ebx, DWORD PTR [rsi + rdx*4]

    mov eax, g_Score
    cmp eax, ebx
    jl not_enough_money

    ; 扣款
    sub eax, ebx
    mov g_Score, eax

    cmp ecx, 1
    je upg_slot_boost
    cmp ecx, 2
    je upg_split_pin
    cmp ecx, 3
    je upg_heal_hp
    cmp ecx, 4
    je upg_eat_pet
    jmp buy_success

upg_slot_boost:
    add DWORD PTR [rsi + 0], 15
    lea rdi, g_SlotValues
    xor rcx, rcx
boost_loop:
    add DWORD PTR [rdi + rcx*4], 2
    inc rcx
    cmp rcx, COLS
    jl boost_loop

    mov eax, 4
    mov edx, 1
    call PushAsmEvent
    jmp buy_success

upg_split_pin:
    add DWORD PTR [rsi + 4], 50       ; 每次購買漲價 +50
    call NextRand
    xor edx, edx
    mov ecx, 63                       ; Row 1..7 共 63 格 (索引 9..71)
    div ecx                           ; EDX = 隨機起始偏移 0..62
    mov r8d, edx
    xor r9d, r9d
    lea rdi, g_BoardPins

find_normal_pin:
    mov eax, r8d
    add eax, r9d
    cmp eax, 63
    jl idx_no_wrap
    sub eax, 63
idx_no_wrap:
    add eax, COLS                     ; 偏移 +9，確保只落在 Row 1..7
    movsxd rcx, eax
    cmp DWORD PTR [rdi + rcx*4], PIN_NORMAL
    je set_new_split

    inc r9d
    cmp r9d, 63
    jl find_normal_pin
    jmp buy_success

set_new_split:
    mov DWORD PTR [rdi + rcx*4], PIN_SPLIT
    mov eax, 4
    mov edx, 2
    call PushAsmEvent
    jmp buy_success

upg_heal_hp:
    add DWORD PTR [rsi + 8], 20
    inc g_HP
    mov eax, 4
    mov edx, 3
    call PushAsmEvent
    jmp buy_success

upg_eat_pet:
    add DWORD PTR [rsi + 12], 10
    inc g_EatCount
    mov eax, 4
    mov edx, 4
    call PushAsmEvent
    jmp buy_success

split_already_max:
    mov eax, 5
    mov edx, -2                       ; -2 代表分裂釘已達上限 8 顆
    call PushAsmEvent
    xor eax, eax
    jmp buy_exit

hp_already_full:
    mov eax, 5
    mov edx, -1                       ; -1 代表 HP 已滿
    call PushAsmEvent
    xor eax, eax
    jmp buy_exit

not_enough_money:
    mov eax, 5
    mov edx, ebx
    call PushAsmEvent
    xor eax, eax
    jmp buy_exit

buy_fail:
    xor eax, eax
    jmp buy_exit

buy_success:
    ; 購買後檢查是否把分數花光且場上無球，立即觸發生存判定
    call CheckSurvivalState
    mov eax, 1

buy_exit:
    add rsp, 40
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret
Asm_BuyUpgrade ENDP

; ---------------------------------------------------------
; int Asm_RerollSplitPins(void)
; 花費 50 分將場上 8 顆分裂釘重新隨機分布於 Row 1..7
; ---------------------------------------------------------
Asm_RerollSplitPins PROC
    push rbp
    mov rbp, rsp
    push rbx
    push rsi
    push rdi
    sub rsp, 40

    cmp g_GameOver, 0
    jne reroll_fail

    ; 檢查是否為滿額狀態 (Split Pins >= 8)
    lea rdi, g_BoardPins
    xor rcx, rcx
    xor eax, eax
reroll_count_loop:
    cmp DWORD PTR [rdi + rcx*4], PIN_SPLIT
    jne reroll_next_cnt
    inc eax
reroll_next_cnt:
    inc rcx
    cmp rcx, PIN_COUNT
    jl reroll_count_loop

    cmp eax, 8
    jl reroll_fail

    ; 檢查分數是否足夠 50 分
    mov eax, g_Score
    cmp eax, 50
    jl reroll_no_money

    ; 扣款 50 分
    sub eax, 50
    mov g_Score, eax

    ; 清除場上所有舊的分裂釘（保留金幣釘 PIN_COIN）
    xor rcx, rcx
reroll_clear_loop:
    cmp DWORD PTR [rdi + rcx*4], PIN_SPLIT
    jne reroll_next_clear
    mov DWORD PTR [rdi + rcx*4], PIN_NORMAL
reroll_next_clear:
    inc rcx
    cmp rcx, PIN_COUNT
    jl reroll_clear_loop

    ; 重新在 Row 1..7 (索引 9..71) 隨機生成 8 顆分裂釘
    mov ebx, 8
reroll_place_loop:
    test ebx, ebx
    jle reroll_done

    call NextRand
    xor edx, edx
    mov ecx, 63
    div ecx
    mov r8d, edx
    xor r9d, r9d

reroll_find_slot:
    mov eax, r8d
    add eax, r9d
    cmp eax, 63
    jl reroll_no_wrap
    sub eax, 63
reroll_no_wrap:
    add eax, COLS
    movsxd rcx, eax
    cmp DWORD PTR [rdi + rcx*4], PIN_NORMAL
    je reroll_set_pin

    inc r9d
    cmp r9d, 63
    jl reroll_find_slot
    jmp reroll_done

reroll_set_pin:
    mov DWORD PTR [rdi + rcx*4], PIN_SPLIT
    dec ebx
    jmp reroll_place_loop

reroll_done:
    mov eax, 4
    mov edx, 5                        ; val = 5 代表分裂釘重製洗牌成功
    call PushAsmEvent
    call CheckSurvivalState
    mov eax, 1
    jmp reroll_exit

reroll_no_money:
    mov eax, 5
    mov edx, 50
    call PushAsmEvent

reroll_fail:
    xor eax, eax

reroll_exit:
    add rsp, 40
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret
Asm_RerollSplitPins ENDP

END