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

// 强壮肱二头肌：用粗线 + 拳头 + 鼓起的肌肉表达；体测合体后加跳动火焰。
// 深色画布上的浅色图标：保留学科色相，略微提亮，避免糊进背景。
std::uint32_t liftIconColor(std::uint32_t color) {
    return mixColor(color, 0xFFFFF3D6, 0.28f);
}

void drawBicepIcon(Renderer& renderer, Vec2 c, float s, std::uint32_t color,
                   float alpha, bool flame, float time) {
    const std::uint32_t ink = withAlpha(color, alpha);
    renderer.line({c.x - s * 0.62f, c.y + s * 0.28f},
                  {c.x - s * 0.18f, c.y - s * 0.16f}, ink, s * 0.34f);
    renderer.line({c.x - s * 0.18f, c.y - s * 0.16f},
                  {c.x + s * 0.36f, c.y - s * 0.42f}, ink, s * 0.25f);
    renderer.fillCircle({c.x + s * 0.43f, c.y - s * 0.48f}, s * 0.16f, ink);
    renderer.fillCircle({c.x - s * 0.08f, c.y - s * 0.06f}, s * 0.23f, ink);
    // 肌肉高光，浅色小弧让图标不糊成一团。
    renderer.line({c.x - s * 0.25f, c.y - s * 0.02f},
                  {c.x - s * 0.02f, c.y + s * 0.08f},
                  withAlpha(0xFFFFF8E5, alpha * 0.55f), s * 0.08f);

    if (!flame) return;
    for (int i = 0; i < 3; ++i) {
        const float phase = time * (6.0f + i) + i * 1.7f;
        const float flick = 0.7f + 0.3f * std::sin(phase);
        const float baseX = c.x - s * 0.5f + i * s * 0.34f;
        const float baseY = c.y - s * 0.45f;
        const float h = s * (0.38f + 0.16f * flick);
        const std::vector<Vec2> tongue = {
            {baseX - s * 0.12f, baseY}, {baseX, baseY - h},
            {baseX + s * 0.12f, baseY}};
        renderer.fillPolygon(tongue,
                             withAlpha(0xFFF08A2E, alpha * (0.65f + 0.2f * flick)));
        const std::vector<Vec2> core = {
            {baseX - s * 0.055f, baseY}, {baseX, baseY - h * 0.58f},
            {baseX + s * 0.055f, baseY}};
        renderer.fillPolygon(core,
                             withAlpha(0xFFFFD36A, alpha * (0.75f + 0.15f * flick)));
    }
}

// 思政书本：翻开的两页 + 书脊；综测合体后书页开始翻动。
void drawBookIcon(Renderer& renderer, Vec2 c, float s, std::uint32_t color,
                  float alpha, bool flip, float time) {
    const float w = s * 0.62f;
    const float h = s * 0.5f;
    const std::uint32_t fill = withAlpha(color, alpha * 0.55f);
    const std::uint32_t ink = withAlpha(color, alpha);
    const std::vector<Vec2> left = {
        {c.x - w, c.y - h * 0.75f}, {c.x, c.y - h * 0.5f},
        {c.x, c.y + h * 0.75f}, {c.x - w, c.y + h * 0.5f}};
    const std::vector<Vec2> right = {
        {c.x, c.y - h * 0.5f}, {c.x + w, c.y - h * 0.75f},
        {c.x + w, c.y + h * 0.5f}, {c.x, c.y + h * 0.75f}};
    renderer.fillPolygon(left, fill);
    renderer.fillPolygon(right, fill);
    renderer.polyline(left, ink, 1.0f, true);
    renderer.polyline(right, ink, 1.0f, true);
    renderer.line({c.x, c.y - h * 0.5f}, {c.x, c.y + h * 0.75f}, ink, 1.1f);
    for (int row = 0; row < 2; ++row) {
        const float dy = h * (0.08f + row * 0.3f);
        renderer.line({c.x - w * 0.75f, c.y - h * 0.25f + dy},
                      {c.x - w * 0.18f, c.y - h * 0.08f + dy},
                      withAlpha(color, alpha * 0.5f), 0.7f);
        renderer.line({c.x + w * 0.18f, c.y - h * 0.08f + dy},
                      {c.x + w * 0.75f, c.y - h * 0.25f + dy},
                      withAlpha(color, alpha * 0.5f), 0.7f);
    }

    if (!flip) return;
    // 周期性翻页：从右页立起、落下、再立起。
    const float t = 0.5f + 0.5f * std::sin(time * 2.8f + c.x * 0.03f);
    const float reach = w * (0.18f + 0.72f * t);
    const float lift = h * (0.55f + 0.35f * t);
    const Vec2 tip{c.x + reach, c.y - lift};
    const std::vector<Vec2> page = {
        {c.x, c.y - h * 0.5f}, tip, {c.x + reach * 0.75f, c.y + h * 0.42f},
        {c.x, c.y + h * 0.75f}};
    renderer.fillPolygon(page, withAlpha(0xFFF3E4C0, alpha * 0.9f));
    renderer.polyline(page, ink, 0.9f, true);
}

void drawPaperStack(Renderer& renderer, Vec2 pos, std::uint32_t color,
                    bool real, float time) {
    const int sheets = real ? 5 : 3;
    const float w = real ? 17.0f : 13.0f;
    const float h = real ? 11.0f : 8.0f;
    const float bob = std::sin(time * 13.0f) * 0.8f;
    for (int i = sheets - 1; i >= 0; --i) {
        const float ox = -static_cast<float>(i) * 1.3f;
        const float oy = -static_cast<float>(i) * 1.1f;
        const RectF sheet{pos.x - w * 0.5f + ox, pos.y - h * 0.5f + oy + bob,
                          w, h};
        renderer.fillRoundRect(
            sheet, 1.2f,
            withAlpha(mixColor(0xFFFFF8E8, color, 0.12f), 0.97f));
        renderer.strokeRoundRect(sheet, 1.2f, color, 0.9f);
        if (i == 0) {
            renderer.line({sheet.x + 2.0f, sheet.y + h * 0.35f},
                          {sheet.right() - 2.0f, sheet.y + h * 0.35f},
                          withAlpha(color, 0.75f), 0.8f);
            renderer.line({sheet.x + 2.0f, sheet.y + h * 0.66f},
                          {sheet.right() - 4.0f, sheet.y + h * 0.66f},
                          withAlpha(color, 0.55f), 0.7f);
        }
    }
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
        const float auraRadius = s.rangeCells * config::kCell;
        if (!s.globalAura && s.rangeCells > 0.0f) {
            renderer.fillCircle(center, auraRadius,
                               withAlpha(tower->color(), 0.035f));
            renderer.dashedRoundRect(
                {center.x - auraRadius, center.y - auraRadius,
                 auraRadius * 2.0f, auraRadius * 2.0f},
                auraRadius, withAlpha(tower->color(), 0.22f), 1.1f, 7.0f);
        } else if (s.globalAura) {
            renderer.strokeCircle(center, config::kCell * 0.72f,
                                  withAlpha(theme::kGold, 0.26f), 1.0f);
        }

        // 思政/综测光环内飘着浅浅的书本；综测升级后书页会翻动。
        const bool bookAura = tower->kind() == TowerKind::Ideology ||
                              tower->kind() == TowerKind::Comprehensive;
        if (bookAura) {
            const bool flip = tower->kind() == TowerKind::Comprehensive;
            const float iconRadius =
                (s.globalAura || s.rangeCells <= 0.0f) ? 94.0f
                                                        : auraRadius * 0.56f;
            const float alpha = flip ? 0.38f : 0.30f;
            const std::uint32_t iconColor = liftIconColor(tower->color());
            for (int i = 0; i < 3; ++i) {
                const float angle = -2.3f + i * 2.2f + time * 0.18f;
                const Vec2 at{center.x + std::cos(angle) * iconRadius,
                              center.y + std::sin(angle) * iconRadius};
                drawBookIcon(renderer, at, 13.0f + (i == 0 ? 2.0f : 0.0f),
                             iconColor, alpha, flip, time + i * 0.7f);
            }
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
        // 减伤圈里画浅色肱二头肌；体测合体后肌肉旁会冒出火焰。
        const bool flame = tower->kind() == TowerKind::Fitness;
        const float iconRadius = radius * 0.52f;
        const std::uint32_t iconColor = liftIconColor(tower->color());
        for (int i = 0; i < 3; ++i) {
            const float angle = 0.6f + i * 2.05f - time * 0.12f;
            const Vec2 at{center.x + std::cos(angle) * iconRadius,
                          center.y + std::sin(angle) * iconRadius};
            drawBicepIcon(renderer, at, 15.0f + (i == 1 ? 2.0f : 0.0f),
                          iconColor, flame ? 0.38f : 0.30f, flame,
                          time + i * 0.9f);
        }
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
                // 成堆试卷：题库 3 张，真题 5 张，真题更厚更大。
                drawPaperStack(renderer, p.pos, color,
                               p.kind == TowerKind::RealQuestion, time);
                break;
            }
            case TowerKind::Code:
            case TowerKind::Program: {
                // 代码塔是一对尖括号，程序塔则叠成更复杂的代码块。
                renderer.fillCircle(p.pos, 2.2f, color);
                if (p.kind == TowerKind::Program) {
                    renderer.text(L"</>", {p.pos.x - 13.0f, p.pos.y - 8.0f,
                                            26.0f, 14.0f},
                                  7.5f, color, TextAlign::Center,
                                  TextVAlign::Middle, theme::kFontMono, true);
                } else {
                    renderer.line({p.pos.x - 5.0f, p.pos.y - 2.0f},
                                  {p.pos.x - 1.0f, p.pos.y}, color, 1.2f);
                    renderer.line({p.pos.x - 1.0f, p.pos.y},
                                  {p.pos.x - 5.0f, p.pos.y + 2.0f}, color, 1.2f);
                    renderer.line({p.pos.x + 1.0f, p.pos.y - 2.0f},
                                  {p.pos.x + 5.0f, p.pos.y}, color, 1.2f);
                    renderer.line({p.pos.x + 5.0f, p.pos.y},
                                  {p.pos.x + 1.0f, p.pos.y + 2.0f}, color, 1.2f);
                }
                break;
            }
            case TowerKind::Translation: {
                // 翻译塔：一张双语小卡片“A译”，命中时再扩散一圈。
                const RectF card{p.pos.x - 9.0f, p.pos.y - 6.0f, 18.0f, 12.0f};
                renderer.fillRoundRect(card, 3.0f, 0xFFFFF8E5);
                renderer.strokeRoundRect(card, 3.0f, color, 1.0f);
                renderer.text(L"A译", card, 6.5f, color, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSans, true);
                break;
            }
            case TowerKind::Math: {
                renderer.fillCircle(p.pos, 4.2f, withAlpha(color, 0.16f));
                renderer.fillCircle(p.pos, 2.6f, color);
                renderer.text(L"∑", {p.pos.x - 8.0f, p.pos.y - 8.0f, 16.0f,
                                     16.0f},
                              8.0f, 0xFFFFF8E5, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSerif, true);
                break;
            }
            case TowerKind::English: {
                renderer.fillCircle(p.pos, 4.0f, withAlpha(color, 0.16f));
                renderer.fillCircle(p.pos, 2.6f, color);
                renderer.text(L"A", {p.pos.x - 6.0f, p.pos.y - 8.0f, 12.0f,
                                     16.0f},
                              8.0f, 0xFFFFF8E5, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSans, true);
                break;
            }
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
