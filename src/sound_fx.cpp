#include "sound_fx.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

static std::string ToLowerCopy(const std::string &s)
{
    std::string out = s;
    for (char &c : out)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

static bool HasAudioExtension(const std::string &path)
{
    std::string low = ToLowerCopy(path);
    return (low.size() >= 4 &&
            (low.substr(low.size() - 4) == ".mp3" ||
             low.substr(low.size() - 4) == ".ogg" ||
             low.substr(low.size() - 4) == ".wav"));
}

static bool LoadTrackAt(GameAudio &audio, int index)
{
    if (audio.playlist.empty())
        return false;

    if (audio.hasExternalBgm)
    {
        StopMusicStream(audio.externalBgm);
        UnloadMusicStream(audio.externalBgm);
        audio.hasExternalBgm = false;
    }

    int count = static_cast<int>(audio.playlist.size());
    index = ((index % count) + count) % count;
    audio.currentTrack = index;

    const std::string &filePath = audio.playlist[audio.currentTrack];
    audio.externalBgm = LoadMusicStream(filePath.c_str());
    if (audio.externalBgm.ctxData != nullptr)
    {
        audio.externalBgm.looping = false; // 播完交由 Audio_Update 自動切下一首
        SetMusicVolume(audio.externalBgm, 0.35f);
        PlayMusicStream(audio.externalBgm);
        audio.hasExternalBgm = true;
        return true;
    }

    return false;
}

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
    audio.playlist.clear();
    audio.currentTrack = -1;

    // 1. 合成所有遊戲事件音效
    audio.sfxDrop = CreateSynthSound(520.0f, 260.0f, 0.09f, 0.35f, false);
    audio.sfxSplit = CreateSynthSound(660.0f, 1320.0f, 0.14f, 0.32f, true);
    audio.sfxCoin = CreateSynthSound(987.77f, 1318.51f, 0.16f, 0.38f, false);
    audio.sfxSlotLow = CreateSynthSound(330.0f, 440.0f, 0.18f, 0.35f, false);
    audio.sfxSlotHigh = CreateSynthSound(523.25f, 1046.5f, 0.42f, 0.50f, true);
    audio.sfxBuy = CreateSynthSound(440.0f, 880.0f, 0.20f, 0.38f, true);
    audio.sfxError = CreateSynthSound(180.0f, 130.0f, 0.18f, 0.35f, true);
    audio.sfxBossAlert = CreateSynthSound(220.0f, 440.0f, 0.55f, 0.45f, true);
    audio.sfxBossWin = CreateSynthSound(523.25f, 1318.51f, 0.50f, 0.50f, false);
    audio.sfxDamage = CreateSynthSound(300.0f, 95.0f, 0.38f, 0.48f, true);
    audio.sfxGameOver = CreateSynthSound(260.0f, 65.0f, 0.85f, 0.55f, true);

    // 2. 掃描 music/ 資料夾裡的音樂檔
    if (DirectoryExists("music"))
    {
        FilePathList files = LoadDirectoryFiles("music");
        for (unsigned int i = 0; i < files.count; i++)
        {
            if (!IsPathFile(files.paths[i]))
                continue;
            std::string p(files.paths[i]);
            if (HasAudioExtension(p))
            {
                audio.playlist.push_back(p);
            }
        }
        UnloadDirectoryFiles(files);
        std::sort(audio.playlist.begin(), audio.playlist.end());
    }

    // 若 music/ 沒有檔案，再備援檢查 assets/bgm.mp3 / assets/bgm.ogg
    if (audio.playlist.empty())
    {
        if (FileExists("assets/bgm.mp3"))
            audio.playlist.push_back("assets/bgm.mp3");
        else if (FileExists("assets/bgm.ogg"))
            audio.playlist.push_back("assets/bgm.ogg");
    }

    if (!audio.playlist.empty())
    {
        LoadTrackAt(audio, 0);
    }
}

void Audio_NextTrack(GameAudio &audio)
{
    if (!audio.initialized || audio.playlist.empty())
        return;
    LoadTrackAt(audio, audio.currentTrack + 1);
}

void Audio_Update(GameAudio &audio, float dt, bool bossActive, bool gameOver)
{
    if (!audio.initialized || audio.muted)
        return;

    if (audio.hasExternalBgm)
    {
        UpdateMusicStream(audio.externalBgm);

        // 若播完或停下來，自動接下一首循環
        if (!IsMusicStreamPlaying(audio.externalBgm) && !audio.playlist.empty())
        {
            LoadTrackAt(audio, audio.currentTrack + 1);
        }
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

        static const float normalNotes[8] = {261.63f, 329.63f, 392.00f, 440.00f, 392.00f, 329.63f, 293.66f, 392.00f};
        static const float bossNotes[8] = {220.00f, 233.08f, 261.63f, 233.08f, 293.66f, 261.63f, 233.08f, 196.00f};

        float noteFreq = bossActive ? bossNotes[audio.bgmStep % 8] : normalNotes[audio.bgmStep % 8];
        audio.bgmStep++;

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
        StopMusicStream(audio.externalBgm);
        UnloadMusicStream(audio.externalBgm);
        audio.hasExternalBgm = false;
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