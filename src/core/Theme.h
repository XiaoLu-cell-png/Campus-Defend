// =============================================================================
//  Theme.h  ·  黑板夜校风视觉规范
//  ---------------------------------------------------------------------------
//  视觉核心：
//      深靛蓝夜空底 + 暖粉笔白文字 + 亮金 / 朱砂 / 发光学科色点缀。
//      地图用“夜读校园”的深翡翠绿，与金色道路、暖金 UI 形成冷暖对比。
//  主要配色、字体、圆角和阴影集中在这里；少量局部渐变/高光在绘制处单独定义。
// =============================================================================
#pragma once

#include <cstdint>

namespace cwd {
namespace theme {

// -----------------------------------------------------------------------------
// 夜空与粉笔（深底浅字）
// -----------------------------------------------------------------------------
inline constexpr std::uint32_t kPaper        = 0xFF0F1A2C; // 页面底色（深靛蓝）
inline constexpr std::uint32_t kPaperDeep    = 0xFF08101D; // 更暗部
inline constexpr std::uint32_t kPaperWarm    = 0xFF183331; // 地图草地（深翡翠）
inline constexpr std::uint32_t kCard         = 0xFF1C2C44; // 卡片 / 面板（夜空蓝）
inline constexpr std::uint32_t kCardHover    = 0xFF263B59;
inline constexpr std::uint32_t kCardLight    = 0xFF243B5A;
inline constexpr std::uint32_t kInk          = 0xFFF7F3E9; // 主文字（暖粉笔白）
inline constexpr std::uint32_t kInkSoft      = 0xFFC3CFDD; // 次要文字
inline constexpr std::uint32_t kInkFaint     = 0xFF8296AF; // 弱提示
inline constexpr std::uint32_t kLine         = 0xFF2D4360; // 细线
inline constexpr std::uint32_t kLineStrong   = 0xFF4A6B93;

// 前景装饰用的浅色（时钟、公告栏、便签等）
inline constexpr std::uint32_t kChalk        = 0xFFDCE6EF;

// -----------------------------------------------------------------------------
// 主色：亮金 / 朱砂 / 翡翠 / 天青（在深蓝底上提亮）
// -----------------------------------------------------------------------------
inline constexpr std::uint32_t kGold         = 0xFFF2C56D;
inline constexpr std::uint32_t kGoldDeep     = 0xFFE7B25A;
inline constexpr std::uint32_t kGoldPale     = 0xFFFBE7B8;
inline constexpr std::uint32_t kGoldWash     = 0xFF3B3019;

inline constexpr std::uint32_t kRed          = 0xFFF26E60;
inline constexpr std::uint32_t kRedDeep      = 0xFFEA6154;
inline constexpr std::uint32_t kRedWash      = 0xFF41221F;

inline constexpr std::uint32_t kGreen        = 0xFF6FD08E;
inline constexpr std::uint32_t kGreenWash    = 0xFF1B3A2D;
inline constexpr std::uint32_t kBlue         = 0xFF64B8EE;
inline constexpr std::uint32_t kBlueWash     = 0xFF1D3349;
inline constexpr std::uint32_t kPurple       = 0xFFB58BF0;

// 道路：暖金沙石路，与翡翠草地形成冷暖对比
inline constexpr std::uint32_t kRoadEdge     = 0xFF3A2C19;
inline constexpr std::uint32_t kRoad         = 0xFF6E5432;
inline constexpr std::uint32_t kRoadLight    = 0xFF96774A;

// 半透明遮罩
inline constexpr std::uint32_t kVeil         = 0xB408101D;
inline constexpr std::uint32_t kShadow       = 0x40020307;
inline constexpr std::uint32_t kShadowSoft   = 0x20020307;

// -----------------------------------------------------------------------------
// 字体：标题与正文统一用微软雅黑（Windows 自带），标题用粗体区分层级；
//   数字/等宽文本用 Consolas，数学特效用 Cambria Math。
// -----------------------------------------------------------------------------
inline constexpr wchar_t kFontSerif[] = L"Microsoft YaHei";
inline constexpr wchar_t kFontSerifAlt[] = L"Microsoft YaHei";
inline constexpr wchar_t kFontSans[] = L"Microsoft YaHei";
inline constexpr wchar_t kFontSansMedium[] = L"Microsoft YaHei";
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
