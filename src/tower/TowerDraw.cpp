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

void drawDiamond(Renderer& renderer, Vec2 c, float rx, float ry,
                 std::uint32_t color) {
    renderer.fillPolygon({{c.x, c.y - ry},
                          {c.x + rx, c.y},
                          {c.x, c.y + ry},
                          {c.x - rx, c.y}},
                         color);
}

void drawStar(Renderer& renderer, Vec2 c, float outer, float inner,
              int points, float rotation, std::uint32_t color) {
    std::vector<Vec2> pts;
    pts.reserve(static_cast<std::size_t>(points * 2));
    const float step = 3.14159265359f / static_cast<float>(points);
    for (int i = 0; i < points * 2; ++i) {
        const float angle = rotation + static_cast<float>(i) * step;
        const float radius = (i % 2 == 0) ? outer : inner;
        pts.push_back({c.x + std::cos(angle) * radius,
                       c.y + std::sin(angle) * radius});
    }
    renderer.fillPolygon(pts, color);
}

// 四角金色包角（L 形折线），Lv.2 起替换/叠加在角上。
void drawCornerBrackets(Renderer& renderer, const RectF& card, float inset,
                        float arm, std::uint32_t color, float width) {
    const float l = card.x + inset;
    const float t = card.y + inset;
    const float r = card.right() - inset;
    const float b = card.bottom() - inset;
    renderer.polyline({{l + arm, t}, {l, t}, {l, t + arm}}, color, width);
    renderer.polyline({{r - arm, t}, {r, t}, {r, t + arm}}, color, width);
    renderer.polyline({{l + arm, b}, {l, b}, {l, b - arm}}, color, width);
    renderer.polyline({{r - arm, b}, {r, b}, {r, b - arm}}, color, width);
}

// 王冠：Lv.3 起出现在卡片上沿，Lv.4 更大并带中心宝石。
void drawCrown(Renderer& renderer, Vec2 baseCenter, float halfW, float height,
               float pulse, float alpha) {
    const float x = baseCenter.x;
    const float y = baseCenter.y;
    const std::vector<Vec2> crown = {
        {x - halfW, y},
        {x - halfW * 1.04f, y - height * 0.60f},
        {x - halfW * 0.52f, y - height * 0.26f},
        {x, y - height},
        {x + halfW * 0.52f, y - height * 0.26f},
        {x + halfW * 1.04f, y - height * 0.60f},
        {x + halfW, y}};
    renderer.fillPolygon(crown, withAlpha(theme::kGoldDeep, alpha));
    renderer.polyline(crown, withAlpha(theme::kGoldPale, alpha), 1.0f, true);
    renderer.line({x - halfW, y - 1.2f}, {x + halfW, y - 1.2f},
                  withAlpha(theme::kGoldPale, alpha), 1.5f);
    const std::uint32_t tip = withAlpha(theme::kGoldPale, alpha);
    renderer.fillCircle({x - halfW * 1.04f, y - height * 0.60f}, 1.15f, tip);
    renderer.fillCircle({x, y - height}, 1.4f + 0.35f * pulse, tip);
    renderer.fillCircle({x + halfW * 1.04f, y - height * 0.60f}, 1.15f, tip);
    drawDiamond(renderer, {x, y - height * 0.42f}, 1.5f, 1.9f,
                withAlpha(theme::kRed, alpha));
}

// 金翼：Lv.3 三片羽、Lv.4 四片羽，从卡片左右两侧向外展开。
// 画在卡片之前，羽根被卡片压住。
void drawTowerWings(Renderer& renderer, const RectF& card, int feathers,
                    std::uint32_t color, float alpha, float pulse) {
    const Vec2 c = card.center();
    const float scale = card.w / 52.0f;
    for (int side = -1; side <= 1; side += 2) {
        const float edgeX = side < 0 ? card.x : card.right();
        for (int i = 0; i < feathers; ++i) {
            const float t = feathers > 1
                                ? static_cast<float>(i) /
                                      static_cast<float>(feathers - 1)
                                : 0.5f;
            const float y0 = c.y - 9.0f * scale + t * 18.0f * scale;
            const float reach = (6.5f - std::fabs(t - 0.35f) * 4.2f) * scale *
                                (0.9f + 0.1f * pulse);
            const float droop = (t - 0.3f) * 5.5f * scale;
            const std::uint32_t col = (i % 2 == 0)
                                          ? withAlpha(theme::kGoldPale, alpha)
                                          : withAlpha(color, alpha * 0.95f);
            renderer.line({edgeX, y0}, {edgeX + side * reach, y0 + droop}, col,
                          1.6f);
        }
    }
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
                                       6.0f, 0xF2172740);
                renderer.text(L"可合体", {mid.x - 22.0f, mid.y - 9.0f, 44.0f,
                                           18.0f},
                              9.0f, theme::kGoldPale, TextAlign::Center,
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
        const bool merged = tower->isMerged();
        // 形态等级：基础塔为 0；合体塔随升级 1→4 改变外观形态：
        //   Lv.1 金框卡 → Lv.2 包角+山纹 → Lv.3 金翼+王冠 → Lv.4 旋转光辉+流光+星辉。
        const int form = merged
                             ? std::clamp(tower->level(), 1, Tower::kMaxLevel)
                             : 0;
        const Vec2 center = card.center();
        const std::uint32_t color = tower->color();

        // 卡片背后的形态装饰：先画再被卡片压住，形成从卡后伸出的轮廓。
        if (form >= 3) {
            const float haloR = card.w * (form >= 4 ? 0.595f : 0.60f);
            renderer.strokeCircle(center, haloR,
                                  withAlpha(color, 0.30f + 0.20f * pulse),
                                  form >= 4 ? 1.5f : 1.3f);
            drawTowerWings(renderer, card, form >= 4 ? 4 : 3, color,
                           0.55f + 0.25f * pulse, pulse);
        }
        if (form >= 4) {
            // 觉醒形态：八道缓慢旋转的光芒，在格子四角处最长。
            const float rotation = time * 0.55f;
            const float innerR = card.w * 0.46f;
            for (int i = 0; i < 8; ++i) {
                const float angle =
                    rotation + static_cast<float>(i) * 0.785398f;
                const Vec2 dir{std::cos(angle), std::sin(angle)};
                const float maxR =
                    (cellRect.w * 0.5f - 1.0f) /
                    std::max(std::fabs(dir.x), std::fabs(dir.y));
                const float diagonal = std::fabs(std::sin(2.0f * angle));
                const float outerR =
                    std::min(maxR, card.w * 0.60f + 7.0f * diagonal);
                if (outerR <= innerR + 1.0f) continue;
                const float reach = 0.78f + 0.22f * pulse;
                const Vec2 tip =
                    center + dir * (innerR + (outerR - innerR) * reach);
                const std::uint32_t rayColor =
                    (i % 2 == 0)
                        ? withAlpha(theme::kGold, 0.55f + 0.30f * pulse)
                        : withAlpha(color, 0.55f + 0.25f * pulse);
                renderer.line(center + dir * innerR, tip, rayColor,
                              i % 2 == 0 ? 1.9f : 1.4f);
                renderer.fillCircle(tip, 1.25f,
                                    withAlpha(theme::kGoldPale, 0.85f));
            }
            for (int i = 0; i < 3; ++i) {
                const float start =
                    -time * 70.0f + static_cast<float>(i) * 120.0f;
                renderer.arc(center, card.w * 0.595f, start, 62.0f,
                             withAlpha(theme::kGoldPale,
                                       0.40f + 0.25f * pulse),
                             1.3f);
            }
        }

        // 阴影与卡片：塔数量多，用单层阴影 + 平铺底色替代 6 层阴影与渐变，
        // 避免每帧 80 个 LinearGradientBrush / 480 次圆角路径填充的开销。
        // 学科色光晕：合体塔更亮，并随形态等级增强。
        if (form >= 4) {
            renderer.glow(center, card.w * 0.66f, color,
                          0.35f + 0.20f * pulse);
        }
        renderer.glowRoundRect(card, 8.0f,
                               merged ? 5.6f + 0.7f * (form - 1) : 4.0f,
                               color,
                               merged ? 1.05f + 0.12f * (form - 1) : 0.7f);
        renderer.fillRoundRect({card.x + 2.0f, card.y + 3.5f, card.w, card.h},
                               8.0f, 0x38000000);
        renderer.fillRoundRect(
            card, 8.0f,
            mixColor(theme::kCard, color,
                     merged ? 0.20f + 0.03f * (form - 1) : 0.20f));
        // 顶部玻璃高光：一条柔和的亮面，让卡片有体积感。
        renderer.fillRoundRect({card.x + 2.5f, card.y + 2.5f, card.w - 5.0f,
                                card.h * 0.42f},
                               6.0f, 0x12FFFFFF);
        renderer.strokeRoundRect(
            card, 8.0f, withAlpha(color, 0.95f),
            merged ? 2.2f + 0.28f * (form - 1) : 1.8f);

        // 底部学科色带：等级越高越厚，带上的星标数量 = 当前等级。
        const float bandH = merged ? 3.4f + 0.35f * (form - 1) : 3.4f;
        const float bandY = card.bottom() - 4.4f - bandH;
        renderer.fillRoundRect({card.x + 5.0f, bandY, card.w - 10.0f, bandH},
                               1.7f, withAlpha(color, 0.92f));

        // 合体塔装饰：金框与角饰随等级逐级加码。
        if (merged) {
            const float frameInset = form >= 4 ? 2.6f : 3.0f;
            renderer.strokeRoundRect(
                card.inset(frameInset), 6.0f, withAlpha(theme::kGold, 0.9f),
                form >= 3 ? 1.5f : (form == 2 ? 1.3f : 1.1f));
            if (form >= 2) {
                drawCornerBrackets(renderer, card, 4.6f, 6.0f,
                                   withAlpha(theme::kGoldPale, 0.9f), 1.5f);
            }
            if (form == 2) {
                // 强化形态：卡片上沿多一枚山形纹章。
                const float cx = center.x;
                const float ty = card.y + 0.5f;
                renderer.polyline({{cx - 5.0f, ty + 3.0f}, {cx, ty - 2.0f},
                                   {cx + 5.0f, ty + 3.0f}},
                                  withAlpha(theme::kGoldPale, 0.95f), 1.5f);
                drawDiamond(renderer, {cx, ty - 2.6f}, 1.9f, 2.3f,
                            theme::kGoldPale);
            }
            if (form == 1 || form == 3 || form == 4) {
                const float d = form >= 4 ? 3.6f : (form == 3 ? 3.2f : 2.8f);
                const float inset = form >= 4 ? 4.4f : 4.0f;
                const Vec2 corners[4] = {
                    {card.x + inset, card.y + inset},
                    {card.right() - inset, card.y + inset},
                    {card.x + inset, card.bottom() - inset},
                    {card.right() - inset, card.bottom() - inset}};
                for (const auto& p : corners) {
                    drawDiamond(renderer, p, d, d, theme::kGoldPale);
                    if (form >= 3) {
                        drawDiamond(renderer, p, d * 0.42f, d * 0.42f,
                                    withAlpha(theme::kRed, 0.9f));
                    }
                }
            }
            if (form >= 3) {
                // 精英 / 觉醒形态：卡片上沿戴一顶王冠。
                drawCrown(renderer, {center.x, card.y + (form >= 4 ? 2.6f : 2.0f)},
                          form >= 4 ? 11.5f : 9.5f,
                          form >= 4 ? 9.0f : 8.0f, pulse, 0.95f);
            }
            if (form >= 4) {
                // 觉醒形态：扫过卡面的流光。
                const float sweep =
                    std::fmod(time * 0.55f + tower->cell().c * 0.17f +
                                  tower->cell().r * 0.11f,
                              1.6f) /
                    1.6f;
                const float bandX =
                    card.x - 12.0f + (card.w + 26.0f) * sweep;
                renderer.pushClip(card);
                renderer.fillPolygon(
                    {{bandX, card.bottom()},
                     {bandX + 9.0f, card.bottom()},
                     {bandX + 21.0f, card.y},
                     {bandX + 12.0f, card.y}},
                    0x24FFFFFF);
                renderer.popClip();
            }
        }

        // 选中描边
        if (state.selectedCell == tower->cell()) {
            renderer.glowRoundRect(card, 8.0f, 5.0f, theme::kGold, 0.9f);
            renderer.strokeRoundRect(card.expanded(2.0f), 9.0f,
                                     withAlpha(theme::kGoldPale, 0.95f), 2.2f);
        }

        // 攻击反馈：向外扩散的小环
        if (tower->attackAnim() > 0.0f) {
            const float t = 1.0f - tower->attackAnim();
            renderer.strokeCircle(card.center(), 10.0f + t * 18.0f,
                                  withAlpha(tower->color(),
                                            tower->attackAnim() * 0.45f),
                                  1.3f);
        }

        // 底部色带上的等级星：Lv.1~Lv.4 对应 1~4 颗。
        if (merged) {
            const float spacing = 6.2f;
            const float startX = center.x - spacing * (form - 1) * 0.5f;
            const float starY = bandY + bandH * 0.5f;
            for (int i = 0; i < form; ++i) {
                drawStar(renderer, {startX + i * spacing, starY}, 2.7f, 1.1f,
                         4, 0.0f, withAlpha(theme::kGoldPale, 0.95f));
            }
        }

        // 字：等级越高字形略大，Lv.2 起背后托一团学科色柔光。
        const std::wstring glyph = tower->glyph();
        float glyphSize = glyph.size() >= 2 ? 18.0f : 24.0f;
        if (merged && form >= 3) glyphSize += (form >= 4 ? 2.0f : 1.0f);
        if (merged && form >= 2) {
            const float glowR = form >= 4 ? 17.0f : (form == 3 ? 16.0f : 15.0f);
            renderer.fillCircle(center, glowR,
                                withAlpha(color, 0.10f + 0.035f * (form - 2)));
        }
        renderer.text(glyph, {card.x, card.y - 1.0f, card.w, card.h - 3.0f},
                      glyphSize, contrastInk(color), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);

        // 合体塔的微光：Lv.1 右上角光点；Lv.4 三颗环绕星辉。
        if (form == 1) {
            renderer.fillCircle(
                {card.right() - 8.0f, card.y + 8.0f}, 4.5f,
                withAlpha(theme::kGold, 0.20f + 0.16f * pulse));
            renderer.fillCircle(
                {card.right() - 8.0f, card.y + 8.0f}, 2.2f,
                withAlpha(theme::kGoldPale, 0.75f + 0.25f * pulse));
        } else if (form >= 4) {
            for (int i = 0; i < 3; ++i) {
                const float angle = time * (0.9f + 0.25f * i) +
                                    static_cast<float>(i) * 2.0944f;
                const float r = card.w * (0.58f + 0.03f * i);
                const Vec2 p{center.x + std::cos(angle) * r,
                             center.y + std::sin(angle) * r};
                const float twinkle =
                    0.5f + 0.5f * std::sin(time * 5.0f + i * 1.9f);
                drawStar(renderer, p, 2.8f + 1.2f * twinkle, 1.1f, 4, angle,
                         withAlpha(theme::kGoldPale, 0.55f + 0.4f * twinkle));
            }
        }

        // 血条（只有受伤才显示，避免 80 根血条糊满地图）
        if (tower->hp() < tower->maxHp()) {
            const RectF bar{card.x + 4.0f, card.bottom() - 11.5f,
                            card.w - 8.0f, 3.6f};
            renderer.fillRoundRect(bar, 1.8f, 0x66000000);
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
            renderer.glow(card.center(), card.w * 0.5f + 8.0f, theme::kGreen,
                          0.8f);
            renderer.strokeCircle(card.center(), card.w * 0.5f + 3.0f,
                                  withAlpha(theme::kGreen, 0.85f), 1.8f);
            const RectF sh{card.x + 4.0f, card.y + 4.0f, 22.0f, 11.0f};
            renderer.fillRoundRect(sh, 3.0f, 0xE61C2C44);
            renderer.strokeRoundRect(sh, 3.0f, withAlpha(theme::kGreen, 0.6f),
                                     0.8f);
            renderer.text(std::to_wstring(tower->shield()), sh, 7.0f,
                          0xFFA8ECBC, TextAlign::Center, TextVAlign::Middle,
                          theme::kFontMono, true);
        }

        // 瞌睡怪的“困”光环影响：蓝色淡染 + 角标，提示这座塔攻速被拖慢。
        if (monsters.drowsyFactor(card.center()) < 0.999f) {
            renderer.fillRoundRect(card, 8.0f, 0x16305F8A);
            const RectF badge{card.right() - 17.0f, card.y - 4.0f, 16.0f,
                              16.0f};
            renderer.fillCircle({badge.cx(), badge.cy()}, 8.0f, 0xE61C2C44);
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
        const float scale = 1.0f + 0.14f * (p.level - 1);  // 升级放大弹道
        const Vec2 dir = (p.pos - p.prev);
        const float speed = dir.length();

        const Vec2 dirN = speed > 0.01f ? ((p.pos - p.prev) / speed)
                                        : Vec2{1.0f, 0.0f};

        if (p.fromSky) {
            // 真题导弹：流星式坠落 —— 大气光晕 + 多层尾焰 + 烟尘余烬 + 尾翼弹体。
            const float len = 26.0f * scale;
            const float wid = 7.5f * scale;
            const float tailY = p.pos.y - len * 0.5f;
            const float flick = 0.7f + 0.3f * std::sin(time * 32.0f + p.pos.x);
            renderer.fillCircle(p.pos, (16.0f + 3.0f * flick) * scale,
                                withAlpha(color, 0.10f + 0.05f * flick));
            renderer.fillCircle(p.pos, 9.0f * scale, withAlpha(color, 0.22f));
            // 尾焰：外焰橙红 → 中焰亮橙 → 亮芯近白（在上方，导弹向下坠落）
            renderer.fillPolygon(
                {{p.pos.x - 4.2f * scale, tailY},
                 {p.pos.x + 4.2f * scale, tailY},
                 {p.pos.x, tailY - (22.0f + 4.0f * flick) * scale}},
                withAlpha(0xFFFF7A30, 0.85f));
            renderer.fillPolygon(
                {{p.pos.x - 2.6f * scale, tailY},
                 {p.pos.x + 2.6f * scale, tailY},
                 {p.pos.x, tailY - (15.0f + 3.0f * flick) * scale}},
                0xFFFFB050);
            renderer.fillPolygon(
                {{p.pos.x - 1.3f * scale, tailY},
                 {p.pos.x + 1.3f * scale, tailY},
                 {p.pos.x, tailY - (9.0f + 2.0f * flick) * scale}},
                0xFFFFF3D0);
            // 一路掉落的烟尘余烬
            for (int i = 1; i <= 4; ++i) {
                const float f = static_cast<float>(i) / 4.0f;
                const float ember =
                    std::sin(time * 26.0f + i * 2.1f + p.pos.y * 0.06f) * 2.2f *
                    scale;
                renderer.fillCircle(
                    {p.pos.x + ember,
                     tailY - (12.0f + i * 14.0f) * f * scale},
                    (3.4f - f * 2.2f) * scale,
                    withAlpha(0xFFFFB868, 0.42f * (1.0f - f * 0.7f)));
            }
            // 尾翼
            renderer.fillPolygon({{p.pos.x - wid * 0.5f, tailY},
                                  {p.pos.x - wid, tailY + 9.0f * scale},
                                  {p.pos.x - wid * 0.5f, tailY + 9.0f * scale}},
                                 color);
            renderer.fillPolygon({{p.pos.x + wid * 0.5f, tailY},
                                  {p.pos.x + wid, tailY + 9.0f * scale},
                                  {p.pos.x + wid * 0.5f, tailY + 9.0f * scale}},
                                 color);
            // 弹体 + 竖向高光
            renderer.fillRoundRect({p.pos.x - wid * 0.5f, p.pos.y - len * 0.5f,
                                    wid, len},
                                   4.0f * scale, color);
            renderer.fillRoundRect({p.pos.x - wid * 0.16f,
                                    p.pos.y - len * 0.36f, wid * 0.32f,
                                    len * 0.60f},
                                   1.5f * scale, 0x70FFFFFF);
            // 弹头亮芯（朝下）
            renderer.fillCircle({p.pos.x, p.pos.y + len * 0.5f}, wid * 0.62f,
                                color);
            renderer.fillCircle({p.pos.x, p.pos.y + len * 0.5f}, wid * 0.40f,
                                0xFFFFF3D0);
            // 临空冲击环：越接近目标越亮
            const float ap = 0.5f + 0.5f * std::sin(time * 18.0f);
            renderer.strokeCircle(p.pos, (12.0f + 3.0f * ap) * scale,
                                  withAlpha(0xFFFFE0A0, 0.35f + 0.25f * ap),
                                  1.4f);
            continue;
        }

        // 各塔专属拖尾（高数塔在下方 case 内单独绘制彗星尾）。
        if (speed > 0.1f && p.kind != TowerKind::Math) {
            switch (p.kind) {
                case TowerKind::Code:
                case TowerKind::Program: {
                    // 代码弹：青蓝数码尾迹 + 方块残影。
                    const float trailLen =
                        (p.kind == TowerKind::Program ? 26.0f : 20.0f) * scale;
                    renderer.line(p.pos - dirN * trailLen, p.pos,
                                  withAlpha(color, 0.12f), 4.6f * scale);
                    renderer.line(p.pos - dirN * trailLen * 0.6f, p.pos,
                                  withAlpha(color, 0.45f), 1.8f * scale);
                    for (int i = 1; i <= 3; ++i) {
                        const float f = static_cast<float>(i) / 3.0f;
                        const Vec2 sp = p.pos - dirN * trailLen * f;
                        const float s = (2.4f - f * 1.2f) * scale;
                        renderer.fillRect(
                            {sp.x - s * 0.5f, sp.y - s * 0.5f, s, s},
                            withAlpha(color, 0.30f * (1.0f - f * 0.65f)));
                    }
                    break;
                }
                case TowerKind::English: {
                    // 英语弹：粉色丝带尾迹。
                    const float trailLen = 26.0f * scale;
                    renderer.line(p.pos - dirN * trailLen, p.pos,
                                  withAlpha(color, 0.14f), 6.0f * scale);
                    renderer.line(p.pos - dirN * trailLen * 0.65f, p.pos,
                                  withAlpha(color, 0.42f), 2.6f * scale);
                    renderer.line(p.pos - dirN * trailLen * 0.35f, p.pos,
                                  withAlpha(0xFFFFD9EA, 0.7f), 1.2f * scale);
                    break;
                }
                case TowerKind::Translation: {
                    // 翻译弹：玫瑰紫柔光带。
                    const float trailLen = 24.0f * scale;
                    renderer.line(p.pos - dirN * trailLen, p.pos,
                                  withAlpha(color, 0.16f), 7.0f * scale);
                    renderer.line(p.pos - dirN * trailLen * 0.55f, p.pos,
                                  withAlpha(color, 0.38f), 3.0f * scale);
                    break;
                }
                case TowerKind::Question: {
                    // 试卷弹：暖金纸带。
                    const float trailLen = 22.0f * scale;
                    renderer.line(p.pos - dirN * trailLen, p.pos,
                                  withAlpha(color, 0.16f), 6.0f * scale);
                    renderer.line(p.pos - dirN * trailLen * 0.5f, p.pos,
                                  withAlpha(theme::kGoldPale, 0.45f), 2.0f * scale);
                    break;
                }
                default: {
                    renderer.line(p.prev, p.pos, withAlpha(color, 0.30f), 3.0f);
                    renderer.line(p.prev, p.pos, withAlpha(color, 0.75f), 1.2f);
                    break;
                }
            }
        }

        switch (p.kind) {
            case TowerKind::Question: {
                // 飞行的试卷：暖金光晕 + 试卷堆 + 两颗闪烁纸屑星。
                renderer.glow(p.pos, 20.0f * scale, color, 0.55f);
                drawPaperStack(renderer, p.pos, color, false, time);
                const float tw = 0.5f + 0.5f * std::sin(time * 16.0f + p.pos.x);
                renderer.fillCircle({p.pos.x - 10.0f * scale, p.pos.y - 8.0f * scale},
                                    1.6f, withAlpha(0xFFFBE7B8, 0.4f + 0.4f * tw));
                renderer.fillCircle({p.pos.x + 11.0f * scale, p.pos.y + 6.0f * scale},
                                    1.2f,
                                    withAlpha(0xFFFBE7B8, 0.3f + 0.4f * (1.0f - tw)));
                break;
            }
            case TowerKind::RealQuestion:
                break;  // 已由 fromSky 导弹处理
            case TowerKind::Code: {
                // 代码弹：青色光点 + 发光尖括号。
                renderer.fillCircle(p.pos, 6.5f * scale, withAlpha(color, 0.16f));
                renderer.fillCircle(p.pos, 3.4f * scale, color);
                renderer.fillCircle(p.pos, 2.0f * scale, 0xFFE6FFFC);
                const std::uint32_t ink = mixColor(color, 0xFFFFFFFF, 0.45f);
                renderer.line({p.pos.x - 6.5f * scale, p.pos.y - 2.6f},
                              {p.pos.x - 2.0f, p.pos.y}, ink, 1.5f);
                renderer.line({p.pos.x - 2.0f, p.pos.y},
                              {p.pos.x - 6.5f * scale, p.pos.y + 2.6f}, ink, 1.5f);
                renderer.line({p.pos.x + 1.2f, p.pos.y - 2.6f},
                              {p.pos.x + 5.7f * scale, p.pos.y}, ink, 1.5f);
                renderer.line({p.pos.x + 5.7f * scale, p.pos.y},
                              {p.pos.x + 1.2f, p.pos.y + 2.6f}, ink, 1.5f);
                break;
            }
            case TowerKind::Program: {
                // 程序弹：高速青色光丸 + 白炽核心 + 十字小星芒。
                const float tw =
                    0.5f + 0.5f * std::sin(time * 24.0f + p.pos.x * 0.1f);
                renderer.fillCircle(p.pos, (7.0f + 1.0f * tw) * scale,
                                    withAlpha(color, 0.14f));
                renderer.fillCircle(p.pos, 3.6f * scale, color);
                renderer.fillCircle(p.pos, 2.2f * scale, 0xFFEAFFFD);
                renderer.line({p.pos.x - 5.4f * scale, p.pos.y},
                              {p.pos.x + 5.4f * scale, p.pos.y},
                              withAlpha(0xFFE0FFFB, 0.55f), 1.0f);
                renderer.line({p.pos.x, p.pos.y - 5.4f * scale},
                              {p.pos.x, p.pos.y + 5.4f * scale},
                              withAlpha(0xFFE0FFFB, 0.55f), 1.0f);
                break;
            }
            case TowerKind::Translation: {
                // 翻译卡：柔光 + 两张渐隐残影 + 暖白字卡。
                renderer.glow(p.pos, 18.0f * scale, color, 0.5f);
                for (int i = 2; i >= 1; --i) {
                    const Vec2 ghost = p.pos - dirN * (i * 7.0f * scale);
                    const RectF gcard{ghost.x - 9.0f * scale,
                                      ghost.y - 6.0f * scale, 18.0f * scale,
                                      12.0f * scale};
                    renderer.fillRoundRect(gcard, 3.0f,
                                           withAlpha(color, 0.16f / i));
                }
                const RectF card{p.pos.x - 9.5f * scale, p.pos.y - 6.6f * scale,
                                 19.0f * scale, 13.2f * scale};
                renderer.fillRoundRect(card, 3.2f, 0xFFFFF8E5);
                renderer.strokeRoundRect(card, 3.2f, color, 1.3f);
                renderer.text(L"A译", card, 7.0f, color, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSans, true);
                break;
            }
            case TowerKind::Math: {
                // 高数塔弹道：金色彗星 —— 长拖尾 + 残影光点 + 呼吸光晕 + 四向星芒 + ∑ 亮芯。
                const Vec2 dir = speed > 0.01f ? ((p.pos - p.prev) / speed)
                                               : Vec2{1.0f, 0.0f};
                const float trailLen = 40.0f * scale;
                const Vec2 tail = p.pos - dir * trailLen;

                // 拖尾：由宽到窄三层，外层柔光、内层亮金。
                renderer.line(tail, p.pos, withAlpha(color, 0.10f), 10.0f * scale);
                renderer.line(p.pos - dir * trailLen * 0.72f, p.pos,
                              withAlpha(color, 0.26f), 5.2f * scale);
                renderer.line(p.pos - dir * trailLen * 0.42f, p.pos,
                              withAlpha(theme::kGoldPale, 0.62f),
                              2.0f * scale);

                // 拖尾上散落的金色残影光点。
                for (int i = 0; i < 4; ++i) {
                    const float f = static_cast<float>(i + 1) / 4.0f;
                    const float wobble = std::sin(time * 18.0f + i * 1.7f +
                                                  p.pos.x * 0.05f) *
                                         1.6f * scale;
                    const Vec2 sp = p.pos - dir * (trailLen * f) +
                                    Vec2{-dir.y, dir.x} * wobble;
                    renderer.fillCircle(sp, (3.2f - f * 1.9f) * scale,
                                        withAlpha(color, 0.34f * (1.0f - f * 0.75f)));
                }

                // 呼吸光晕。
                const float pulse =
                    0.5f + 0.5f * std::sin(time * 14.0f + p.pos.x * 0.07f);
                renderer.fillCircle(p.pos, (10.5f + 1.5f * pulse) * scale,
                                    withAlpha(color, 0.12f + 0.05f * pulse));
                renderer.fillCircle(p.pos, 6.2f * scale, withAlpha(color, 0.30f));

                // 四向星芒（随呼吸伸缩，略旋转）。
                const float rot = time * 2.2f;
                const float rOut = (8.0f + 1.4f * pulse) * scale;
                const float rIn = 2.6f * scale;
                for (int i = 0; i < 4; ++i) {
                    const float a = rot + static_cast<float>(i) * 1.5707963f;
                    const Vec2 d{std::cos(a), std::sin(a)};
                    renderer.line(p.pos + d * rIn, p.pos + d * rOut,
                                  withAlpha(theme::kGoldPale, 0.85f),
                                  i % 2 == 0 ? 1.4f : 1.0f);
                }

                // 亮芯 + ∑ 字符（深色字压亮金芯，远看也清晰）。
                renderer.fillCircle(p.pos, 4.8f * scale, color);
                renderer.fillCircle(p.pos, 3.4f * scale, 0xFFFBE7B8);
                renderer.text(L"∑",
                              {p.pos.x - 8.0f, p.pos.y - 8.0f, 16.0f, 16.0f},
                              8.5f * scale, 0xFF3A2608, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSerif, true);
                break;
            }
            case TowerKind::English: {
                // 英语弹：玫瑰粉呼吸光晕 + 白芯 + 深色 "A" 字。
                const float pulse =
                    0.5f + 0.5f * std::sin(time * 12.0f + p.pos.x * 0.08f);
                renderer.fillCircle(p.pos, (8.5f + 1.5f * pulse) * scale,
                                    withAlpha(color, 0.14f));
                renderer.fillCircle(p.pos, 5.0f * scale, withAlpha(color, 0.35f));
                renderer.fillCircle(p.pos, 3.2f * scale, color);
                renderer.fillCircle(p.pos, 2.2f * scale, 0xFFFFEAF3);
                renderer.text(L"A", {p.pos.x - 7.0f, p.pos.y - 8.0f, 14.0f,
                                     16.0f},
                              8.5f, 0xFF7A2148, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSans, true);
                break;
            }
            default:
                renderer.fillCircle(p.pos, 3.2f * scale, color);
                renderer.fillCircle(p.pos, 1.2f * scale, 0xFFFFF8E5);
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
                           valid ? 0xE61C2C44 : 0xE641221F);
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
                                       5.0f, 0xF2172740);
                renderer.text(L"放此可合体",
                              {center.x - 24.0f, center.y - 38.0f, 48.0f,
                               17.0f},
                              8.0f, theme::kGoldPale, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSans, true);
            }
        }
    }
}

} // namespace cwd
