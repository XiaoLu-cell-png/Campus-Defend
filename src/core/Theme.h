// =============================================================================
//  Theme.h  ·  黑板夜校风视觉规范
//  ---------------------------------------------------------------------------
//  视觉核心：
//      深色黑板底 + 粉笔白文字 + 亮金/朱砂/学科色点缀。
//  游戏里所有颜色、字体、圆角、阴影都从这里取，保证四个模块画出来是同一套 UI。
// =============================================================================
#pragma once

#include <cstdint>

namespace cwd {
namespace theme {

// -----------------------------------------------------------------------------
// 黑板与粉笔（深底浅字）
// -----------------------------------------------------------------------------
inline constexpr std::uint32_t kPaper        = 0xFF2A3038; // 页面底色（深石板）
inline constexpr std::uint32_t kPaperDeep    = 0xFF22272E; // 更暗部
inline constexpr std::uint32_t kPaperWarm    = 0xFF37403A; // 地图草地（深绿）
inline constexpr std::uint32_t kCard         = 0xFF323A44; // 卡片 / 面板
inline constexpr std::uint32_t kCardHover    = 0xFF3A434E;
inline constexpr std::uint32_t kInk          = 0xFFE9E6DC; // 主文字（粉笔白）
inline constexpr std::uint32_t kInkSoft      = 0xFFB2AA98; // 次要文字
inline constexpr std::uint32_t kInkFaint     = 0xFF7C7566; // 弱提示
inline constexpr std::uint32_t kLine         = 0xFF4A525C; // 细线
inline constexpr std::uint32_t kLineStrong   = 0xFF5C6670;

// 黑板上用作“前景装饰”的粉笔浅色（时钟、公告栏、便签等）
inline constexpr std::uint32_t kChalk        = 0xFFD8DCE0;

// -----------------------------------------------------------------------------
// 主色：亮金 / 朱砂 / 学科色（在深底上提亮）
// -----------------------------------------------------------------------------
inline constexpr std::uint32_t kGold         = 0xFFD9B36A;
inline constexpr std::uint32_t kGoldDeep     = 0xFFC89A4E;
inline constexpr std::uint32_t kGoldPale     = 0xFFEAD7A6;
inline constexpr std::uint32_t kGoldWash     = 0xFF3D3422;

inline constexpr std::uint32_t kRed          = 0xFFD06B5F;
inline constexpr std::uint32_t kRedDeep      = 0xFFB4554A;
inline constexpr std::uint32_t kRedWash      = 0xFF462825;

inline constexpr std::uint32_t kGreen        = 0xFF7FA87A;
inline constexpr std::uint32_t kGreenWash    = 0xFF2C3A2C;
inline constexpr std::uint32_t kBlue         = 0xFF7EA0B2;
inline constexpr std::uint32_t kBlueWash     = 0xFF293440;
inline constexpr std::uint32_t kPurple       = 0xFFA58AA8;

// 道路
inline constexpr std::uint32_t kRoadEdge     = 0xFF5C4F3A;
inline constexpr std::uint32_t kRoad         = 0xFF4C4235;
inline constexpr std::uint32_t kRoadLight    = 0xFF625748;

// 半透明遮罩
inline constexpr std::uint32_t kVeil         = 0xB4181C22;
inline constexpr std::uint32_t kShadow       = 0x40000000;
inline constexpr std::uint32_t kShadowSoft   = 0x20000000;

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
inline constexpr wchar_t kFontMath[] = L"Cambria Math";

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
