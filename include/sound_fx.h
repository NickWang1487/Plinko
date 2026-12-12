#pragma once
#include "raylib.h"

struct GameAudio
{
    bool initialized = false;
    bool muted = false;
    bool hasExternalBgm = false;
    Music externalBgm{};

    Sound sfxDrop{};
    Sound sfxSplit{};
    Sound sfxCoin{};
    Sound sfxSlotLow{};
    Sound sfxSlotHigh{};
    Sound sfxBuy{};
    Sound sfxError{};
    Sound sfxBossAlert{};
    Sound sfxBossWin{};
    Sound sfxDamage{};
    Sound sfxGameOver{};

    // 內建合成背景音樂計時器
    float bgmTimer = 0.0f;
    int bgmStep = 0;
};

void Audio_Init(GameAudio &audio);
void Audio_Update(GameAudio &audio, float dt, bool bossActive, bool gameOver);
void Audio_ToggleMute(GameAudio &audio);
void Audio_Close(GameAudio &audio);