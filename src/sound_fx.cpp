#include "sound_fx.h"
#include <cmath>
#include <cstdlib>

// 內部輔助：用正弦波/方波與指數衰減包絡線即時生成 Sound
static Sound CreateSynthSound(float freqStart, float freqEnd, float durationSec, float volume, bool squareWave = false)
{
    const int sampleRate = 44100;
    int sampleCount = static_cast<int>(sampleRate * durationSec);
    if (sampleCount < 1)
        sampleCount = 1;

    short *data = static_cast<short *>(std::malloc(sampleCount * sizeof(short)));
    float phase = 0.0f;

    for (int i = 0; i < sampleCount; i++)
    {
        float t = static_cast<float>(i) / static_cast<float>(sampleCount);
        float freq = freqStart + (freqEnd - freqStart) * t;
        phase += (2.0f * 3.14159265f * freq) / static_cast<float>(sampleRate);

        float waveVal = std::sin(phase);
        if (squareWave)
        {
            waveVal = (waveVal >= 0.0f) ? 0.65f : -0.65f;
        }

        // 快速起音 + 平滑衰減，避免爆音
        float env = (1.0f - t) * (1.0f - t);
        if (i < 120)
            env *= (static_cast<float>(i) / 120.0f);

        float sample = waveVal * env * volume * 32767.0f;
        if (sample > 32767.0f)
            sample = 32767.0f;
        if (sample < -32768.0f)
            sample = -32768.0f;
        data[i] = static_cast<short>(sample);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(sampleCount);
    w.sampleRate = sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = data;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w); // 釋放暫存 Wave 記憶體
    return snd;
}

void Audio_Init(GameAudio &audio)
{
    InitAudioDevice();
    if (!IsAudioDeviceReady())
    {
        audio.initialized = false;
        return;
    }

    audio.initialized = true;
    audio.muted = false;

    // 1. 合成所有遊戲事件音效
    audio.sfxDrop = CreateSynthSound(520.0f, 260.0f, 0.09f, 0.35f, false);       // 投球：清脆下滑音
    audio.sfxSplit = CreateSynthSound(660.0f, 1320.0f, 0.14f, 0.32f, true);      // 分裂釘：雙倍高音
    audio.sfxCoin = CreateSynthSound(987.77f, 1318.51f, 0.16f, 0.38f, false);    // 金幣釘：B5 -> E6 叮咚
    audio.sfxSlotLow = CreateSynthSound(330.0f, 440.0f, 0.18f, 0.35f, false);    // 一般進槽
    audio.sfxSlotHigh = CreateSynthSound(523.25f, 1046.5f, 0.42f, 0.50f, true);  // 中央大獎進槽
    audio.sfxBuy = CreateSynthSound(440.0f, 880.0f, 0.20f, 0.38f, true);         // 商店購買成功
    audio.sfxError = CreateSynthSound(180.0f, 130.0f, 0.18f, 0.35f, true);       // 餘額不足/滿血提示
    audio.sfxBossAlert = CreateSynthSound(220.0f, 440.0f, 0.55f, 0.45f, true);   // BOSS 登場警報
    audio.sfxBossWin = CreateSynthSound(523.25f, 1318.51f, 0.50f, 0.50f, false); // BOSS 擊破勝利音
    audio.sfxDamage = CreateSynthSound(300.0f, 95.0f, 0.38f, 0.48f, true);       // 扣 HP 警報
    audio.sfxGameOver = CreateSynthSound(260.0f, 65.0f, 0.85f, 0.55f, true);     // Game Over 低沉音

    // 2. 若 assets/bgm.mp3 或 assets/bgm.ogg 存在則優先載入外部音樂
    if (FileExists("assets/bgm.mp3"))
    {
        audio.externalBgm = LoadMusicStream("assets/bgm.mp3");
        audio.hasExternalBgm = (audio.externalBgm.ctxData != nullptr);
    }
    else if (FileExists("assets/bgm.ogg"))
    {
        audio.externalBgm = LoadMusicStream("assets/bgm.ogg");
        audio.hasExternalBgm = (audio.externalBgm.ctxData != nullptr);
    }

    if (audio.hasExternalBgm)
    {
        SetMusicVolume(audio.externalBgm, 0.35f);
        PlayMusicStream(audio.externalBgm);
    }
}

void Audio_Update(GameAudio &audio, float dt, bool bossActive, bool gameOver)
{
    if (!audio.initialized || audio.muted)
        return;

    if (audio.hasExternalBgm)
    {
        UpdateMusicStream(audio.externalBgm);
        return;
    }

    // 沒有外部 BGM 時，用輕快的五聲音階合成街機節拍（BOSS 戰時節奏加快！）
    if (gameOver)
        return;

    float stepInterval = bossActive ? 0.22f : 0.34f;
    audio.bgmTimer += dt;
    if (audio.bgmTimer >= stepInterval)
    {
        audio.bgmTimer -= stepInterval;

        // C 大調輕快五聲音階循環旋律 (C4, E4, G4, A4, G4, E4, D4, G4)
        static const float normalNotes[8] = {261.63f, 329.63f, 392.00f, 440.00f, 392.00f, 329.63f, 293.66f, 392.00f};
        // BOSS 戰緊張半音階循環
        static const float bossNotes[8] = {220.00f, 233.08f, 261.63f, 233.08f, 293.66f, 261.63f, 233.08f, 196.00f};

        float noteFreq = bossActive ? bossNotes[audio.bgmStep % 8] : normalNotes[audio.bgmStep % 8];
        audio.bgmStep++;

        // 動態播放極輕柔的背景音符（不搶走音效風采）
        static Sound bgmNote{};
        static bool hasPrevNote = false;
        if (hasPrevNote)
        {
            UnloadSound(bgmNote);
        }
        bgmNote = CreateSynthSound(noteFreq, noteFreq * 0.99f, stepInterval * 0.85f, 0.11f, false);
        PlaySound(bgmNote);
        hasPrevNote = true;
    }
}

void Audio_ToggleMute(GameAudio &audio)
{
    if (!audio.initialized)
        return;
    audio.muted = !audio.muted;
    SetMasterVolume(audio.muted ? 0.0f : 1.0f);
}

void Audio_Close(GameAudio &audio)
{
    if (!audio.initialized)
        return;

    if (audio.hasExternalBgm)
    {
        UnloadMusicStream(audio.externalBgm);
    }

    UnloadSound(audio.sfxDrop);
    UnloadSound(audio.sfxSplit);
    UnloadSound(audio.sfxCoin);
    UnloadSound(audio.sfxSlotLow);
    UnloadSound(audio.sfxSlotHigh);
    UnloadSound(audio.sfxBuy);
    UnloadSound(audio.sfxError);
    UnloadSound(audio.sfxBossAlert);
    UnloadSound(audio.sfxBossWin);
    UnloadSound(audio.sfxDamage);
    UnloadSound(audio.sfxGameOver);

    CloseAudioDevice();
    audio.initialized = false;
}