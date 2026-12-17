// =============================================================================
//  Config.h  ·  全局规则常量
//  ---------------------------------------------------------------------------
//  调平衡只改这里：波次数量、初始耐久、初始塔点数、准备时间、地图布局。
// =============================================================================
#pragma once

#include "Types.h"

namespace cwd {
namespace config {

// 画布与地图布局 -------------------------------------------------------------
inline constexpr int   kCanvasW       = 1440;
inline constexpr int   kCanvasH       = 810;

inline constexpr int   kRows          = 10;
inline constexpr int   kCols          = 18;
inline constexpr float kCell          = 50.0f;
inline constexpr float kMapX          = 48.0f;
inline constexpr float kMapY          = 124.0f;
inline constexpr float kMapW          = kCols * kCell; // 900
inline constexpr float kMapH          = kRows * kCell; // 550

// 右侧 HUD
inline constexpr float kPanelX        = 972.0f;
inline constexpr float kPanelY        = 124.0f;
inline constexpr float kPanelW        = 420.0f;
inline constexpr float kPanelH        = 646.0f;

// 游戏规则 -------------------------------------------------------------------
inline constexpr int   kTotalWaves    = 8;
inline constexpr int   kStartHP       = 100;
inline constexpr int   kStartPoints   = 220;
inline constexpr float kFirstPrep     = 8.0f;
inline constexpr float kBetweenPrep   = 6.0f;

// 无尽模式：一天 = 10 波，昼夜按天循环。
inline constexpr int   kWavesPerDay   = 10;
// 大 BOSS 前期（第 1 天，10 波以内）血量下调 2000，减轻开局压力。
inline constexpr float kEarlyBossHpCut = 2000.0f;
inline constexpr float kEventChance   = 0.35f;  // 每波开始触发随机事件的概率
// 提前开波奖励 = kSkipBase + 剩余准备秒数 × kSkipPerSec（越早开波越划算）。
inline constexpr int   kSkipBase      = 12;
inline constexpr float kSkipPerSec    = 3.5f;

// 进攻路线数量：0 号主路（上方入口）+ 1 号侧路（左方入口）
inline constexpr int   kRouteCount    = 2;
// 终点答卷数量：左下 + 右下各一份
inline constexpr int   kEndCount      = 2;

// 怪物随波次“全面升级”：每一波全体怪物的血量 / 移速按此系数成长。
// 与波次表里的单组缩放相乘，构成完整的难度曲线。
inline float waveHpScale(int wave) {
    return 1.0f + 0.25f * static_cast<float>(wave - 1);
}
inline float waveSpeedScale(int wave) {
    return 1.0f + 0.045f * static_cast<float>(wave - 1);
}

inline constexpr int   kWaveClearBase = 45;
inline constexpr int   kWaveClearStep = 12;

// 战斗手感 -------------------------------------------------------------------
inline constexpr float kMaxFrameDt    = 0.05f;  // 单帧最多推进 50ms，防卡帧穿怪
inline constexpr float kProjectileHit = 10.0f;  // 抛射物命中半径（像素）
inline constexpr float kEps           = 0.001f;

// 数值边界 -------------------------------------------------------------------
inline constexpr int   kMaxTowers     = 80;
inline constexpr int   kMaxMonsters   = 240;
inline constexpr int   kMaxEffects    = 400;

// 日志与调试 -----------------------------------------------------------------
inline constexpr bool  kShowDebugGrid = false;

} // namespace config
} // namespace cwd
