// =============================================================================
//  Sound.cpp  ·  短音效合成与播放
//  ---------------------------------------------------------------------------
//  每个音效在首次调用时合成为一段 16bit/22050Hz 单声道 PCM，缓存后
//  通过 PlaySound(SND_MEMORY | SND_ASYNC) 播放。音色用「正弦 + 指数衰减 +
//  5ms 起音」生成，短促不刺耳，适合塔防的打击反馈。
// =============================================================================
#include "Sound.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#pragma comment(lib, "winmm.lib")

namespace cwd {
namespace sound {
namespace {

constexpr int kSampleRate = 22050;
constexpr double kPi = 3.14159265358979323846;

bool gMuted = false;

void appendTone(std::vector<int16_t>& samples, double freq, int ms,
                double gain) {
    const int n = kSampleRate * ms / 1000;
    const double duration = ms / 1000.0;
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kSampleRate;
        const double attack =
            std::min(1.0, static_cast<double>(i) / (kSampleRate * 0.005));
        const double env = std::exp(-4.0 * t / duration);
        const double v = std::sin(2.0 * kPi * freq * t) * gain * env * attack;
        samples.push_back(static_cast<int16_t>(std::lround(v * 32767.0)));
    }
}

std::vector<uint8_t> makeWav(const std::vector<int16_t>& samples) {
    const uint32_t dataSize = static_cast<uint32_t>(samples.size() * 2);
    std::vector<uint8_t> wav(44 + dataSize, 0);
    auto put32 = [&](size_t off, uint32_t v) {
        wav[off] = v & 0xFF;
        wav[off + 1] = (v >> 8) & 0xFF;
        wav[off + 2] = (v >> 16) & 0xFF;
        wav[off + 3] = (v >> 24) & 0xFF;
    };
    wav[0] = 'R'; wav[1] = 'I'; wav[2] = 'F'; wav[3] = 'F';
    put32(4, 36 + dataSize);
    wav[8] = 'W'; wav[9] = 'A'; wav[10] = 'V'; wav[11] = 'E';
    wav[12] = 'f'; wav[13] = 'm'; wav[14] = 't'; wav[15] = ' ';
    put32(16, 16);            // fmt 子块大小
    wav[20] = 1; wav[21] = 0; // PCM
    wav[22] = 1; wav[23] = 0; // 单声道
    put32(24, kSampleRate);
    put32(28, kSampleRate * 2); // 字节率
    wav[32] = 2; wav[33] = 0;   // block align
    wav[34] = 16; wav[35] = 0;  // 位深
    wav[36] = 'd'; wav[37] = 'a'; wav[38] = 't'; wav[39] = 'a';
    put32(40, dataSize);
    for (size_t i = 0; i < samples.size(); ++i) {
        const int16_t s = samples[i];
        wav[44 + i * 2] = s & 0xFF;
        wav[44 + i * 2 + 1] = (s >> 8) & 0xFF;
    }
    return wav;
}

void play(const std::vector<uint8_t>& wav) {
    if (gMuted || wav.empty()) return;
    PlaySoundW(reinterpret_cast<LPCWSTR>(wav.data()), nullptr,
               SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

} // namespace

bool isMuted() { return gMuted; }

void setMuted(bool muted) {
    gMuted = muted;
    if (muted) PlaySoundW(nullptr, nullptr, 0); // 停止正在播放的声音
}

void placeTower() {
    static const std::vector<uint8_t> wav = [] {
        std::vector<int16_t> s;
        appendTone(s, 660, 55, 0.42);
        appendTone(s, 880, 70, 0.42);
        return makeWav(s);
    }();
    play(wav);
}

void sellTower() {
    static const std::vector<uint8_t> wav = [] {
        std::vector<int16_t> s;
        appendTone(s, 520, 55, 0.40);
        appendTone(s, 330, 70, 0.40);
        return makeWav(s);
    }();
    play(wav);
}

void merge() {
    static const std::vector<uint8_t> wav = [] {
        std::vector<int16_t> s;
        appendTone(s, 523, 70, 0.42);
        appendTone(s, 659, 70, 0.42);
        appendTone(s, 784, 90, 0.42);
        return makeWav(s);
    }();
    play(wav);
}

void waveStart() {
    static const std::vector<uint8_t> wav = [] {
        std::vector<int16_t> s;
        appendTone(s, 220, 150, 0.40);
        appendTone(s, 330, 180, 0.40);
        return makeWav(s);
    }();
    play(wav);
}

void waveCleared() {
    static const std::vector<uint8_t> wav = [] {
        std::vector<int16_t> s;
        appendTone(s, 523, 70, 0.40);
        appendTone(s, 659, 70, 0.40);
        appendTone(s, 784, 70, 0.40);
        appendTone(s, 1046, 110, 0.40);
        return makeWav(s);
    }();
    play(wav);
}

void victory() {
    static const std::vector<uint8_t> wav = [] {
        std::vector<int16_t> s;
        appendTone(s, 523, 100, 0.42);
        appendTone(s, 659, 100, 0.42);
        appendTone(s, 784, 100, 0.42);
        appendTone(s, 1046, 100, 0.42);
        appendTone(s, 1318, 160, 0.42);
        return makeWav(s);
    }();
    play(wav);
}

void defeat() {
    static const std::vector<uint8_t> wav = [] {
        std::vector<int16_t> s;
        appendTone(s, 392, 120, 0.40);
        appendTone(s, 330, 120, 0.40);
        appendTone(s, 262, 160, 0.40);
        appendTone(s, 196, 220, 0.40);
        return makeWav(s);
    }();
    play(wav);
}

} // namespace sound
} // namespace cwd
