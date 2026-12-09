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

inline constexpr int   kRows          = 9;
inline constexpr int   kCols          = 16;
inline constexpr float kCell          = 56.0f;
inline constexpr float kMapX          = 48.0f;
inline constexpr float kMapY          = 124.0f;
inline constexpr float kMapW          = kCols * kCell; // 896
inline constexpr float kMapH          = kRows * kCell; // 504

// 右侧 HUD
inline constexpr float kPanelX        = 972.0f;
inline constexpr float kPanelY        = 124.0f;
inline constexpr float kPanelW        = 420.0f;
inline constexpr float kPanelH        = 646.0f;

// 游戏规则 -------------------------------------------------------------------
inline constexpr int   kTotalWaves    = 5;
inline constexpr int   kStartHP       = 100;
inline constexpr int   kStartPoints   = 280;
inline constexpr float kFirstPrep     = 8.0f;
inline constexpr float kBetweenPrep   = 6.0f;
inline constexpr float kSkipBonus     = 30.0f;

inline constexpr int   kWaveClearBase = 65;
inline constexpr int   kWaveClearStep = 15;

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
