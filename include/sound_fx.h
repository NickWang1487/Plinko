#pragma once
#include "raylib.h"
#include <string>
#include <vector>

struct GameAudio
{
    bool initialized = false;
    bool muted = false;
    bool hasExternalBgm = false;
    Music externalBgm{};

    std::vector<std::string> playlist;
    int currentTrack = -1;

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
void Audio_NextTrack(GameAudio &audio);
void Audio_ToggleMute(GameAudio &audio);
void Audio_Close(GameAudio &audio);