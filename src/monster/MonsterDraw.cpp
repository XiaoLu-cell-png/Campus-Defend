// =============================================================================
//  MonsterDraw.cpp  ·  怪物绘制（C 模块）
//  ---------------------------------------------------------------------------
//  怪物也是一枚“字块”：
//      米白圆牌 + 学科色描边 + 微软雅黑怪字；
//      BOSS 更大、带尖刺王冠；减速/眩晕用极小的角标提示。
// =============================================================================
#include "MonsterManager.h"

#include "../core/Theme.h"

#include <algorithm>
#include <cmath>

namespace cwd {

void MonsterManager::draw(Renderer& renderer, const Map& map, int focusTargetId,
                          float time) const {
    (void)map;

    for (const auto& monster : monsters_) {
        if (!monster.alive()) continue;

        const float r = monster.radius();
        const float bob = std::sin(time * 3.4f + monster.bobPhase()) * 1.6f;
        const Vec2 p{monster.position().x, monster.position().y + bob};
        const auto& s = monster.stats();
        const bool boss = monster.isBoss();

        // 抄袭作弊：隐身怪只画一圈若隐若现的轮廓，其余省略。
        if (monster.invisible()) {
            const float blink =
                0.5f + 0.5f * std::sin(time * 6.0f + monster.bobPhase());
            renderer.fillCircle(p, r, withAlpha(s.color, 0.04f + 0.05f * blink));
            renderer.strokeCircle(p, r, withAlpha(s.color, 0.10f + 0.16f * blink),
                                  1.6f);
            continue;
        }

        // 投影 + 怪字同色柔光，让怪物像发光的棋子浮在草坪上
        renderer.glow(p, r * (boss ? 2.3f : 1.9f), s.color,
                      boss ? 1.1f : 0.62f);
        renderer.fillEllipse({p.x - r * 0.78f, p.y + r * 0.68f, r * 1.56f,
                              r * 0.46f},
                             0x4A000000);

        // BOSS 的尖刺王冠（先画在身体后面）
        if (boss) {
            for (int i = 0; i < 7; ++i) {
                const float a = 3.1415926f + (static_cast<float>(i) / 6.0f) *
                                                3.1415926f;
                const Vec2 base{p.x + std::cos(a) * (r + 1.0f),
                                p.y + std::sin(a) * (r + 1.0f)};
                const Vec2 tip{p.x + std::cos(a) * (r + 9.0f),
                               p.y + std::sin(a) * (r + 9.0f)};
                const Vec2 n{-std::sin(a), std::cos(a)};
                renderer.fillPolygon(
                    {tip, base + n * 3.0f, base - n * 3.0f},
                    withAlpha(s.color, 0.82f));
            }
        }

        // 本体：双层圆牌 + 顶部高光，模拟一枚温润的瓷质棋子
        renderer.fillCircle(p, r, s.color);
        renderer.fillCircle(p, r - 2.2f, s.wash);
        renderer.fillCircle(p, r - 3.4f, mixColor(s.wash, 0xFFFFFFFF, 0.45f));
        renderer.fillCircle({p.x - r * 0.30f, p.y - r * 0.36f}, r * 0.30f,
                            0x55FFFFFF);
        renderer.strokeCircle(p, r, s.color, boss ? 3.2f : 2.4f);
        renderer.strokeCircle(p, r - 4.4f, withAlpha(s.color, 0.34f), 1.0f);

        // 精英“补考”标记：金色双环 + 头顶小签
        if (monster.elite()) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 4.0f);
            renderer.strokeCircle(p, r + 4.0f + pulse * 1.2f,
                                  withAlpha(theme::kGold, 0.55f), 1.4f);
            renderer.strokeCircle(p, r + 7.0f,
                                  withAlpha(theme::kGoldDeep, 0.28f), 0.9f);
        }

        // 小 BOSS：紫色光环 + 头顶小签，与精英(金)、大 BOSS(红王冠)区分。
        if (monster.miniBoss()) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 3.5f);
            renderer.strokeCircle(p, r + 4.0f + pulse * 1.6f,
                                  withAlpha(theme::kPurple, 0.7f), 1.8f);
            const RectF tag{p.x - 20.0f, p.y - r - 28.0f, 40.0f, 14.0f};
            renderer.fillRoundRect(tag, 4.0f, 0xE6332E42);
            renderer.strokeRoundRect(tag, 4.0f, withAlpha(theme::kPurple, 0.9f),
                                     0.8f);
            renderer.text(L"小BOSS", tag, 7.0f, theme::kPurple,
                          TextAlign::Center, TextVAlign::Middle,
                          theme::kFontSans, true);
        }

        // BOSS 血量降到 40% 以下后的狂暴状态：红色呼吸环
        if (monster.enraged()) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 8.0f);
            renderer.strokeCircle(p, r + 6.0f + pulse * 5.0f,
                                  withAlpha(theme::kRed, 0.35f + pulse * 0.3f),
                                  2.2f);
        }

        // 脚下两个小短腿，让字块像在走
        const float step = std::sin(time * 7.0f + monster.bobPhase()) * 2.4f;
        renderer.line({p.x - r * 0.38f, p.y + r * 0.76f},
                      {p.x - r * 0.38f + step, p.y + r * 0.76f + 4.0f},
                      withAlpha(s.color, 0.55f), 1.6f);
        renderer.line({p.x + r * 0.38f, p.y + r * 0.76f},
                      {p.x + r * 0.38f - step, p.y + r * 0.76f + 4.0f},
                      withAlpha(s.color, 0.55f), 1.6f);

        // 出场：从路径入口“落”下来的一圈淡墨
        if (monster.spawning()) {
            const float t = 1.0f - monster.spawnTimer() / 0.45f;
            renderer.strokeCircle(p, r + (1.0f - t) * 26.0f,
                                  withAlpha(s.color, 0.55f * (1.0f - t)), 1.8f);
        }

        // 护盾被击穿/吸收时的高光
        if (monster.shieldFlash() > 0.0f) {
            renderer.strokeCircle(p, r + 3.0f,
                                  withAlpha(theme::kGold,
                                            monster.shieldFlash() * 2.2f),
                                  2.0f);
        }

        // 怪字
        renderer.text(s.glyph, {p.x - r, p.y - r - 1.0f, r * 2.0f, r * 2.0f},
                      boss ? 31.0f : 21.0f,
                      mixColor(s.color, 0xFF1A1620, 0.18f), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);

        // 受击白闪
        if (monster.flash() > 0.0f) {
            renderer.fillCircle(p, r, withAlpha(0xFFFFFFFF,
                                               monster.flash() * 0.75f));
        }

        // 失忆净化：向外扩散的冷色环
        if (monster.purgeFlash() > 0.0f) {
            const float t = 1.0f - monster.purgeFlash() / 0.65f;
            renderer.strokeCircle(p, r + t * 22.0f,
                                  withAlpha(theme::kBlue,
                                            monster.purgeFlash() * 0.7f),
                                  1.6f);
        }

        // BOSS 即将攻击的预警
        if (boss && monster.attackTimer() < 1.3f) {
            const float pulse = 0.55f + 0.45f * std::sin(time * 12.0f);
            renderer.strokeCircle(p, r + 7.0f + pulse * 3.0f,
                                  withAlpha(theme::kRed, 0.55f * pulse), 2.0f);
            renderer.text(L"!", {p.x - 8.0f, p.y - r - 26.0f, 16.0f, 18.0f},
                          16.0f, theme::kRedDeep, TextAlign::Center,
                          TextVAlign::Middle, theme::kFontSans, true);
        }

        // 瞌睡光环：范围内拖慢塔攻速（小BOSS范围更大、更强；大BOSS也有此能力）。
        if (monster.kind() == MonsterKind::Sleepy || boss) {
            const float ringR = monster.miniBoss() ? config::kCell * 3.2f
                                                   : config::kCell * 2.6f;
            const float wave = 0.5f + 0.5f * std::sin(time * 2.0f);
            renderer.fillCircle(p, ringR, withAlpha(s.color, 0.032f));
            renderer.strokeCircle(p, ringR,
                                  withAlpha(theme::kBlue, 0.15f + 0.06f * wave),
                                  1.1f);
            if (monster.kind() == MonsterKind::Sleepy) {
                renderer.text(L"困",
                              {p.x + r * 0.5f, p.y - r - 16.0f, 16.0f, 18.0f},
                              13.0f, withAlpha(theme::kBlue, 0.8f),
                              TextAlign::Center, TextVAlign::Middle,
                              theme::kFontSans, true);
            }
        }

        // 精英小签
        if (monster.elite() && !boss) {
            const RectF tag{p.x + r * 0.42f, p.y + r * 0.45f, 24.0f, 15.0f};
            renderer.fillRoundRect(tag, 4.0f, 0xE63A2E18);
            renderer.strokeRoundRect(tag, 4.0f, withAlpha(theme::kGold, 0.9f),
                                     0.8f);
            renderer.text(L"补", tag, 8.0f, theme::kGoldDeep, TextAlign::Center,
                          TextVAlign::Middle, theme::kFontSans, true);
        }

        // 减速 / 眩晕角标
        if (monster.slowTimer() > 0.0f) {
            const Vec2 badge{p.x - r * 0.82f, p.y - r * 0.82f};
            renderer.fillCircle(badge, 7.5f, 0xE62A3848);
            renderer.strokeCircle(badge, 7.5f, withAlpha(theme::kBlue, 0.8f),
                                  1.0f);
            renderer.text(L"缓", {badge.x - 7.5f, badge.y - 7.5f, 15.0f,
                                  15.0f},
                          8.0f, theme::kBlue, TextAlign::Center,
                          TextVAlign::Middle, theme::kFontSans, true);
        }
        if (monster.stunTimer() > 0.0f) {
            const Vec2 badge{p.x + r * 0.82f, p.y - r * 0.82f};
            renderer.fillCircle(badge, 7.5f, 0xE63A2E18);
            renderer.strokeCircle(badge, 7.5f, withAlpha(theme::kGoldDeep, 0.8f),
                                  1.0f);
            renderer.text(L"晕", {badge.x - 7.5f, badge.y - 7.5f, 15.0f, 15.0f},
                          8.0f, theme::kGoldDeep, TextAlign::Center,
                          TextVAlign::Middle, theme::kFontSans, true);
            for (int i = 0; i < 3; ++i) {
                const float a = time * 4.0f + i * 2.094f;
                renderer.fillCircle({p.x + std::cos(a) * (r + 8.0f),
                                     p.y - 4.0f + std::sin(a) * 5.0f},
                                    1.4f, withAlpha(theme::kGold, 0.8f));
            }
        }

        // 血条：普通怪受伤才显示，BOSS / 小BOSS 常驻
        if (boss || monster.miniBoss() || monster.hp() < monster.maxHp()) {
            const float w = boss ? r * 2.4f
                                 : (monster.miniBoss() ? r * 2.3f : r * 2.0f);
            const RectF bar{p.x - w * 0.5f, p.y - r - (boss ? 13.0f : 10.0f), w,
                            boss ? 5.5f : 4.0f};
            renderer.fillRoundRect(bar.expanded(1.2f), bar.h * 0.5f + 1.2f,
                                   0xAA060B14);
            renderer.fillRoundRect(bar, bar.h * 0.5f, 0x66000000);
            const float ratio = std::clamp(monster.hpRatio(), 0.0f, 1.0f);
            const std::uint32_t hpColor =
                monster.enraged() ? theme::kRed
                                  : mixColor(s.color, 0xFFFFFFFF, 0.15f);
            renderer.fillRoundRect({bar.x, bar.y, bar.w * ratio, bar.h},
                                   bar.h * 0.5f, hpColor);
            if (ratio > 0.04f) {
                renderer.fillRoundRect(
                    {bar.x + 1.2f, bar.y + 0.7f, std::max(0.0f, bar.w * ratio - 2.4f),
                     bar.h * 0.34f},
                    bar.h * 0.17f, 0x40FFFFFF);
            }

            // 精英护盾条：紧贴血条下方的一条金色细线
            if (monster.maxShield() > 0.0f && monster.shield() > 0.0f) {
                const RectF shieldBar{bar.x, bar.bottom() + 1.5f, bar.w, 2.2f};
                const float shieldRatio = std::clamp(
                    monster.shield() / monster.maxShield(), 0.0f, 1.0f);
                renderer.fillRoundRect(shieldBar, 1.0f, 0x2A000000);
                renderer.fillRoundRect(
                    {shieldBar.x, shieldBar.y, shieldBar.w * shieldRatio,
                     shieldBar.h},
                    1.0f, withAlpha(theme::kGold, 0.9f));
            }
        }

        // 瞄准镜集火目标：红色旋转准星，提示全场塔正在转火。
        if (focusTargetId >= 0 && monster.id() == focusTargetId) {
            const float rot = time * 2.6f;
            for (int i = 0; i < 4; ++i) {
                const float a = rot + static_cast<float>(i) * 1.5707963f;
                const float inR = r + 6.0f;
                const float outR = r + 13.0f;
                const Vec2 from{p.x + std::cos(a) * inR,
                                p.y + std::sin(a) * inR};
                const Vec2 to{p.x + std::cos(a) * outR,
                              p.y + std::sin(a) * outR};
                renderer.line(from, to, withAlpha(theme::kRed, 0.95f), 2.2f);
            }
            renderer.strokeCircle(p, r + 9.0f, withAlpha(theme::kRed, 0.85f),
                                  1.4f);
            renderer.text(L"集火", {p.x - 18.0f, p.y - r - 28.0f, 36.0f, 16.0f},
                          10.0f, theme::kRedDeep, TextAlign::Center,
                          TextVAlign::Middle, theme::kFontSans, true);
        }
    }
}

} // namespace cwd
