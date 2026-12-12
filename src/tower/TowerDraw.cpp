// =============================================================================
//  TowerDraw.cpp  ·  塔、光环、弹道、建造预览的绘制（B 模块）
//  ---------------------------------------------------------------------------
//  视觉规范来自 PPT：
//      米白卡片 + 学科色描边 + 宋体汉字，合体塔用双线金框。
//  塔本身没有贴图，全部用 GDI+ 几何图形画出来，换电脑也不会缺资源。
// =============================================================================
#include "TowerManager.h"

#include "TowerCatalog.h"
#include "../core/Theme.h"
#include "../monster/MonsterManager.h"
#include "../ui/GameState.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace cwd {
namespace {

RectF scaledAround(const RectF& rect, float scale) {
    const float w = rect.w * scale;
    const float h = rect.h * scale;
    return {rect.cx() - w * 0.5f, rect.cy() - h * 0.5f, w, h};
}

bool recipeBetween(TowerKind a, TowerKind b) {
    TowerKind result = TowerKind::None;
    return findMerge(a, b, result);
}

std::uint32_t contrastInk(std::uint32_t color) {
    (void)color;
    return theme::kInk;
}

} // namespace

void TowerManager::draw(Renderer& renderer, const Map& map,
                        const GameState& state,
                        const MonsterManager& monsters, float time) const {
    // ---------------------------------------------------------------------
    // 1. 光环范围：常驻只画虚线，选中时再加强
    // ---------------------------------------------------------------------
    for (const auto& tower : towers_) {
        if (!tower || !tower->alive() || !tower->isAura()) continue;
        const Vec2 center = tower->center(map);
        const auto& s = tower->stats();
        if (!s.globalAura && s.rangeCells > 0.0f) {
            const float radius = s.rangeCells * config::kCell;
            renderer.fillCircle(center, radius, withAlpha(tower->color(), 0.035f));
            renderer.dashedRoundRect(
                {center.x - radius, center.y - radius, radius * 2.0f,
                 radius * 2.0f},
                radius, withAlpha(tower->color(), 0.22f), 1.1f, 7.0f);
        } else if (s.globalAura) {
            renderer.strokeCircle(center, config::kCell * 0.72f,
                                  withAlpha(theme::kGold, 0.26f), 1.0f);
        }
    }

    // ---------------------------------------------------------------------
    // 1b. 体测塔减伤光环：以护盾绿画一圈，表示“这里更抗打”。
    // ---------------------------------------------------------------------
    for (const auto& tower : towers_) {
        if (!tower || !tower->alive() || !tower->isDefenseAura()) continue;
        const auto& s = tower->stats();
        const Vec2 center = tower->center(map);
        const float radius = s.defenseRangeCells * config::kCell;
        renderer.fillCircle(center, radius, withAlpha(theme::kGreen, 0.045f));
        renderer.strokeCircle(center, radius, withAlpha(theme::kGreen, 0.32f),
                              1.2f);
    }

    // ---------------------------------------------------------------------
    // 2. 选中塔的射程
    // ---------------------------------------------------------------------
    const Tower* selected = state.selectedCell.valid()
                                ? find(state.selectedCell)
                                : nullptr;
    if (selected && selected->alive()) {
        const Vec2 center = selected->center(map);
        const float radius = std::max(
            config::kCell * 1.4f, selected->stats().rangeCells * config::kCell);
        renderer.fillCircle(center, radius,
                            withAlpha(selected->color(), 0.055f));
        renderer.strokeCircle(center, radius,
                              withAlpha(selected->color(), 0.72f), 1.4f);
        renderer.dashedRoundRect(map.cellRect(selected->cell()).inset(3.0f),
                                8.0f, withAlpha(theme::kGoldDeep, 0.85f), 2.0f,
                                6.0f);

        // 选中塔相邻的可合体提示：金色虚线连到邻居
        for (int dr = -1; dr <= 1; ++dr) {
            for (int dc = -1; dc <= 1; ++dc) {
                if (std::abs(dr) + std::abs(dc) != 1) continue;
                const Cell neighbor{selected->cell().r + dr,
                                    selected->cell().c + dc};
                const Tower* other = find(neighbor);
                if (!other || !other->alive()) continue;
                if (!recipeBetween(selected->kind(), other->kind())) continue;
                renderer.line(center, other->center(map),
                              withAlpha(theme::kGold, 0.72f), 1.8f, true, 4.0f);
                const Vec2 mid = (center + other->center(map)) * 0.5f;
                renderer.fillRoundRect({mid.x - 22.0f, mid.y - 9.0f, 44.0f,
                                        18.0f},
                                       6.0f, 0xF23D3422);
                renderer.text(L"可合体", {mid.x - 22.0f, mid.y - 9.0f, 44.0f,
                                           18.0f},
                              9.0f, theme::kGoldDeep, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSans, true);
            }
        }
    }

    // ---------------------------------------------------------------------
    // 3. 塔本体
    // ---------------------------------------------------------------------
    for (const auto& tower : towers_) {
        if (!tower || !tower->alive()) continue;
        const auto& s = tower->stats();
        const RectF cellRect = map.cellRect(tower->cell());
        const float spawnScale = 0.68f + 0.32f * tower->spawnAnim();
        const RectF card = scaledAround(cellRect.inset(6.0f), spawnScale);
        const float pulse = 0.5f + 0.5f * std::sin(time * 2.4f +
                                                   tower->cell().c * 0.7f);

        // 阴影与卡片：塔数量多，用单层阴影 + 平铺底色替代 6 层阴影与渐变，
        // 避免每帧 80 个 LinearGradientBrush / 480 次圆角路径填充的开销。
        renderer.fillRoundRect({card.x + 2.0f, card.y + 3.0f, card.w, card.h},
                               8.0f, 0x1A000000);
        renderer.fillRoundRect(card, 8.0f,
                               mixColor(theme::kCard, tower->color(), 0.06f));
        renderer.strokeRoundRect(card, 8.0f, withAlpha(tower->color(), 0.85f),
                                 tower->isMerged() ? 2.2f : 1.6f);

        // 底部学科色带
        renderer.fillRoundRect(
            {card.x + 5.0f, card.bottom() - 7.0f, card.w - 10.0f, 3.0f},
            1.5f, withAlpha(tower->color(), 0.68f));

        // 合体塔：双线金框 + 四角小菱形
        if (tower->isMerged()) {
            renderer.strokeRoundRect(card.inset(3.0f), 6.0f,
                                     withAlpha(theme::kGold, 0.72f), 1.0f);
            const float d = 2.6f;
            const Vec2 corners[4] = {
                {card.x + 4.0f, card.y + 4.0f},
                {card.right() - 4.0f, card.y + 4.0f},
                {card.x + 4.0f, card.bottom() - 4.0f},
                {card.right() - 4.0f, card.bottom() - 4.0f}
            };
            for (const auto& p : corners) {
                renderer.fillPolygon(
                    {{p.x, p.y - d}, {p.x + d, p.y}, {p.x, p.y + d},
                     {p.x - d, p.y}},
                    theme::kGold);
            }
        }

        // 选中描边
        if (state.selectedCell == tower->cell()) {
            renderer.strokeRoundRect(card.expanded(2.0f), 9.0f,
                                     withAlpha(theme::kGoldDeep, 0.9f), 2.0f);
        }

        // 攻击反馈：向外扩散的小环
        if (tower->attackAnim() > 0.0f) {
            const float t = 1.0f - tower->attackAnim();
            renderer.strokeCircle(card.center(), 10.0f + t * 18.0f,
                                  withAlpha(tower->color(),
                                            tower->attackAnim() * 0.45f),
                                  1.3f);
        }

        // 字
        const std::wstring glyph = tower->glyph();
        const float glyphSize = glyph.size() >= 2 ? 18.0f : 24.0f;
        renderer.text(glyph, {card.x, card.y - 1.0f, card.w, card.h - 3.0f},
                      glyphSize, contrastInk(tower->color()), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);

        // 合体塔的微光
        if (tower->isMerged()) {
            renderer.fillCircle(
                {card.right() - 8.0f, card.y + 8.0f}, 2.0f,
                withAlpha(theme::kGold, 0.55f + 0.35f * pulse));
        }

        // 血条（只有受伤才显示，避免 80 根血条糊满地图）
        if (tower->hp() < tower->maxHp()) {
            const RectF bar{card.x + 4.0f, card.bottom() - 11.0f,
                            card.w - 8.0f, 3.4f};
            renderer.fillRoundRect(bar, 1.7f, 0x33000000);
            renderer.fillRoundRect(
                {bar.x, bar.y, bar.w * std::clamp(tower->hpRatio(), 0.0f, 1.0f),
                 bar.h},
                1.7f,
                tower->hpRatio() < 0.35f ? theme::kRed : theme::kGreen);
        }

        // 受击白闪
        if (tower->flash() > 0.0f) {
            renderer.fillRoundRect(card, 8.0f,
                                   withAlpha(0xFFFFFFFF,
                                             tower->flash() * 0.45f));
        }

        // 护盾：淡绿色气泡环 + 左上角数值。
        if (tower->shield() > 0) {
            renderer.strokeCircle(card.center(), card.w * 0.5f + 3.0f,
                                  withAlpha(theme::kGreen, 0.55f), 1.4f);
            const RectF sh{card.x + 4.0f, card.y + 4.0f, 22.0f, 11.0f};
            renderer.fillRoundRect(sh, 3.0f, 0xE6323A44);
            renderer.text(std::to_wstring(tower->shield()), sh, 7.0f,
                          theme::kGreen, TextAlign::Center, TextVAlign::Middle,
                          theme::kFontMono, true);
        }

        // 瞌睡怪的“困”光环影响：蓝色淡染 + 角标，提示这座塔攻速被拖慢。
        if (monsters.drowsyFactor(card.center()) < 0.999f) {
            renderer.fillRoundRect(card, 8.0f, 0x16305F8A);
            const RectF badge{card.right() - 17.0f, card.y - 4.0f, 16.0f,
                              16.0f};
            renderer.fillCircle({badge.cx(), badge.cy()}, 8.0f, 0xE6323A44);
            renderer.strokeCircle({badge.cx(), badge.cy()}, 8.0f,
                                  withAlpha(theme::kBlue, 0.85f), 1.0f);
            renderer.text(L"困", badge, 8.0f, theme::kBlue, TextAlign::Center,
                          TextVAlign::Middle, theme::kFontSans, true);
        }
    }

    // ---------------------------------------------------------------------
    // 4. 弹道
    // ---------------------------------------------------------------------
    for (const auto& p : projectiles_) {
        if (!p.active) continue;
        const std::uint32_t color = towerColor(p.kind);
        const Vec2 dir = (p.pos - p.prev);
        const float speed = dir.length();
        if (speed > 0.1f) {
            renderer.line(p.prev, p.pos, withAlpha(color, 0.30f), 3.0f);
            renderer.line(p.prev, p.pos, withAlpha(color, 0.75f), 1.2f);
        }

        switch (p.kind) {
            case TowerKind::Question:
            case TowerKind::RealQuestion: {
                const float r = p.kind == TowerKind::RealQuestion ? 4.6f : 3.2f;
                renderer.fillPolygon(
                    {{p.pos.x, p.pos.y - r}, {p.pos.x + r, p.pos.y},
                     {p.pos.x, p.pos.y + r}, {p.pos.x - r, p.pos.y}},
                    color);
                break;
            }
            case TowerKind::Code:
            case TowerKind::Program:
                renderer.fillCircle(p.pos, 2.2f, color);
                renderer.line({p.pos.x - 5.0f, p.pos.y}, {p.pos.x + 1.0f,
                                                          p.pos.y},
                              withAlpha(color, 0.8f), 1.0f);
                break;
            default:
                renderer.fillCircle(p.pos, 3.2f, color);
                renderer.fillCircle(p.pos, 1.2f, 0xFFFFF8E5);
                break;
        }
    }

    // ---------------------------------------------------------------------
    // 5. 算法塔的存档光束（Effects 也画，但这里保留一层更锐利的内线）
    // ---------------------------------------------------------------------
    for (const auto& b : beams_) {
        const float t = std::max(0.0f, b.life / b.maxLife);
        renderer.line(b.a, b.b, withAlpha(b.color, t * 0.9f), b.width);
    }
}

void TowerManager::drawGhost(Renderer& renderer, const Map& map,
                             const GameState& state, float time) const {
    if (!isBaseTower(state.buildKind)) return;    if (!state.hoverCell.valid()) return;

    const TowerKind kind = state.buildKind;
    const Cell cell = state.hoverCell;
    const bool terrainOk = map.canPlace(cell);
    const bool affordable = state.points >= towerCost(kind);
    const bool valid = terrainOk && affordable;
    const std::uint32_t accent = valid ? towerColor(kind) : theme::kRed;
    const RectF cellRect = map.cellRect(cell);
    const Vec2 center = cellRect.center();
    const float range = towerRangePx(kind);
    const float pulse = 0.88f + 0.12f * std::sin(time * 4.5f);

    renderer.fillCircle(center, range, withAlpha(accent, 0.05f));
    renderer.strokeCircle(center, range, withAlpha(accent, 0.38f * pulse), 1.2f);

    const RectF card = cellRect.inset(7.0f);
    renderer.fillRoundRect(card, 8.0f, withAlpha(theme::kCard, 0.72f));
    renderer.dashedRoundRect(card, 8.0f, withAlpha(accent, 0.9f), 1.6f, 5.0f);
    renderer.text(towerGlyph(kind),
                  {card.x, card.y - 1.0f, card.w, card.h - 3.0f},
                  towerGlyph(kind).size() >= 2 ? 17.0f : 23.0f,
                  withAlpha(theme::kInk, 0.58f), TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSerif, true);

    // 费用标签
    const std::wstring costText = std::to_wstring(towerCost(kind));
    const RectF costBox{card.cx() - 22.0f, card.bottom() + 2.0f, 44.0f, 15.0f};
    renderer.fillRoundRect(costBox, 5.0f,
                           valid ? 0xE6323A44 : 0xE6462825);
    renderer.text(costText, costBox, 9.0f,
                  valid ? theme::kGoldDeep : theme::kRedDeep, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontMono, true);

    if (!valid) {
        const std::wstring reason = !terrainOk ? L"×" : L"灵感不足";
        renderer.text(reason, {cellRect.x, cellRect.y + 36.0f, cellRect.w,
                               16.0f},
                      9.0f, theme::kRedDeep, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, true);
    }

    // 放到已有塔旁边时，提示“放下去即可合体”
    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            if (std::abs(dr) + std::abs(dc) != 1) continue;
            const Tower* other = find({cell.r + dr, cell.c + dc});
            if (other && other->alive() && recipeBetween(kind, other->kind())) {
                renderer.line(center, other->center(map),
                              withAlpha(theme::kGold, 0.65f), 1.4f, true,
                              4.0f);
                renderer.fillRoundRect({center.x - 24.0f, center.y - 38.0f,
                                        48.0f, 17.0f},
                                       5.0f, 0xF23D3422);
                renderer.text(L"放此可合体",
                              {center.x - 24.0f, center.y - 38.0f, 48.0f,
                               17.0f},
                              8.0f, theme::kGoldDeep, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSans, true);
            }
        }
    }
}

} // namespace cwd
