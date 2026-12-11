// =============================================================================
//  Sound.h  ·  轻量音效（A 模块）
//  ---------------------------------------------------------------------------
//  用 winmm 的 PlaySound + SND_MEMORY 播放运行时合成的短音效，
//  不依赖任何外部音频文件，也不占位静态资源。F4 一键静音。
// =============================================================================
#pragma once

namespace cwd {
namespace sound {

void placeTower();
void sellTower();
void merge();
void waveStart();
void waveCleared();
void victory();
void defeat();

void setMuted(bool muted);
bool isMuted();

} // namespace sound
} // namespace cwd
