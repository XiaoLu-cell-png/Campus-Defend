// =============================================================================
//  Theme.h  ·  黄白校园风视觉规范
//  ---------------------------------------------------------------------------
//  PPT 的视觉核心：
//      米白纸张 + 细网格 + 赭金线条 + 深墨色宋体标题 + 少量朱砂红印章。
//  游戏里所有颜色、字体、圆角、阴影都从这里取，保证四个模块画出来是同一套 UI。
// =============================================================================
#pragma once

#include <cstdint>

namespace cwd {
namespace theme {

// -----------------------------------------------------------------------------
// 纸张与墨色
// -----------------------------------------------------------------------------
inline constexpr std::uint32_t kPaper        = 0xFFFBF7EC; // 页面底色
inline constexpr std::uint32_t kPaperDeep    = 0xFFF4EBD8; // 纸张暗部
inline constexpr std::uint32_t kPaperWarm    = 0xFFF8F0DD; // 地图草地
inline constexpr std::uint32_t kCard         = 0xFFFFFDF7; // 卡片
inline constexpr std::uint32_t kCardHover    = 0xFFFFF7E2;
inline constexpr std::uint32_t kInk          = 0xFF2E291F; // 主文字
inline constexpr std::uint32_t kInkSoft      = 0xFF6F6450; // 次要文字
inline constexpr std::uint32_t kInkFaint     = 0xFFA69A82; // 弱提示
inline constexpr std::uint32_t kLine         = 0xFFE4D6B8; // 细线
inline constexpr std::uint32_t kLineStrong   = 0xFFCBB787;

// -----------------------------------------------------------------------------
// 主色：赭金 / 朱砂 / 学科色
// -----------------------------------------------------------------------------
inline constexpr std::uint32_t kGold         = 0xFFC6A14A;
inline constexpr std::uint32_t kGoldDeep     = 0xFF9C782B;
inline constexpr std::uint32_t kGoldPale     = 0xFFF0DFB2;
inline constexpr std::uint32_t kGoldWash     = 0xFFF8EED4;

inline constexpr std::uint32_t kRed          = 0xFFB5524A;
inline constexpr std::uint32_t kRedDeep      = 0xFF8C3B35;
inline constexpr std::uint32_t kRedWash      = 0xFFF6E2DC;

inline constexpr std::uint32_t kGreen        = 0xFF6F8560;
inline constexpr std::uint32_t kGreenWash    = 0xFFE8EEDD;
inline constexpr std::uint32_t kBlue         = 0xFF5F7F8C;
inline constexpr std::uint32_t kBlueWash     = 0xFFE2ECEF;
inline constexpr std::uint32_t kPurple       = 0xFF88758F;

// 道路
inline constexpr std::uint32_t kRoadEdge     = 0xFFD8C08A;
inline constexpr std::uint32_t kRoad         = 0xFFEEDCB4;
inline constexpr std::uint32_t kRoadLight    = 0xFFF8EAC9;

// 半透明遮罩
inline constexpr std::uint32_t kVeil         = 0xBFF7F1E2;
inline constexpr std::uint32_t kShadow       = 0x24000000;
inline constexpr std::uint32_t kShadowSoft   = 0x12000000;

// -----------------------------------------------------------------------------
// 字体
//  Source Han Serif SC Heavy / Noto Serif SC Black 用于大标题；
//  Noto Sans SC 用于正文与数字；两者系统里都有回退。
// -----------------------------------------------------------------------------
inline constexpr wchar_t kFontSerif[] = L"Source Han Serif SC Heavy";
inline constexpr wchar_t kFontSerifAlt[] = L"Noto Serif SC Black";
inline constexpr wchar_t kFontSans[] = L"Noto Sans SC";
inline constexpr wchar_t kFontSansMedium[] = L"Noto Sans SC Medium";
inline constexpr wchar_t kFontMono[] = L"Consolas";

// 统一圆角
inline constexpr float kRadiusCard = 12.0f;
inline constexpr float kRadiusPanel = 18.0f;

// 主画布尺寸
inline constexpr int kCanvasW = 1440;
inline constexpr int kCanvasH = 810;

// -----------------------------------------------------------------------------
// 学科塔主色（B 模块绘制塔、D 模块绘制卡片时共用）
// -----------------------------------------------------------------------------
inline std::uint32_t towerColor(int kind);

} // namespace theme
} // namespace cwd
