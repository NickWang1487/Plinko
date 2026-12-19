; MASM 64-bit (ml64) - 物理步進、破產處理、BOSS 任務與 4 項商店邏輯

MAX_BALLS       EQU 128
ROWS            EQU 8
COLS            EQU 9
BALL_SIZE       EQU 20
PIN_COUNT       EQU (ROWS * COLS)
DROP_COST       EQU 10
COIN_CYCLE_TICKS EQU 140     ; 約 20 秒（7 ticks/s * 20s）
COIN_ACTIVE_START EQU 105    ; 約 15 秒後開始生效，持續約 5 秒（105..139）

PIN_NORMAL EQU 0
PIN_SPLIT  EQU 1
PIN_COIN   EQU 2

EXTERN g_Score:DWORD
EXTERN g_HighScore:DWORD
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
EXTERN g_EndlessMode:DWORD
EXTERN g_CoinCycleTimer:DWORD

.code

PUBLIC Asm_Init
PUBLIC Asm_SpawnBall
PUBLIC Asm_Step
PUBLIC Asm_BuyUpgrade
PUBLIC Asm_ClearEvent
PUBLIC Asm_ContinueGame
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
; 內部輔助：取得目前 g_SlotValues[0..COLS-1] 的最大值 -> EAX
; ---------------------------------------------------------
GetMaxSlotValue PROC
    push rbx
    push rcx
    push rsi

    lea rsi, g_SlotValues
    mov eax, DWORD PTR [rsi + 0]
    mov rcx, 1

max_slot_loop:
    cmp rcx, COLS
    jge max_slot_done
    mov ebx, DWORD PTR [rsi + rcx*4]
    cmp ebx, eax
    jle max_slot_next
    mov eax, ebx
max_slot_next:
    inc rcx
    jmp max_slot_loop

max_slot_done:
    pop rsi
    pop rcx
    pop rbx
    ret
GetMaxSlotValue ENDP

; ---------------------------------------------------------
; 內部輔助：檢查金幣釘目前是否在 5 秒啟用視窗（105..139）-> EAX=1/0
; ---------------------------------------------------------
IsCoinPinActive PROC
    mov eax, g_CoinCycleTimer
    cmp eax, COIN_ACTIVE_START
    jl coin_inactive
    mov eax, 1
    ret
coin_inactive:
    xor eax, eax
    ret
IsCoinPinActive ENDP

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
    mov DWORD PTR [rsi + 0], 2
    mov DWORD PTR [rsi + 4], eax
    mov DWORD PTR [rsi + 8], ebx
    mov DWORD PTR [rsi + 12], eax
    mov DWORD PTR [rsi + 16], ebx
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
; 內部輔助：檢查是否破產（無球且分數低於投球成本，扣 HP 或 Game Over）
; ---------------------------------------------------------
CheckSurvivalState PROC
    cmp g_GameOver, 0
    jne surv_done

    cmp g_ActiveBalls, 0
    jg surv_done

    cmp g_Score, DROP_COST
    jge surv_done

    mov eax, g_HP
    cmp eax, 1
    jg do_rescue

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

; Keep the best score reached during the current run.
UpdateHighScore PROC
    mov eax, g_Score
    cmp eax, g_HighScore
    jle high_score_done
    mov g_HighScore, eax
high_score_done:
    ret
UpdateHighScore ENDP

; ---------------------------------------------------------
; void Asm_Init(void)
; ---------------------------------------------------------
Asm_Init PROC
    push rbp
    mov rbp, rsp
    push rbx
    push rdi

    mov g_RngSeed, 2463534242
    mov g_Score, 150
    mov g_HighScore, 150
    mov g_HP, 3
    mov g_EatCount, 0
    mov g_GameOver, 0
    mov g_ActiveBalls, 0
    mov g_DropCount, 1
    mov g_EventCount, 0
    mov g_EndlessMode, 0
    mov g_CoinCycleTimer, 0

    ; 重置 12-BOSS 任務狀態
    mov g_BossActive, 0
    mov g_BossTimer, 0
    mov g_BossTarget, 120
    mov g_BossProgress, 0
    mov g_BossWave, 1
    mov g_BossCooldown, 50

    ; 初始化 4 項商店價格
    lea rdi, g_ShopCosts
    mov DWORD PTR [rdi + 0], 30       ; [1] Slot +2
    mov DWORD PTR [rdi + 4], 75       ; [2] +1 Split Pin
    mov DWORD PTR [rdi + 8], 60       ; [3] Heal +1 HP
    mov DWORD PTR [rdi + 12], 25      ; [4] Eat (+1 Stage, 指數成長)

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

    ; 清空盤面後，放置兩顆金幣釘（配合 20 秒週期與最高槽分）
    lea rdi, g_BoardPins
    mov rcx, PIN_COUNT
    xor eax, eax
    rep stosd

    lea rdi, g_BoardPins
    mov DWORD PTR [rdi + (3 * COLS + 3) * 4], PIN_COIN
    mov DWORD PTR [rdi + (3 * COLS + 5) * 4], PIN_COIN

    pop rdi
    pop rbx
    pop rbp
    ret
Asm_Init ENDP

; ---------------------------------------------------------
; int Asm_SpawnBall(int start_col) -> ECX = start_col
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

    ; 0. 推進金幣釘 20 秒週期計時器
    mov eax, g_CoinCycleTimer
    inc eax
    cmp eax, COIN_CYCLE_TICKS
    jl store_coin_timer
    xor eax, eax
store_coin_timer:
    mov g_CoinCycleTimer, eax

    ; 1. 處理限時 BOSS 任務計時器
    cmp g_BossActive, 0
    jne boss_tick_active

dec g_BossCooldown
    jg physics_start

    ; 啟動 BOSS 任務：小 BOSS = 當前最高洞口分數 * 10；大 BOSS（第 4/8/12 隻）= 本局最高分 + 2
    mov eax, g_BossWave
    dec eax
    xor edx, edx
    mov ecx, 12
    div ecx
    inc edx                     ; EDX = cycleBoss (1..12)

    cmp edx, 4
    je calc_big_boss_target
    cmp edx, 8
    je calc_big_boss_target
    cmp edx, 12
    je calc_big_boss_target

    ; 小 BOSS 目標分：目前最高洞口分數 * 10（保底 10）
    call GetMaxSlotValue
    imul eax, 10
    cmp eax, 10
    jge store_boss_target
    mov eax, 10
    jmp store_boss_target

calc_big_boss_target:
    ; 大 BOSS 目標分：本局最高分 + 2
    mov eax, g_HighScore
    add eax, 2

store_boss_target:
    mov g_BossTarget, eax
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
    mov g_BossCooldown, 50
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

    mov eax, DWORD PTR [rsi + 12]
    mov DWORD PTR [rsi + 4], eax
    mov ebx, DWORD PTR [rsi + 16]
    mov DWORD PTR [rsi + 8], ebx

    inc eax
    mov DWORD PTR [rsi + 12], eax

    mov eax, DWORD PTR [rsi + 4]
    imul eax, COLS
    add eax, DWORD PTR [rsi + 8]
    lea rdi, g_PinRightWeights
    movsxd r8, eax
    mov r9d, DWORD PTR [rdi + r8*4]

    push rcx
    call NextRand
    pop rcx
    xor edx, edx
    mov r8d, 100
    div r8d

    cmp edx, 12
    jl clamp_col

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

    mov eax, DWORD PTR [rsi + 12]
    cmp eax, ROWS
    jge land_in_slot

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
    push rcx
    call IsCoinPinActive
    test eax, eax
    jz coin_not_active

    call GetMaxSlotValue
    mov edx, eax
    add g_Score, edx
    call UpdateHighScore

    cmp g_BossActive, 0
    je coin_push_ev
    add g_BossProgress, edx
    call CheckBossClear

coin_push_ev:
    mov eax, 3
    call PushAsmEvent

coin_not_active:
    pop rcx
    jmp next_ball

land_in_slot:
    lea rdi, g_SlotValues
    movsxd rdx, ebx
    mov eax, DWORD PTR [rdi + rdx*4]
    add g_Score, eax

    mov edx, eax
    call UpdateHighScore
    mov eax, 1
    call PushAsmEvent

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
; 內部輔助：檢查 BOSS 任務進度是否達標（不回血、第 12 隻觸發通關結算）
; ---------------------------------------------------------
CheckBossClear PROC
    mov eax, g_BossProgress
    cmp eax, g_BossTarget
    jl boss_not_yet

    ; 擊敗 BOSS：給分數獎勵，不回血
    mov g_BossActive, 0
    mov g_BossCooldown, 50
    add g_Score, 80
    call UpdateHighScore

    mov eax, 9
    mov edx, 80
    call PushAsmEvent

    ; 判斷是否為第 12 隻 BOSS（非無盡模式時觸發通關結算 g_GameOver = 2）
    cmp g_BossWave, 12
    jne advance_next_boss
    cmp g_EndlessMode, 0
    jne advance_next_boss

    mov g_GameOver, 2
    mov eax, 11
    xor edx, edx
    call PushAsmEvent
    ret

advance_next_boss:
    inc g_BossWave
    add g_BossTarget, 60

boss_not_yet:
    ret
CheckBossClear ENDP

; ---------------------------------------------------------
; int Asm_BuyUpgrade(int item_id) -> ECX = item_id (1..4)
; ---------------------------------------------------------
Asm_BuyUpgrade PROC
    push rbp
    mov rbp, rsp
    push rbx
    push rsi
    push rdi
    sub rsp, 40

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
    mov ecx, 2

check_heal_cap:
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
    add DWORD PTR [rsi + 4], 50
    call NextRand
    xor edx, edx
    mov ecx, 63
    div ecx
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
    add eax, COLS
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
    ; 溫和成長：新價格 = 舊價格 * 1.25 + 10（並設上限 9999 防溢位）
    mov eax, DWORD PTR [rsi + 12]
    mov ebx, eax
    shr ebx, 2                        ; ebx = 舊價格 / 4 (25%)
    add eax, ebx                      ; eax = 舊價格 * 1.25
    add eax, 10                       ; 固定 +10 確保前期也有漸進感
    cmp eax, 9999
    jle eat_store_price
    mov eax, 9999
eat_store_price:
    mov DWORD PTR [rsi + 12], eax

    inc g_EatCount
    mov eax, 4
    mov edx, 4
    call PushAsmEvent
    jmp buy_success

split_already_max:
    mov eax, 5
    mov edx, -2
    call PushAsmEvent
    xor eax, eax
    jmp buy_exit

hp_already_full:
    mov eax, 5
    mov edx, -1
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

    mov eax, g_Score
    cmp eax, 50
    jl reroll_no_money

    sub eax, 50
    mov g_Score, eax

    xor rcx, rcx
reroll_clear_loop:
    cmp DWORD PTR [rdi + rcx*4], PIN_SPLIT
    jne reroll_next_clear
    mov DWORD PTR [rdi + rcx*4], PIN_NORMAL
reroll_next_clear:
    inc rcx
    cmp rcx, PIN_COUNT
    jl reroll_clear_loop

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
    jl reroll_scan_next
    xor r9d, r9d
reroll_scan_next:
    ; There are 63 eligible cells and at most two coin pins, so a normal
    ; cell always exists. Keep scanning until one is found to guarantee all 8.
    jmp reroll_find_slot

reroll_set_pin:
    mov DWORD PTR [rdi + rcx*4], PIN_SPLIT
    dec ebx
    jmp reroll_place_loop

reroll_done:
    mov eax, 4
    mov edx, 5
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

; ---------------------------------------------------------
; void Asm_ContinueGame(void)
; ---------------------------------------------------------
Asm_ContinueGame PROC
    cmp g_GameOver, 2
    je continue_from_victory
    cmp g_GameOver, 1
    je continue_from_defeat
    ret

continue_from_victory:
    mov g_EndlessMode, 1
    inc g_BossWave
    add g_BossTarget, 60
    mov g_BossActive, 0
    mov g_BossCooldown, 110
    mov g_GameOver, 0
    ret

continue_from_defeat:
    mov g_HP, 3
    mov g_Score, 150
    mov g_GameOver, 0
    ret
Asm_ContinueGame ENDP

END
