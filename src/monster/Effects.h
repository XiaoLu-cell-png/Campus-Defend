// =============================================================================
//  Effects.h  ·  战斗反馈特效（C 模块）
//  ---------------------------------------------------------------------------
//  纯表现层，不参与伤害判定：
//      飘字、命中环、粒子、连锁光束、合体爆发、屏幕震动。
//  所有特效都用 1440×810 设计坐标，生命周期结束后自动回收。
// =============================================================================
#pragma once

#include "../core/Renderer.h"
#include "../core/Types.h"

#include <string>
#include <vector>

namespace cwd {

class Effects {
public:
    void reset();
    void update(float dt);
    void draw(Renderer& renderer, float time) const;

    // ---- 生成接口 -----------------------------------------------------------
    void floatingText(const Vec2& pos, const std::wstring& text,
                      std::uint32_t color, float size = 14.0f,
                      float rise = 30.0f, float width = 100.0f,
                      bool effectStyle = false,
                      const wchar_t* family = nullptr);
    void damageNumber(const Vec2& pos, int amount, bool critical = false);
    void ring(const Vec2& pos, float startRadius, float endRadius,
              std::uint32_t color, float duration = 0.45f, float width = 2.0f);
    void burst(const Vec2& pos, std::uint32_t color, int count = 8,
               float speed = 100.0f);
    void beam(const Vec2& a, const Vec2& b, std::uint32_t color,
              float width = 2.0f, float duration = 0.18f);
    void mergeBurst(const Vec2& pos);
    void impact(const Vec2& pos, std::uint32_t color, float radius = 12.0f);
    // 学科专属命中表现：公式/代码/英文/试卷，翻译为英汉互译。
    void subjectImpact(const Vec2& pos, TowerKind kind, std::uint32_t color);
    // 试卷炸开：题库/真题命中时散落一地；real=true 时纸张更多、更大。
    void paperBurst(const Vec2& pos, std::uint32_t color, bool real);
    void screenShake(float strength, float duration);

    Vec2 shakeOffset(float time) const;

private:
    struct FloatText {
        Vec2 pos{};
        std::wstring text;
        std::uint32_t color = 0xFFFFFFFF;
        float size = 14.0f;
        float rise = 30.0f;
        float width = 100.0f;
        bool effectStyle = false;
        const wchar_t* family = nullptr; // nullptr: 按 effectStyle 自动选择
        float life = 1.0f;
        float maxLife = 1.0f;
    };

    struct Paper {
        Vec2 pos{};
        Vec2 vel{};
        std::uint32_t color = 0xFFFFFFFF;
        float rotation = 0.0f;
        float spin = 0.0f;
        float w = 14.0f;
        float h = 9.0f;
        float life = 0.75f;
        float maxLife = 0.75f;
    };

    struct Ring {
        Vec2 pos{};
        float startRadius = 0.0f;
        float endRadius = 30.0f;
        std::uint32_t color = 0xFFFFFFFF;
        float width = 2.0f;
        float life = 0.5f;
        float maxLife = 0.5f;
    };

    struct Spark {
        Vec2 pos{};
        Vec2 vel{};
        std::uint32_t color = 0xFFFFFFFF;
        float size = 2.0f;
        float life = 0.5f;
        float maxLife = 0.5f;
        float gravity = 80.0f;
    };

    struct BeamFx {
        Vec2 a{};
        Vec2 b{};
        std::uint32_t color = 0xFFFFFFFF;
        float width = 2.0f;
        float life = 0.2f;
        float maxLife = 0.2f;
    };

    void addSpark(const Vec2& pos, std::uint32_t color, float speed);

    std::vector<FloatText> texts_;
    std::vector<Ring> rings_;
    std::vector<Spark> sparks_;
    std::vector<BeamFx> beams_;
    std::vector<Paper> papers_;

    float shakeStrength_ = 0.0f;
    float shakeLife_ = 0.0f;
    float shakeMax_ = 0.0f;
    float shakeSeed_ = 0.0f;
};

} // namespace cwd
