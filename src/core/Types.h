// =============================================================================
//  Types.h  ·  校园文字防线 —— 全项目共享的轻量数据类型
//  ---------------------------------------------------------------------------
//  这个头文件只放“四个模块都认识”的公共语言：
//      Vec2  二维向量（像素坐标、方向、距离）
//      Cell  网格坐标（行列）
//      RectF 矩形区域（UI 命中检测、绘制）
//      Phase 游戏状态机
//      TowerKind / MonsterKind 两类实体的枚举
//
//  设计原则：
//      1. 不依赖任何图形库，方便单元测试；
//      2. 所有类型都是值语义，可以自由拷贝；
//      3. 不在头文件里写业务逻辑，避免四个模块互相绑死。
// =============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace cwd {

// -----------------------------------------------------------------------------
// Vec2：二维向量 / 点
// -----------------------------------------------------------------------------
struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2() = default;
    Vec2(float px, float py) : x(px), y(py) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float k) const { return {x * k, y * k}; }
    Vec2 operator/(float k) const { return {x / k, y / k}; }

    Vec2& operator+=(const Vec2& o) {
        x += o.x;
        y += o.y;
        return *this;
    }

    float lengthSq() const { return x * x + y * y; }
    float length() const { return std::sqrt(lengthSq()); }

    Vec2 normalized() const {
        const float len = length();
        return len > 0.0001f ? Vec2{x / len, y / len} : Vec2{};
    }
};

inline float distanceSq(const Vec2& a, const Vec2& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

inline float distance(const Vec2& a, const Vec2& b) {
    return std::sqrt(distanceSq(a, b));
}

inline Vec2 lerp(const Vec2& a, const Vec2& b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

// -----------------------------------------------------------------------------
// Cell：地图格子
// -----------------------------------------------------------------------------
struct Cell {
    int r = -1;
    int c = -1;

    Cell() = default;
    Cell(int row, int col) : r(row), c(col) {}

    bool valid() const { return r >= 0 && c >= 0; }

    bool operator==(const Cell& o) const { return r == o.r && c == o.c; }
    bool operator!=(const Cell& o) const { return !(*this == o); }

    bool operator<(const Cell& o) const {
        return r != o.r ? r < o.r : c < o.c;
    }
};

inline int cellKey(const Cell& cell) { return cell.r * 32 + cell.c; }

// 上下左右四个邻格。合体系统只认“四邻”，不认斜角。
inline bool adjacent(const Cell& a, const Cell& b) {
    if (!a.valid() || !b.valid()) return false;
    const int dr = std::abs(a.r - b.r);
    const int dc = std::abs(a.c - b.c);
    return dr + dc == 1;
}

// -----------------------------------------------------------------------------
// RectF：轴对齐矩形，常用于 UI
// -----------------------------------------------------------------------------
struct RectF {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    RectF() = default;
    RectF(float px, float py, float pw, float ph) : x(px), y(py), w(pw), h(ph) {}

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }
    Vec2 center() const { return {cx(), cy()}; }

    bool contains(const Vec2& p) const {
        return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h;
    }

    RectF inset(float d) const { return {x + d, y + d, w - d * 2.0f, h - d * 2.0f}; }

    RectF expanded(float d) const {
        return {x - d, y - d, w + d * 2.0f, h + d * 2.0f};
    }
};

// -----------------------------------------------------------------------------
// 状态机：同一时刻只能是其中一个
// -----------------------------------------------------------------------------
enum class Phase {
    Ready,     // 开始界面
    Running,   // 正常战斗
    Paused,    // 暂停
    Won,       // 守住全部波次（保留给经典模式扩展；当前无尽入口不触发）
    Lost       // 答卷耐久归零
};

// -----------------------------------------------------------------------------
// 建造 / 工具模式：与 buildKind 互斥，同一时刻至多一种。
// -----------------------------------------------------------------------------
enum class ToolMode {
    None = 0,
    Shovel,   // 铲子：点击塔直接拆除并返还灵感
    Scope     // 瞄准镜：点击怪物指挥全场塔集火
};

// -----------------------------------------------------------------------------
// 随机事件类型（第 2 波起每波开始有概率触发；同一时间最多一个事件）
// -----------------------------------------------------------------------------
enum class EventType {
    None = 0,
    Quiz,        // 突击测验：15s 怪移速 +30%，击杀灵感翻倍
    NetworkDown, // 宿舍断网：双路线波次中随机封锁一条路线，持续本波
    Substitute,  // 替考风波：刷 1-2 只高血量（1.8×）变异 BOSS，掉落高级塔
    Cheat,       // 抄袭作弊：本波 35% 的非 BOSS 怪隐身，需减速/AOE 显形
    Plagiarism,  // 论文查重：可选限时挑战，双倍怪量，限时清空 +10 答卷耐久
    Cleanup      // 大扫除：打乱所有塔的位置
};

inline const wchar_t* eventName(EventType type) {
    switch (type) {
        case EventType::Quiz:        return L"突击测验";
        case EventType::NetworkDown: return L"宿舍断网";
        case EventType::Substitute:  return L"替考风波";
        case EventType::Cheat:       return L"抄袭作弊";
        case EventType::Plagiarism:  return L"论文查重";
        case EventType::Cleanup:     return L"大扫除";
        default:                     return L"";
    }
}

// -----------------------------------------------------------------------------
// 塔类型：六种基础字 + 六种合体字
// -----------------------------------------------------------------------------
enum class TowerKind {
    None = 0,

    // 基础六塔
    Math,          // 数 · 高数塔
    Code,          // 码 · 代码塔
    English,       // 英 · 英语塔
    Ideology,      // 思 · 思政塔
    Physique,      // 体 · 体测塔（旧称制图塔，当前实现统一为“体测塔”）
    Question,      // 题 · 题库塔

    // 合体塔
    Algorithm,     // 数 + 码 = 算法
    Translation,   // 英 + 英 = 翻译
    RealQuestion,  // 题 + 题 = 真题
    Comprehensive, // 思 + 思 = 综测
    Fitness,       // 体 + 体 = 体测
    Program        // 码 + 码 = 程序
};

// 是否为玩家可直接建造的基础塔
inline bool isBaseTower(TowerKind kind) {
    return kind >= TowerKind::Math && kind <= TowerKind::Question;
}

inline bool isMergedTower(TowerKind kind) {
    return kind >= TowerKind::Algorithm && kind <= TowerKind::Program;
}

// -----------------------------------------------------------------------------
// 怪物类型
// -----------------------------------------------------------------------------
enum class MonsterKind {
    Procrastinator, // 拖 · 拖延怪：数量多、中等速度
    Sleepy,         // 困 · 瞌睡怪：血厚、速度慢
    Forgetful,      // 忘 · 失忆怪：定期清除减速/眩晕
    Boss            // 挂 · 挂科 BOSS：超高血量，会攻击塔
};

inline const wchar_t* monsterGlyph(MonsterKind kind) {
    switch (kind) {
        case MonsterKind::Procrastinator: return L"拖";
        case MonsterKind::Sleepy:         return L"困";
        case MonsterKind::Forgetful:      return L"忘";
        case MonsterKind::Boss:           return L"挂";
    }
    return L"?";
}

// -----------------------------------------------------------------------------
// 颜色工具：源码里统一写 0xAARRGGBB，Renderer 再转 D2D1::ColorF
// -----------------------------------------------------------------------------
inline constexpr std::uint32_t argb(std::uint32_t a, std::uint32_t r,
                                    std::uint32_t g, std::uint32_t b) {
    return (a << 24) | (r << 16) | (g << 8) | b;
}

inline std::uint32_t withAlpha(std::uint32_t color, float alpha) {
    const float k = std::clamp(alpha, 0.0f, 1.0f);
    const std::uint32_t a = (color >> 24) & 0xFFu;
    return (static_cast<std::uint32_t>(a * k) << 24) | (color & 0x00FFFFFFu);
}

inline std::uint32_t mixColor(std::uint32_t a, std::uint32_t b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // 注意：必须用有符号 int 做通道插值。
    // 直接用 uint32_t 相减，b<a 时会无符号下溢，颜色会突然变绿/变紫。
    const auto mix = [t](std::uint32_t x, std::uint32_t y) {
        const int value = static_cast<int>(x) +
                          static_cast<int>((static_cast<int>(y) -
                                            static_cast<int>(x)) * t);
        return static_cast<std::uint32_t>(std::clamp(value, 0, 255));
    };
    return (mix((a >> 24) & 0xFF, (b >> 24) & 0xFF) << 24) |
           (mix((a >> 16) & 0xFF, (b >> 16) & 0xFF) << 16) |
           (mix((a >> 8) & 0xFF, (b >> 8) & 0xFF) << 8) |
           mix(a & 0xFF, b & 0xFF);
}

} // namespace cwd
