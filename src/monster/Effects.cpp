// =============================================================================
//  Effects.cpp  ·  特效生命周期与绘制
// =============================================================================
#include "Effects.h"

#include "../core/Theme.h"
#include "../tower/TowerCatalog.h"

#include <algorithm>
#include <cmath>

namespace cwd {
namespace {

// 深色校园主题上，原本的学科色直接用作小字会偏暗；
// 只提亮 30% 左右，色相不变，仍与塔图标属于同一学科色。
std::uint32_t liftForDark(std::uint32_t color) {
    return mixColor(color, 0xFFFFF3D6, 0.30f);
}

} // namespace

void Effects::reset() {
    texts_.clear();
    rings_.clear();
    sparks_.clear();
    beams_.clear();
    papers_.clear();
    shakeStrength_ = 0.0f;
    shakeLife_ = 0.0f;
    shakeMax_ = 0.0f;
    shakeSeed_ = 0.0f;
}

void Effects::floatingText(const Vec2& pos, const std::wstring& text,
                           std::uint32_t color, float size, float rise,
                           float width, bool effectStyle,
                           const wchar_t* family) {
    FloatText item;
    item.pos = pos;
    item.text = text;
    item.color = color;
    item.size = size;
    item.rise = rise;
    item.width = width;
    item.effectStyle = effectStyle;
    item.family = family;
    item.life = 1.05f;
    item.maxLife = item.life;
    texts_.push_back(std::move(item));
    if (texts_.size() > 80) texts_.erase(texts_.begin());
}

void Effects::damageNumber(const Vec2& pos, int amount, bool critical) {
    // 伤害数字始终使用固定红色，并与学科打击特效的等宽字体区分开。
    const std::uint32_t damageRed = 0xFFFF5C5C;
    const std::wstring value = std::to_wstring(amount);
    const Vec2 jitter{static_cast<float>((amount * 17) % 13) - 6.0f, 0.0f};
    floatingText({pos.x + jitter.x, pos.y - 16.0f}, value, damageRed,
                 critical ? 19.0f : 14.0f, critical ? 42.0f : 30.0f);
    if (critical) {
        floatingText({pos.x + 10.0f, pos.y - 34.0f}, L"克制", damageRed,
                     9.0f, 26.0f);
    }
}

void Effects::ring(const Vec2& pos, float startRadius, float endRadius,
                   std::uint32_t color, float duration, float width) {
    Ring item;
    item.pos = pos;
    item.startRadius = startRadius;
    item.endRadius = endRadius;
    item.color = color;
    item.width = width;
    item.life = duration;
    item.maxLife = duration;
    rings_.push_back(item);
    if (rings_.size() > 70) rings_.erase(rings_.begin());
}

void Effects::burst(const Vec2& pos, std::uint32_t color, int count,
                    float speed) {
    for (int i = 0; i < count; ++i) {
        addSpark(pos, color, speed);
    }
}

void Effects::addSpark(const Vec2& pos, std::uint32_t color, float speed) {
    Spark item;
    const float angle = Renderer::noise01(static_cast<int>(pos.x * 7.0f),
                                          static_cast<int>(pos.y * 11.0f),
                                          static_cast<int>(sparks_.size()) + 3) *
                        6.2831853f;
    const float velocity = speed * (0.35f + 0.65f * Renderer::noise01(
                                                 static_cast<int>(pos.x),
                                                 static_cast<int>(pos.y),
                                                 static_cast<int>(sparks_.size())));
    item.pos = pos;
    item.vel = {std::cos(angle) * velocity, std::sin(angle) * velocity};
    item.color = color;
    item.size = 2.4f + Renderer::noise01(static_cast<int>(pos.x + 3.0f),
                                         static_cast<int>(pos.y + 9.0f), 8) *
                            3.6f;
    item.life = 0.45f + 0.65f * Renderer::noise01(static_cast<int>(pos.y),
                                                  static_cast<int>(pos.x), 2);
    item.maxLife = item.life;
    item.gravity = 85.0f;
    sparks_.push_back(item);
    if (sparks_.size() > 260) sparks_.erase(sparks_.begin());
}

void Effects::beam(const Vec2& a, const Vec2& b, std::uint32_t color,
                   float width, float duration) {
    BeamFx item;
    item.a = a;
    item.b = b;
    item.color = color;
    item.width = width;
    item.life = duration;
    item.maxLife = duration;
    beams_.push_back(item);
    if (beams_.size() > 60) beams_.erase(beams_.begin());
}

void Effects::mergeBurst(const Vec2& pos) {
    ring(pos, 12.0f, 92.0f, theme::kGold, 0.65f, 3.0f);
    ring(pos, 4.0f, 56.0f, 0xFFF9E9B8, 0.45f, 2.0f);
    burst(pos, theme::kGoldDeep, 26, 150.0f);
    burst(pos, theme::kGoldPale, 14, 95.0f);
    floatingText({pos.x, pos.y - 44.0f}, L"合 体", theme::kGoldDeep, 18.0f,
                 38.0f);
}

void Effects::impact(const Vec2& pos, std::uint32_t color, float radius) {
    ring(pos, radius * 0.25f, radius, color, 0.28f, 1.6f);
    burst(pos, color, 5, 75.0f);
}

void Effects::paperBurst(const Vec2& pos, std::uint32_t color, bool real) {
    const int count = real ? 9 : 6;
    for (int i = 0; i < count; ++i) {
        Paper item;
        const float a = Renderer::noise01(static_cast<int>(pos.x * 5.0f),
                                          static_cast<int>(pos.y * 7.0f),
                                          i + 11) * 6.2831853f;
        const float speed = (real ? 105.0f : 82.0f) *
                            (0.45f + 0.55f * Renderer::noise01(
                                                static_cast<int>(pos.x),
                                                static_cast<int>(pos.y), i + 4));
        item.pos = pos;
        item.vel = {std::cos(a) * speed, std::sin(a) * speed - 35.0f};
        item.color = color;
        item.rotation = Renderer::noise01(i, 7, static_cast<int>(pos.x)) *
                        6.2831853f;
        item.spin = (Renderer::noise01(i + 4, 3, static_cast<int>(pos.y)) -
                     0.5f) * 12.0f;
        item.w = real ? 15.0f : 12.0f;
        item.h = real ? 9.5f : 7.5f;
        item.life = 0.75f + 0.35f * Renderer::noise01(i, 2, 5);
        item.maxLife = item.life;
        papers_.push_back(item);
    }
    if (papers_.size() > 180) papers_.erase(papers_.begin(),
                                           papers_.begin() + 40);
}

void Effects::subjectImpact(const Vec2& pos, TowerKind kind,
                            std::uint32_t color) {
    const int seed = std::abs(static_cast<int>(pos.x * 0.13f + pos.y * 0.17f)) +
                     static_cast<int>(texts_.size());
    const std::uint32_t tint = liftForDark(color);
    auto pick = [&](const std::vector<std::wstring>& pool) -> const wchar_t* {
        return pool[static_cast<std::size_t>(std::abs(seed)) % pool.size()].c_str();
    };
    // 高频塔做节流：命中环/粒子每次都出，文字只偶尔冒出，避免屏幕被代码淹没。
    bool textOk = texts_.size() < 44;
    if (kind == TowerKind::Code) textOk = textOk && (std::abs(seed) % 2 == 0);
    if (kind == TowerKind::Program) textOk = textOk && (std::abs(seed) % 4 == 0);

    switch (kind) {
        case TowerKind::Math: {
            // 命中反馈：金色冲击环 + 细碎金粉，让每一发都像“算式炸开”。
            ring(pos, 8.0f, 34.0f, withAlpha(theme::kGoldPale, 0.60f), 0.32f,
                 1.8f);
            burst(pos, theme::kGold, 6, 95.0f);
            // 数学弹幕只显示数学符号/公式，不显示“函数、极限”这类汉字名称。
            static const std::vector<std::wstring> pool = {
                L"f(x)", L"y = f(x)", L"f : A → B",
                L"∫ f(x) dx", L"F(x) = ∫ f(x) dx + C",
                L"dy/dx", L"d/dx f(x)", L"d²y/dx²",
                L"x = x(t), y = y(t)", L"{ x = x(t), y = y(t) }",
                L"lim x→∞", L"lim x→0", L"lim(x→0) f(x)",
                L"∑ aₙ", L"∫ₐᵇ f(x) dx", L"Δx → 0"};
            if (textOk) floatingText({pos.x, pos.y - 18.0f}, pick(pool), tint,
                                     12.0f, 30.0f, 170.0f, true,
                                     theme::kFontMath);
            break;
        }
        case TowerKind::Code: {
            // 命中反馈：青色小冲击环，像一段代码跑通。
            ring(pos, 5.0f, 24.0f, withAlpha(tint, 0.45f), 0.25f, 1.4f);
            static const std::vector<std::wstring> pool = {
                L"if (x) { }", L"else { }", L"for (i = 0; i < n; ++i)",
                L"int a[10];", L"int* p = &x;", L"</>", L"x++", L";"};
            if (textOk) floatingText({pos.x, pos.y - 18.0f}, pick(pool), tint,
                                     11.5f, 28.0f, 190.0f, true);
            break;
        }
        case TowerKind::English: {
            // 命中反馈：冰蓝色扩散环，呼应减速光波。
            ring(pos, 8.0f, 30.0f, withAlpha(tint, 0.40f), 0.35f, 1.4f);
            // 大学英语四、六级常见词汇，避免过于口语化的小学词汇。
            static const std::vector<std::wstring> pool = {
                L"abandon", L"academic", L"analysis", L"approach", L"benefit",
                L"capacity", L"challenge", L"consequence", L"demonstrate",
                L"efficiency", L"environment", L"essential", L"evaluate",
                L"fundamental", L"hypothesis", L"implement", L"significant",
                L"strategy", L"structure", L"theory", L"transform", L"variable"};
            if (textOk) floatingText({pos.x, pos.y - 18.0f}, pick(pool), tint,
                                     12.0f, 29.0f, 130.0f, true);
            break;
        }
        case TowerKind::Algorithm: {
            if (!textOk) break;
            // 高数 + 代码：公式和代码片段同时冒出，一眼看出合成来源。
            static const std::vector<std::wstring> mathPool = {
                L"f(x)", L"y = f(x)", L"∫ f(x) dx", L"F(x)=∫f(x)dx+C",
                L"dy/dx", L"d²y/dx²", L"x = x(t), y = y(t)",
                L"lim x→∞", L"∑ aₙ"};
            static const std::vector<std::wstring> codePool = {
                L"if (x) { }", L"for (i=0;i<n;++i)", L"int* p = &x;",
                L"std::vector", L"cin >> x;"};
            floatingText({pos.x - 10.0f, pos.y - 20.0f}, pick(mathPool), tint,
                         11.5f, 32.0f, 165.0f, true, theme::kFontMath);
            floatingText({pos.x + 12.0f, pos.y - 10.0f}, pick(codePool), tint,
                         10.5f, 26.0f, 190.0f, true);
            break;
        }
        case TowerKind::Program: {
            // 程序塔：分支、循环、数组、指针、STL 头文件/容器/算法、cin/cout。
            static const std::vector<std::wstring> pool = {
                L"if (x) { } else { }", L"for (int i = 0; i < n; ++i)",
                L"int a[10];", L"int* p = &x;", L"#include <vector>",
                L"#include <map>", L"#include <string>", L"#include <algorithm>",
                L"std::vector<int>", L"std::map<std::string, int>",
                L"std::string s;", L"std::sort(a.begin(), a.end())",
                L"std::find(a.begin(), a.end(), x)", L"std::queue<int>",
                L"cin >> x;", L"cout << x;"};
            if (textOk) floatingText({pos.x, pos.y - 18.0f}, pick(pool), tint,
                                     10.0f, 30.0f, 230.0f, true);
            break;
        }
        case TowerKind::Translation: {
            static const std::vector<std::wstring> pool = {
                L"Hello→你好", L"word→词", L"EN↔中", L"A→译", L"read→读",
                L"efficiency→效率", L"significant→显著的",
                L"strategy→策略"};
            if (textOk) floatingText({pos.x, pos.y - 18.0f}, pick(pool), tint,
                                     11.5f, 27.0f, 180.0f, true);
            ring(pos, 10.0f, 34.0f, withAlpha(tint, 0.55f), 0.35f, 1.4f);
            break;
        }
        case TowerKind::Question:
        case TowerKind::RealQuestion: {
            const bool real = kind == TowerKind::RealQuestion;
            paperBurst(pos, tint, real);
            if (textOk) {
                floatingText({pos.x, pos.y - 20.0f}, real ? L"真题" : L"题",
                             tint, 12.0f, 26.0f, 90.0f, true);
            }
            screenShake(real ? 3.2f : 2.0f, real ? 0.24f : 0.16f);
            break;
        }
        default:
            break;
    }
}

void Effects::screenShake(float strength, float duration) {
    shakeStrength_ = std::max(shakeStrength_, strength);
    shakeLife_ = std::max(shakeLife_, duration);
    shakeMax_ = std::max(shakeMax_, duration);
    shakeSeed_ += 1.7f;
}

void Effects::update(float dt) {
    for (auto& t : texts_) {
        t.life -= dt;
        t.pos.y -= t.rise * dt;
    }
    texts_.erase(std::remove_if(texts_.begin(), texts_.end(),
                                [](const FloatText& t) { return t.life <= 0.0f; }),
                 texts_.end());

    for (auto& r : rings_) {
        r.life -= dt;
    }
    rings_.erase(std::remove_if(rings_.begin(), rings_.end(),
                                [](const Ring& r) { return r.life <= 0.0f; }),
                 rings_.end());

    for (auto& s : sparks_) {
        s.life -= dt;
        s.pos += s.vel * dt;
        s.vel.y += s.gravity * dt;
        s.vel = s.vel * 0.985f;
    }
    sparks_.erase(std::remove_if(sparks_.begin(), sparks_.end(),
                                 [](const Spark& s) { return s.life <= 0.0f; }),
                  sparks_.end());

    for (auto& b : beams_) {
        b.life -= dt;
    }
    beams_.erase(std::remove_if(beams_.begin(), beams_.end(),
                                [](const BeamFx& b) { return b.life <= 0.0f; }),
                 beams_.end());

    for (auto& p : papers_) {
        p.life -= dt;
        p.pos += p.vel * dt;
        p.vel.y += 130.0f * dt;
        p.vel = p.vel * 0.985f;
        p.rotation += p.spin * dt;
    }
    papers_.erase(std::remove_if(papers_.begin(), papers_.end(),
                                 [](const Paper& p) { return p.life <= 0.0f; }),
                  papers_.end());

    if (shakeLife_ > 0.0f) {
        shakeLife_ = std::max(0.0f, shakeLife_ - dt);
        if (shakeLife_ <= 0.0f) {
            shakeStrength_ = 0.0f;
            shakeMax_ = 0.0f;
        }
    }
}

Vec2 Effects::shakeOffset(float time) const {
    if (shakeLife_ <= 0.0f || shakeMax_ <= 0.0f) return {};
    const float t = shakeLife_ / shakeMax_;
    const float s = shakeStrength_ * t;
    return {std::sin(time * 71.0f + shakeSeed_) * s,
            std::cos(time * 83.0f + shakeSeed_ * 1.3f) * s * 0.65f};
}

void Effects::draw(Renderer& renderer, float time) const {
    // 冲击环：先画，保证文字在上层
    for (const auto& r : rings_) {
        const float t = 1.0f - r.life / r.maxLife;
        const float radius = r.startRadius + (r.endRadius - r.startRadius) * t;
        const float alpha = (1.0f - t) * 0.9f;
        renderer.fillCircle(r.pos, radius, withAlpha(r.color, alpha * 0.08f));
        renderer.strokeCircle(r.pos, radius, withAlpha(r.color, alpha), r.width);
    }

    // 连锁光束：两遍，外层柔光 + 内层亮线
    for (const auto& b : beams_) {
        const float t = b.life / b.maxLife;
        renderer.line(b.a, b.b, withAlpha(b.color, t * 0.22f), b.width * 4.0f);
        renderer.line(b.a, b.b, withAlpha(b.color, t * 0.95f), b.width);
        renderer.fillCircle(b.a, b.width * 1.4f, withAlpha(b.color, t));
        renderer.fillCircle(b.b, b.width * 1.4f, withAlpha(b.color, t));
    }

    for (const auto& s : sparks_) {
        const float alpha = std::clamp(s.life / s.maxLife, 0.0f, 1.0f);
        renderer.fillCircle(s.pos, s.size, withAlpha(s.color, alpha));
    }

    for (const auto& p : papers_) {
        const float alpha = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
        const float c = std::cos(p.rotation);
        const float s = std::sin(p.rotation);
        const Vec2 right{c * p.w * 0.5f, s * p.w * 0.5f};
        const Vec2 up{-s * p.h * 0.5f, c * p.h * 0.5f};
        const std::vector<Vec2> corners = {
            p.pos - right - up, p.pos + right - up,
            p.pos + right + up, p.pos - right + up};
        renderer.fillPolygon(corners,
                              withAlpha(mixColor(0xFFFFF7E6, p.color, 0.15f),
                                        alpha * 0.95f));
        renderer.polyline(corners, withAlpha(p.color, alpha), 1.0f, true);
        for (int row = -1; row <= 1; ++row) {
            const Vec2 a = p.pos - right * 0.62f + up * (row * 0.42f);
            const Vec2 b = p.pos + right * 0.62f + up * (row * 0.42f);
            renderer.line(a, b, withAlpha(p.color, alpha * 0.62f), 0.8f);
        }
    }

    for (const auto& t : texts_) {
        const float alpha = std::clamp(t.life / t.maxLife, 0.0f, 1.0f);
        const float wobble = std::sin((1.0f - alpha) * 9.0f + time) * 1.2f;
        // 伤害飘字用微软雅黑粗体；学科打击特效改用等宽字体，两者一眼可分。
        const wchar_t* family = t.family
                                     ? t.family
                                     : (t.effectStyle ? theme::kFontMono
                                                      : theme::kFontSerif);
        renderer.text(t.text,
                      RectF(t.pos.x - t.width * 0.5f + wobble, t.pos.y - 12.0f,
                            t.width, 22.0f),
                      t.size, withAlpha(t.color, alpha), TextAlign::Center,
                      TextVAlign::Middle, family, !t.effectStyle);
    }
}

} // namespace cwd
