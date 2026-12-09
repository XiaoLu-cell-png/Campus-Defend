// =============================================================================
//  Effects.cpp  ·  特效生命周期与绘制
// =============================================================================
#include "Effects.h"

#include "../core/Theme.h"

#include <algorithm>
#include <cmath>

namespace cwd {

void Effects::reset() {
    texts_.clear();
    rings_.clear();
    sparks_.clear();
    beams_.clear();
    shakeStrength_ = 0.0f;
    shakeLife_ = 0.0f;
    shakeMax_ = 0.0f;
    shakeSeed_ = 0.0f;
}

void Effects::floatingText(const Vec2& pos, const std::wstring& text,
                           std::uint32_t color, float size, float rise) {
    FloatText item;
    item.pos = pos;
    item.text = text;
    item.color = color;
    item.size = size;
    item.rise = rise;
    item.life = 1.05f;
    item.maxLife = item.life;
    texts_.push_back(std::move(item));
    if (texts_.size() > 80) texts_.erase(texts_.begin());
}

void Effects::damageNumber(const Vec2& pos, int amount, bool critical) {
    const std::wstring value = std::to_wstring(amount);
    const Vec2 jitter{static_cast<float>((amount * 17) % 13) - 6.0f, 0.0f};
    floatingText({pos.x + jitter.x, pos.y - 16.0f}, value,
                 critical ? theme::kGoldDeep : theme::kRedDeep,
                 critical ? 19.0f : 14.0f, critical ? 42.0f : 30.0f);
    if (critical) {
        floatingText({pos.x + 10.0f, pos.y - 34.0f}, L"克制", theme::kGoldDeep,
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
    item.size = 1.4f + Renderer::noise01(static_cast<int>(pos.x + 3.0f),
                                         static_cast<int>(pos.y + 9.0f), 8) *
                            1.8f;
    item.life = 0.35f + 0.5f * Renderer::noise01(static_cast<int>(pos.y),
                                                 static_cast<int>(pos.x), 2);
    item.maxLife = item.life;
    item.gravity = 65.0f;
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

    for (const auto& t : texts_) {
        const float alpha = std::clamp(t.life / t.maxLife, 0.0f, 1.0f);
        const float wobble = std::sin((1.0f - alpha) * 9.0f + time) * 1.2f;
        renderer.text(t.text,
                      RectF(t.pos.x - 50.0f + wobble, t.pos.y - 12.0f, 100.0f,
                            22.0f),
                      t.size, withAlpha(t.color, alpha), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);
    }
}

} // namespace cwd
