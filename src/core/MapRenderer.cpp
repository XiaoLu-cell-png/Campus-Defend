// =============================================================================
//  MapRenderer.cpp  ·  地图美术实现
// =============================================================================
#include "MapRenderer.h"

#include "../core/Theme.h"

#include <cmath>
#include <string>
#include <vector>

namespace cwd {
namespace {

constexpr float kMapRight = config::kMapX + config::kMapW;
constexpr float kMapBottom = config::kMapY + config::kMapH;

std::wstring twoDigits(int value) {
    return value < 10 ? L"0" + std::to_wstring(value) : std::to_wstring(value);
}

Vec2 offsetPoint(const Vec2& p, float dx, float dy) {
    return {p.x + dx, p.y + dy};
}

// 波次 → 时段：每 10 波（一天）循环一轮，从清晨一路考到通宵。
struct AmbientTone {
    const wchar_t* label;
    std::uint32_t color;  // ARGB，alpha 即色调叠加强度
};

AmbientTone ambientForWave(int wave) {
    const int phase = ((wave - 1) % 10 + 10) % 10;  // 0..9 当天时段
    switch (phase) {
        case 0: return {L"清晨", 0x16FFD9A0};
        case 1: return {L"上午", 0x08FFFFFF};
        case 2: return {L"正午", 0x00FFFFFF};
        case 3: return {L"午后", 0x14FFBE62};
        case 4: return {L"黄昏", 0x28FF8A3E};
        case 5: return {L"傍晚", 0x2E5A4A8E};
        case 6: return {L"深夜", 0x4610183C};
        case 7: return {L"通宵", 0x540A0E24};
        case 8: return {L"凌晨", 0x4E141A2C};
        case 9: return {L"黎明", 0x2A303C50};
        default: return {L"", 0x00FFFFFF};
    }
}

} // namespace

void MapRenderer::draw(Renderer& renderer, const Map& map, float time,
                       const MapPreview* preview, int waveNo,
                       int usedRouteMask, bool inPrep) {
    const RectF mapRect{config::kMapX, config::kMapY, config::kMapW,
                        config::kMapH};

    // 外阴影 + 纸张底
    renderer.shadow(mapRect, 6.0f, 14.0f, theme::kShadow, 6.0f);
    renderer.fillRoundRect(mapRect, 6.0f, theme::kPaper);

    renderer.pushClip(mapRect);

    // 地图是静态的：纸张、网格、道路、装饰只画一次，之后每帧只贴一张图。
    // 这是把帧率从 20 拉到 60+ 的关键优化（GDI+ 的逐图元绘制在 1440p 很贵）。
    if (!cacheReady_ || !cache_.ok()) {
        cache_.beginFrame(theme::kPaperWarm);
        drawPaper(cache_, map, time);
        drawGrid(cache_, map);
        drawCampusDecor(cache_, map, time);
        drawCornerMarks(cache_, map);
        drawRoad(cache_, map, time);
        drawTerrain(cache_, map);
        drawEntry(cache_, map, time);
        drawAnswerSheet(cache_, map, time);
        cacheReady_ = true;
    }
    renderer.drawFrom(cache_, RectF{0.0f, 0.0f,
                                    static_cast<float>(theme::kCanvasW),
                                    static_cast<float>(theme::kCanvasH)});

    // 波次昼夜色调：叠加在地图背景上（塔和怪保持清晰）。
    drawAmbient(renderer, map, waveNo);

    // 准备阶段：高亮本波会走的路，封路画红叉。
    if (inPrep) {
        drawRouteHighlight(renderer, map, usedRouteMask, time);
    }

    if (preview && preview->active) {
        drawPreview(renderer, map, *preview, time);
    }
    renderer.popClip();

    // 双重画框，模仿试卷的装订边
    renderer.strokeRoundRect(mapRect, 6.0f, theme::kLineStrong, 1.4f);
    renderer.strokeRoundRect(mapRect.inset(4.0f), 4.0f,
                             withAlpha(theme::kGold, 0.34f), 1.0f);

    // 行列坐标：像考场座位表一样标在画框外
    for (int c = 0; c < config::kCols; ++c) {
        const float x = config::kMapX + (static_cast<float>(c) + 0.5f) *
                                            config::kCell;
        renderer.text(twoDigits(c + 1), RectF(x - 14.0f, config::kMapY - 20.0f,
                                              28.0f, 16.0f),
                      9.0f, withAlpha(theme::kInkFaint, 0.85f),
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSans);
    }
    for (int r = 0; r < config::kRows; ++r) {
        const wchar_t letter = static_cast<wchar_t>(L'A' + r);
        const std::wstring label(1, letter);
        const float y = config::kMapY + (static_cast<float>(r) + 0.5f) *
                                            config::kCell;
        renderer.text(label, RectF(config::kMapX - 22.0f, y - 8.0f, 16.0f,
                                   16.0f),
                      9.0f, withAlpha(theme::kInkFaint, 0.85f),
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSans);
    }
}

void MapRenderer::drawPaper(Renderer& renderer, const Map& map, float time) {
    (void)map;
    (void)time;
    const RectF mapRect{config::kMapX, config::kMapY, config::kMapW,
                        config::kMapH};
    renderer.fillRect(mapRect, theme::kPaperWarm);

    // 极浅的纸纤维：确定性随机点，不会每帧闪烁
    for (int i = 0; i < 210; ++i) {
        const float x = config::kMapX + Renderer::noise01(i, 7, 3) * config::kMapW;
        const float y = config::kMapY + Renderer::noise01(i, 13, 9) * config::kMapH;
        const float r = 0.6f + Renderer::noise01(i, 17, 5) * 1.1f;
        renderer.fillCircle({x, y}, r, 0x0E8A744E);
    }

    // 地图内左上角的考场标签
    const RectF tag{config::kMapX + 10.0f, config::kMapY + 9.0f, 118.0f, 24.0f};
    renderer.fillRoundRect(tag, 6.0f, 0xE63A424C);
    renderer.strokeRoundRect(tag, 6.0f, withAlpha(theme::kLineStrong, 0.75f),
                             1.0f);
    renderer.fillCircle({tag.x + 12.0f, tag.y + 12.0f}, 3.0f, theme::kRed);
    renderer.text(L"校园 · 期末考场", RectF(tag.x + 22.0f, tag.y, 90.0f,
                                         tag.h),
                  10.0f, theme::kInkSoft, TextAlign::Left,
                  TextVAlign::Middle, theme::kFontSans);
}

void MapRenderer::drawGrid(Renderer& renderer, const Map& map) {
    const std::uint32_t major = withAlpha(theme::kLineStrong, 0.92f);
    const std::uint32_t minor = withAlpha(theme::kLineStrong, 0.60f);

    // 棋盘式浅色底：远看能读出格子，近看仍然是纸张而不是表格。
    for (int r = 0; r < map.rows(); ++r) {
        for (int c = 0; c < map.cols(); ++c) {
            if (((r + c) & 1) == 0) continue;
            renderer.fillRect(map.cellRect({r, c}),
                              withAlpha(theme::kGold, 0.035f));
        }
    }

    for (int c = 0; c <= config::kCols; ++c) {
        const float x = config::kMapX + static_cast<float>(c) * config::kCell;
        const bool isMajor = (c % 4 == 0);
        renderer.line({x, config::kMapY}, {x, kMapBottom},
                      isMajor ? major : minor, isMajor ? 1.25f : 0.95f);
    }
    for (int r = 0; r <= config::kRows; ++r) {
        const float y = config::kMapY + static_cast<float>(r) * config::kCell;
        const bool isMajor = (r % 3 == 0);
        renderer.line({config::kMapX, y}, {kMapRight, y},
                      isMajor ? major : minor, isMajor ? 1.25f : 0.95f);
    }
}

void MapRenderer::drawCornerMarks(Renderer& renderer, const Map& map) {
    for (int r = 0; r < config::kRows; ++r) {
        for (int c = 0; c < config::kCols; ++c) {
            const Cell cell{r, c};
            if (!map.canBuild(cell)) continue;
            const int d = map.distanceToRoad(cell);
            if (d > 2) continue;

            const Vec2 p = map.cellCenter(cell);
            const float alpha = d == 0 ? 0.34f : (d == 1 ? 0.25f : 0.15f);
            const float arm = d == 0 ? 4.0f : 3.0f;
            const std::uint32_t color = withAlpha(theme::kGoldDeep, alpha);
            renderer.line({p.x - arm, p.y}, {p.x + arm, p.y}, color, 1.0f);
            renderer.line({p.x, p.y - arm}, {p.x, p.y + arm}, color, 1.0f);
        }
    }
}

void MapRenderer::drawCampusDecor(Renderer& renderer, const Map& map,
                                  float time) {
    // 右上角挂钟：把“考试周”的时间压力画进地图里。
    {
        const RectF cell = map.cellRect({1, 13});
        const Vec2 center{cell.cx(), cell.cy()};
        renderer.fillCircle(center, 17.0f, withAlpha(theme::kChalk, 0.55f));
        renderer.strokeCircle(center, 17.0f,
                              withAlpha(theme::kLineStrong, 0.55f), 1.0f);
        for (int i = 0; i < 12; ++i) {
            const float a = static_cast<float>(i) * 0.5235988f;
            const Vec2 from{center.x + std::cos(a) * 13.0f,
                            center.y + std::sin(a) * 13.0f};
            const Vec2 to{center.x + std::cos(a) * 15.0f,
                          center.y + std::sin(a) * 15.0f};
            renderer.line(from, to, withAlpha(theme::kInkFaint, 0.32f), 0.8f);
        }
        const float hour = 3.0f + 40.0f / 60.0f;
        const float minute = 40.0f;
        const Vec2 hEnd{center.x + std::cos(hour * 0.5235988f) * 9.0f,
                        center.y + std::sin(hour * 0.5235988f) * 9.0f};
        const Vec2 mEnd{center.x + std::cos(minute * 0.1047198f) * 12.0f,
                        center.y + std::sin(minute * 0.1047198f) * 12.0f};
        renderer.line(center, hEnd, withAlpha(theme::kPaperDeep, 0.75f), 1.6f);
        renderer.line(center, mEnd, withAlpha(theme::kPaperDeep, 0.6f), 1.0f);
        renderer.fillCircle(center, 1.6f, withAlpha(theme::kPaperDeep, 0.8f));
    }

    // 公告栏：三张歪斜的便签纸。
    {
        const RectF cell = map.cellRect({1, 15});
        const RectF board{cell.x + 4.0f, cell.y + 3.0f, cell.w - 8.0f,
                          cell.h - 7.0f};
        renderer.fillRoundRect(board, 4.0f, withAlpha(theme::kChalk, 0.72f));
        renderer.strokeRoundRect(board, 4.0f,
                                 withAlpha(theme::kLineStrong, 0.45f), 0.9f);
        for (int i = 0; i < 3; ++i) {
            const float x = board.x + 4.0f + static_cast<float>(i) * 9.0f;
            const RectF note{x, board.y + 4.0f + (i % 2) * 2.0f, 8.0f, 11.0f};
            renderer.fillRoundRect(note, 1.0f,
                                   withAlpha(i == 1 ? theme::kGoldWash
                                                    : theme::kPaperDeep,
                                             0.85f));
            renderer.line({note.x + 1.0f, note.y + 3.0f},
                          {note.right() - 1.0f, note.y + 3.0f},
                          withAlpha(theme::kInkFaint, 0.3f), 0.6f);
            renderer.line({note.x + 1.0f, note.y + 6.0f},
                          {note.right() - 1.0f, note.y + 6.0f},
                          withAlpha(theme::kInkFaint, 0.25f), 0.6f);
        }
    }

    // 左下角一摞复习资料 + 一盆绿植，给大片草地一点生活气。
    {
        const RectF cell = map.cellRect({8, 2});
        const float sway = std::sin(time * 1.2f) * 0.8f;
        const float baseX = cell.x + 8.0f;
        const float baseY = cell.bottom() - 10.0f;
        for (int i = 0; i < 3; ++i) {
            const RectF book{baseX + static_cast<float>(i) * 1.5f,
                             baseY - static_cast<float>(i) * 4.0f,
                             22.0f - static_cast<float>(i) * 2.0f, 4.0f};
            renderer.fillRoundRect(book, 1.0f,
                                   withAlpha(i == 1 ? theme::kGoldPale
                                                    : theme::kChalk,
                                             0.72f));
            renderer.strokeRoundRect(book, 1.0f,
                                     withAlpha(theme::kLineStrong, 0.32f),
                                     0.6f);
        }
        const RectF pot{cell.x + 1.0f, cell.y + 9.0f, 12.0f, 14.0f};
        renderer.fillRoundRect(pot, 3.0f, withAlpha(theme::kChalk, 0.5f));
        renderer.line({pot.cx(), pot.y},
                      {pot.cx() + sway, pot.y - 9.0f},
                      withAlpha(theme::kGreen, 0.45f), 1.2f);
        renderer.fillCircle({pot.cx() + sway, pot.y - 10.0f}, 3.0f,
                            withAlpha(theme::kGreen, 0.38f));
        renderer.fillCircle({pot.cx() - 4.0f + sway, pot.y - 7.0f}, 2.4f,
                            withAlpha(theme::kGreen, 0.32f));
    }

    // 篮球场：右上方草地的一块小球场，呼应“体测”学科。
    {
        const RectF a = map.cellRect({1, 5});
        const RectF b = map.cellRect({1, 6});
        const RectF court{a.x - 2.0f, a.y + 8.0f, (b.right() - a.x) + 2.0f,
                          a.h - 16.0f};
        renderer.fillRoundRect(court, 6.0f, withAlpha(theme::kChalk, 0.18f));
        renderer.strokeRoundRect(court, 6.0f,
                                 withAlpha(theme::kLineStrong, 0.55f), 1.0f);
        renderer.line({court.cx(), court.y + 2.0f},
                      {court.cx(), court.bottom() - 2.0f},
                      withAlpha(theme::kInkFaint, 0.4f), 0.8f);
        renderer.strokeCircle({court.cx(), court.cy()}, 6.0f,
                              withAlpha(theme::kInkFaint, 0.4f), 0.8f);
        renderer.strokeCircle({court.x + 7.0f, court.cy()}, 4.0f,
                              withAlpha(theme::kRed, 0.6f), 1.0f);
        renderer.strokeCircle({court.right() - 7.0f, court.cy()}, 4.0f,
                              withAlpha(theme::kRed, 0.6f), 1.0f);
    }

    // 校门：右上角一座小拱门，点题“校园”。
    {
        const RectF cell = map.cellRect({0, 14});
        const float cx = cell.cx();
        const float top = cell.y + 6.0f;
        renderer.line({cx - 14.0f, top}, {cx - 14.0f, top + 20.0f},
                      withAlpha(theme::kInkSoft, 0.7f), 2.0f);
        renderer.line({cx + 14.0f, top}, {cx + 14.0f, top + 20.0f},
                      withAlpha(theme::kInkSoft, 0.7f), 2.0f);
        renderer.arc({cx, top}, 14.0f, 180.0f, 180.0f,
                     withAlpha(theme::kInkSoft, 0.7f), 2.0f);
        renderer.text(L"校门", {cx - 20.0f, top + 22.0f, 40.0f, 14.0f}, 8.0f,
                      theme::kInkFaint, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, false);
    }
}

void MapRenderer::drawRoad(Renderer& renderer, const Map& map, float time) {
    for (int route = 0; route < map.routeCount(); ++route) {
        const auto& pts = map.pathPoints(route);
        if (pts.size() < 2) continue;

        // 路面阴影
        std::vector<Vec2> shadowPts;
        shadowPts.reserve(pts.size());
        for (const auto& p : pts) shadowPts.push_back(offsetPoint(p, 0.0f, 3.0f));
        renderer.polyline(shadowPts, 0x1C7E5E33, 54.0f, false, false);

        // 道路本体：外描边 + 内填充
        renderer.polyline(pts, theme::kRoadEdge, 52.0f, false, false);
        renderer.polyline(pts, theme::kRoad, 44.0f, false, false);
        renderer.polyline(pts, withAlpha(theme::kRoadLight, 0.75f), 2.0f, false,
                          false);

        // 中央虚线：暗示怪物行进方向
        renderer.polyline(pts, withAlpha(theme::kGoldDeep, 0.42f), 1.4f, false,
                          true);

        // 沿路的小箭头
        const float total = map.pathLength(route);
        for (float d = 70.0f; d < total - 30.0f; d += 126.0f) {
            const Vec2 p = map.pointAtDistance(route, d);
            const Vec2 h = map.headingAtDistance(route, d);
            const Vec2 n{-h.y, h.x};
            const float bob = std::sin(time * 2.2f + d * 0.02f) * 0.8f;
            const Vec2 tip = p + h * (7.0f + bob);
            const Vec2 base = p - h * 2.0f;
            const Vec2 a = base + n * 4.0f;
            const Vec2 b = base - n * 4.0f;
            renderer.fillPolygon({tip, a, b},
                                 withAlpha(theme::kGoldDeep, 0.58f));
        }

        // 路线中段的小标签，避免整张图只有网格（只在主路标一次）。
        if (route == 0) {
            const Vec2 labelPos = map.pointAtDistance(0, total * 0.49f);
            renderer.pushClip(RectF(labelPos.x - 30.0f, labelPos.y - 34.0f,
                                    60.0f, 18.0f));
            renderer.text(L"考试路线", RectF(labelPos.x - 30.0f,
                                          labelPos.y - 38.0f, 60.0f, 18.0f),
                          9.0f, withAlpha(theme::kInkSoft, 0.62f),
                          TextAlign::Center, TextVAlign::Middle,
                          theme::kFontSans);
            renderer.popClip();
        }
    }
}

void MapRenderer::drawTerrain(Renderer& renderer, const Map& map) {
    for (int r = 0; r < map.rows(); ++r) {
        for (int c = 0; c < map.cols(); ++c) {
            const Cell cell{r, c};
            const TileType t = map.tile(cell);
            if (t == TileType::SlowRoad) {
                const RectF cr = map.cellRect(cell).inset(7.0f);
                renderer.fillRoundRect(cr, 6.0f, withAlpha(theme::kBlue, 0.30f));
                renderer.strokeRoundRect(cr, 6.0f,
                                         withAlpha(theme::kBlue, 0.75f), 1.2f);
                renderer.text(L"缓", cr, 13.0f, theme::kBlue, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSerif, true);
            } else if (t == TileType::SpeedRoad) {
                const RectF cr = map.cellRect(cell).inset(7.0f);
                renderer.fillRoundRect(cr, 6.0f, withAlpha(0xFFD08040, 0.30f));
                renderer.strokeRoundRect(cr, 6.0f,
                                         withAlpha(0xFFC06830, 0.75f), 1.2f);
                renderer.text(L"急", cr, 13.0f, 0xFFB0531F, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSerif, true);
            } else if (t == TileType::Obstacle) {
                const RectF cr = map.cellRect(cell).inset(9.0f);
                renderer.fillRoundRect(cr, 7.0f, 0xFF8B6B4A);
                renderer.strokeRoundRect(cr, 7.0f, withAlpha(0xFF4E3A22, 0.7f),
                                         1.2f);
                renderer.text(L"讲", {cr.x, cr.y - 1.0f, cr.w, cr.h}, 13.0f,
                              0xFFFFF6E0, TextAlign::Center,
                              TextVAlign::Middle, theme::kFontSerif, true);
            } else if (t == TileType::Stage) {
                // 舞台 buff 格：放塔在此 +35% 伤害，金色高亮。
                const RectF cr = map.cellRect(cell).inset(5.0f);
                renderer.fillRoundRect(cr, 7.0f, withAlpha(theme::kGold, 0.22f));
                renderer.strokeRoundRect(cr, 7.0f,
                                         withAlpha(theme::kGoldDeep, 0.9f), 1.5f);
                renderer.text(L"舞台", cr, 11.0f, theme::kGoldDeep,
                              TextAlign::Center, TextVAlign::Middle,
                              theme::kFontSerif, true);
            }
        }
    }
}

void MapRenderer::drawAmbient(Renderer& renderer, const Map& map, int waveNo) {
    const AmbientTone tone = ambientForWave(waveNo);
    if ((tone.color >> 24) == 0) return;  // 正午无色调

    const RectF mapRect{config::kMapX, config::kMapY, config::kMapW,
                        config::kMapH};
    renderer.fillRect(mapRect, tone.color);

    // 右上角时段标签
    const RectF chip{mapRect.right() - 108.0f, mapRect.y + 10.0f, 96.0f, 24.0f};
    renderer.fillRoundRect(chip, 12.0f, 0xD6181A20);
    renderer.strokeRoundRect(chip, 12.0f, withAlpha(theme::kGold, 0.45f), 1.0f);
    renderer.text(tone.label, chip, 10.0f, 0xFFF5E9C8, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSans, true);
}

void MapRenderer::drawRouteHighlight(Renderer& renderer, const Map& map,
                                     int usedRouteMask, float time) {
    const float pulse = 0.5f + 0.5f * std::sin(time * 3.2f);
    for (int route = 0; route < map.routeCount(); ++route) {
        const bool used = ((usedRouteMask >> route) & 1) != 0;
        const auto& pts = map.pathPoints(route);
        if (pts.size() < 2) continue;

        const Vec2 entry = map.cellCenter(map.waypoints(route).front());
        if (used) {
            // 启用路线：金色高亮覆盖 + 入口呼吸圈。
            renderer.polyline(pts, withAlpha(theme::kGold, 0.16f + 0.10f * pulse),
                              44.0f, false, false);
            renderer.strokeCircle(entry, 20.0f + pulse * 5.0f,
                                  withAlpha(theme::kGold, 0.85f), 2.0f);
        } else {
            // 封路：入口画红叉。
            const float s = 11.0f;
            renderer.line({entry.x - s, entry.y - s}, {entry.x + s, entry.y + s},
                          withAlpha(theme::kRed, 0.9f), 4.0f);
            renderer.line({entry.x - s, entry.y + s}, {entry.x + s, entry.y - s},
                          withAlpha(theme::kRed, 0.9f), 4.0f);
        }
    }
}

void MapRenderer::drawEntry(Renderer& renderer, const Map& map, float time) {
    for (int route = 0; route < map.routeCount(); ++route) {
        const Cell start = map.waypoints(route).empty()
                               ? Cell{0, 2}
                               : map.waypoints(route).front();
        const Vec2 p = map.cellCenter(start);
        const float pulse = 0.72f + 0.18f * std::sin(time * 3.0f);
        const std::uint32_t flagColor = route == 0 ? theme::kRed : theme::kBlue;
        const std::uint32_t flagDeep = route == 0 ? theme::kRedDeep : theme::kBlue;
        const std::uint32_t flagWash = route == 0 ? theme::kRedWash : theme::kBlueWash;

        // 两条路都从上方入口进入，各自画一面小旗。
        const float postX = p.x - 25.0f;
        renderer.line({postX, config::kMapY + 12.0f},
                      {postX, config::kMapY + 54.0f},
                      withAlpha(flagColor, 0.8f), 1.6f);
        const Vec2 flagA{postX + 1.0f, config::kMapY + 14.0f};
        const Vec2 flagB{postX + 34.0f, config::kMapY + 21.0f};
        const Vec2 flagC{postX + 1.0f, config::kMapY + 30.0f};
        renderer.fillPolygon({flagA, flagB, flagC}, withAlpha(flagWash, 0.95f));
        renderer.polyline({flagA, flagB, flagC}, withAlpha(flagColor, 0.75f),
                          0.9f);
        renderer.text(route == 0 ? L"入口" : L"侧门",
                      RectF(postX + 4.0f, config::kMapY + 15.0f, 26.0f, 14.0f),
                      8.5f, flagDeep, TextAlign::Left, TextVAlign::Middle,
                      theme::kFontSans, true);

        // 入口地面的呼吸圈
        renderer.strokeCircle(p, 21.0f, withAlpha(flagColor, 0.35f * pulse),
                              1.2f);
        renderer.fillCircle(p, 3.0f, withAlpha(flagColor, 0.45f * pulse));
    }
}

void MapRenderer::drawAnswerSheet(Renderer& renderer, const Map& map,
                                  float time) {
    for (int route = 0; route < map.endCount(); ++route) {
        const Cell end = map.endCell(route);
        const Vec2 p = map.cellCenter(end);
        const float bob = std::sin(time * 1.8f + route * 1.3f) * 0.8f;

        const RectF paper(p.x - 34.0f, p.y - 29.0f + bob, 72.0f, 62.0f);
        renderer.shadow(paper, 3.0f, 7.0f, 0x26000000, 3.0f);
        renderer.fillRoundRect(paper, 3.0f, 0xFFFFFDF6);
        renderer.strokeRoundRect(paper, 3.0f, theme::kLineStrong, 1.0f);

        // 试卷折角
        const Vec2 corner{paper.right() - 12.0f, paper.y + 1.0f};
        renderer.fillPolygon({corner, {paper.right() - 1.0f, paper.y + 1.0f},
                              {paper.right() - 1.0f, paper.y + 12.0f}},
                             theme::kPaperDeep);

        // 试卷抬头与横线
        renderer.text(L"期末答卷", RectF(paper.x + 5.0f, paper.y + 4.0f,
                                      paper.w - 12.0f, 14.0f),
                      8.5f, theme::kRedDeep, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);
        for (int i = 0; i < 3; ++i) {
            renderer.line({paper.x + 9.0f, paper.y + 24.0f + i * 8.0f},
                          {paper.right() - 9.0f, paper.y + 24.0f + i * 8.0f},
                          withAlpha(theme::kLine, 0.9f), 0.8f);
        }

        // 红色对勾
        renderer.strokeCircle({paper.x + 17.0f, paper.bottom() - 14.0f}, 7.0f,
                              withAlpha(theme::kRed, 0.85f), 1.0f);
        renderer.text(L"√", RectF(paper.x + 10.0f, paper.bottom() - 22.0f, 15.0f,
                                 15.0f),
                      10.0f, theme::kRedDeep, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, true);

        // 朱砂印章
        const RectF seal(paper.right() - 27.0f, paper.bottom() - 25.0f, 18.0f,
                         18.0f);
        renderer.fillRoundRect(seal, 2.0f, withAlpha(theme::kRed, 0.10f));
        renderer.strokeRoundRect(seal, 2.0f, withAlpha(theme::kRed, 0.88f), 1.2f);
        renderer.text(L"守", RectF(seal.x, seal.y + 1.0f, seal.w, seal.h),
                      10.0f, theme::kRedDeep, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);
    }
}

void MapRenderer::drawPreview(Renderer& renderer, const Map& map,
                              const MapPreview& preview, float time) {
    if (!map.inBounds(preview.cell)) return;
    const Vec2 center = map.cellCenter(preview.cell);
    const std::uint32_t accent = preview.valid ? preview.color : theme::kRed;
    const float pulse = 0.86f + 0.12f * std::sin(time * 4.0f);

    if (preview.rangePx > 0.0f) {
        renderer.fillCircle(center, preview.rangePx,
                            withAlpha(accent, 0.055f));
        renderer.strokeCircle(center, preview.rangePx,
                              withAlpha(accent, 0.34f * pulse), 1.3f);
    }

    const RectF cellRect = map.cellRect(preview.cell).inset(4.0f);
    renderer.fillRoundRect(cellRect, 7.0f, withAlpha(accent, 0.137f));
    renderer.dashedRoundRect(cellRect, 7.0f, withAlpha(accent, 0.86f), 1.4f,
                             5.0f);

    // 四角括号
    const float arm = 7.0f;
    const float x = cellRect.x;
    const float y = cellRect.y;
    const float w = cellRect.w;
    const float h = cellRect.h;
    const std::uint32_t c = withAlpha(accent, 0.95f);
    renderer.line({x, y + arm}, {x, y}, c, 2.0f);
    renderer.line({x, y}, {x + arm, y}, c, 2.0f);
    renderer.line({x + w - arm, y}, {x + w, y}, c, 2.0f);
    renderer.line({x + w, y}, {x + w, y + arm}, c, 2.0f);
    renderer.line({x, y + h - arm}, {x, y + h}, c, 2.0f);
    renderer.line({x, y + h}, {x + arm, y + h}, c, 2.0f);
    renderer.line({x + w - arm, y + h}, {x + w, y + h}, c, 2.0f);
    renderer.line({x + w, y + h - arm}, {x + w, y + h}, c, 2.0f);

    if (!preview.valid) {
        renderer.text(L"×", RectF(center.x - 12.0f, center.y - 14.0f, 24.0f,
                                 24.0f),
                      15.0f, withAlpha(theme::kRed, 0.9f), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, true);
    }
}

} // namespace cwd
