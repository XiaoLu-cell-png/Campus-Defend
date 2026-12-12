// =============================================================================
//  Map.cpp  ·  网格、占位与路径采样
// =============================================================================
#include "Map.h"

#include "../core/Theme.h"

#include <algorithm>
#include <cmath>

namespace cwd {
namespace {

} // namespace

Map::Map() {
    reset();
}

void Map::reset() {
    for (int r = 0; r < config::kRows; ++r) {
        for (int c = 0; c < config::kCols; ++c) {
            tiles_[r][c] = TileType::Grass;
            occupied_[r][c] = false;
        }
    }
    buildPath();
}

bool Map::inBounds(const Cell& cell) const {
    return cell.r >= 0 && cell.r < config::kRows &&
           cell.c >= 0 && cell.c < config::kCols;
}

TileType Map::tile(const Cell& cell) const {
    if (!inBounds(cell)) return TileType::Grass;
    return tiles_[cell.r][cell.c];
}

bool Map::isRoad(const Cell& cell) const {
    if (!inBounds(cell)) return false;
    const TileType t = tiles_[cell.r][cell.c];
    return t == TileType::Road || t == TileType::SlowRoad ||
           t == TileType::SpeedRoad;
}

bool Map::isEnd(const Cell& cell) const {
    return inBounds(cell) && tiles_[cell.r][cell.c] == TileType::End;
}

bool Map::canBuild(const Cell& cell) const {
    if (!inBounds(cell) || occupied_[cell.r][cell.c]) return false;
    const TileType t = tiles_[cell.r][cell.c];
    return t == TileType::Grass || t == TileType::Stage;
}

float Map::terrainSpeedFactor(const Cell& cell) const {
    switch (tile(cell)) {
        case TileType::SlowRoad:  return 0.55f;
        case TileType::SpeedRoad: return 1.35f;
        default:                  return 1.0f;
    }
}

bool Map::isStage(const Cell& cell) const {
    return inBounds(cell) && tiles_[cell.r][cell.c] == TileType::Stage;
}

float Map::towerDamageBonus(const Cell& cell) const {
    return isStage(cell) ? 1.35f : 1.0f;
}

Cell Map::endCell(int route) const {
    if (route < 0 || route >= static_cast<int>(waypoints_.size())) return {-1, -1};
    return waypoints_[route].back();
}

void Map::occupy(const Cell& cell, bool value) {
    if (!inBounds(cell)) return;
    occupied_[cell.r][cell.c] = value;
}

bool Map::occupied(const Cell& cell) const {
    return inBounds(cell) && occupied_[cell.r][cell.c];
}

Vec2 Map::cellCenter(const Cell& cell) const {
    return {config::kMapX + (static_cast<float>(cell.c) + 0.5f) * config::kCell,
            config::kMapY + (static_cast<float>(cell.r) + 0.5f) * config::kCell};
}

RectF Map::cellRect(const Cell& cell) const {
    return {config::kMapX + static_cast<float>(cell.c) * config::kCell,
            config::kMapY + static_cast<float>(cell.r) * config::kCell,
            config::kCell, config::kCell};
}

Cell Map::cellFromPoint(const Vec2& point) const {
    if (point.x < config::kMapX || point.y < config::kMapY ||
        point.x >= config::kMapX + config::kMapW ||
        point.y >= config::kMapY + config::kMapH) {
        return {-1, -1};
    }

    const int c = static_cast<int>((point.x - config::kMapX) / config::kCell);
    const int r = static_cast<int>((point.y - config::kMapY) / config::kCell);
    return {r, c};
}

void Map::addRoadCell(const Cell& cell) {
    if (!inBounds(cell)) return;
    // 终点答卷格单独用 End 瓦片绘制，不计入道路。
    for (int r = 0; r < config::kRouteCount; ++r) {
        if (cell == waypoints_[r].back()) return;
    }
    if (tiles_[cell.r][cell.c] != TileType::Road) {
        tiles_[cell.r][cell.c] = TileType::Road;
        roadCells_.push_back(cell);
    }
}

void Map::addSegment(const Cell& a, const Cell& b) {
    int r = a.r;
    int c = a.c;
    const int dr = (b.r > a.r) ? 1 : ((b.r < a.r) ? -1 : 0);
    const int dc = (b.c > a.c) ? 1 : ((b.c < a.c) ? -1 : 0);
    addRoadCell({r, c});
    while (r != b.r || c != b.c) {
        r += dr;
        c += dc;
        addRoadCell({r, c});
    }
}

void Map::buildPath() {
    roadCells_.clear();
    waypoints_.clear();
    pathPoints_.clear();
    cumulative_.clear();
    pathLength_.clear();

    // 两条 S 形进攻路线，覆盖全图，终点分别是左下、右下两份答卷：
    //   0 号主路 —— 上方入口，蛇形向下，汇入右下答卷 {10,17}；
    //   1 号侧路 —— 上方入口，蛇形向下，汇入左下答卷 {10,0}。
    waypoints_ = {
        {{0, 1}, {2, 1}, {2, 6}, {4, 6}, {4, 10}, {7, 10}, {7, 14}, {9, 14}, {9, 17}},
        {{0, 16}, {2, 16}, {2, 11}, {5, 11}, {5, 7}, {8, 7}, {8, 3}, {9, 3}, {9, 0}}
    };

    const std::size_t routes = waypoints_.size();
    pathPoints_.assign(routes, {});
    cumulative_.assign(routes, {});
    pathLength_.assign(routes, 0.0f);

    for (std::size_t route = 0; route < routes; ++route) {
        // 铺路：把每个线段经过的格子标记成道路（终点格跳过）。
        for (std::size_t i = 0; i + 1 < waypoints_[route].size(); ++i) {
            addSegment(waypoints_[route][i], waypoints_[route][i + 1]);
        }

        // 采样点：两条路都从地图上方“走进来”。
        auto& pts = pathPoints_[route];
        const Vec2 first = cellCenter(waypoints_[route].front());
        pts.push_back({first.x, config::kMapY - 30.0f});
        for (const auto& wp : waypoints_[route]) {
            const Vec2 p = cellCenter(wp);
            if (pts.empty() || distanceSq(pts.back(), p) > 0.01f) {
                pts.push_back(p);
            }
        }

        auto& cum = cumulative_[route];
        cum.resize(pts.size(), 0.0f);
        for (std::size_t i = 1; i < pts.size(); ++i) {
            cum[i] = cum[i - 1] + distance(pts[i - 1], pts[i]);
        }
        pathLength_[route] = cum.empty() ? 0.0f : cum.back();
    }

    // 地形标记：减速带 / 加速带 / 讲台障碍 / 舞台 buff 格。
    {
        const Cell slow[] = {{3, 6}};
        const Cell fast[] = {{6, 7}, {7, 7}};
        const Cell obstacle[] = {{4, 12}, {8, 8}};
        const Cell stage[] = {{3, 13}, {6, 3}};
        for (const Cell& c : slow) {
            if (tiles_[c.r][c.c] == TileType::Road) {
                tiles_[c.r][c.c] = TileType::SlowRoad;
            }
        }
        for (const Cell& c : fast) {
            if (tiles_[c.r][c.c] == TileType::Road) {
                tiles_[c.r][c.c] = TileType::SpeedRoad;
            }
        }
        for (const Cell& c : obstacle) {
            if (tiles_[c.r][c.c] == TileType::Grass) {
                tiles_[c.r][c.c] = TileType::Obstacle;
            }
        }
        for (const Cell& c : stage) {
            if (tiles_[c.r][c.c] == TileType::Grass) {
                tiles_[c.r][c.c] = TileType::Stage;
            }
        }
    }

    // 两份答卷终点。
    for (int route = 0; route < config::kRouteCount; ++route) {
        const Cell end = endCell(route);
        if (inBounds(end)) tiles_[end.r][end.c] = TileType::End;
    }
}

Vec2 Map::pointAtDistance(int route, float d) const {
    const auto& pts = pathPoints_[route];
    const auto& cum = cumulative_[route];
    if (pts.empty()) return {config::kMapX, config::kMapY};
    if (d <= 0.0f) return pts.front();
    if (d >= pathLength_[route]) return pts.back();

    // cumulative_ 单调递增，二分找到所在线段。
    const auto it = std::upper_bound(cum.begin(), cum.end(), d);
    const std::size_t index = static_cast<std::size_t>(
        std::max<std::ptrdiff_t>(1, it - cum.begin()));
    const std::size_t i = std::min(index, pts.size() - 1);
    const float segStart = cum[i - 1];
    const float segLen = cum[i] - segStart;
    const float t = segLen > 0.0001f ? (d - segStart) / segLen : 0.0f;
    return lerp(pts[i - 1], pts[i], t);
}

Vec2 Map::headingAtDistance(int route, float d) const {
    const auto& pts = pathPoints_[route];
    const auto& cum = cumulative_[route];
    if (pts.size() < 2) return {0.0f, 1.0f};
    if (d <= 0.0f) return (pts[1] - pts[0]).normalized();
    if (d >= pathLength_[route]) {
        return (pts.back() - pts[pts.size() - 2]).normalized();
    }

    const auto it = std::upper_bound(cum.begin(), cum.end(), d);
    const std::size_t index = static_cast<std::size_t>(
        std::max<std::ptrdiff_t>(1, it - cum.begin()));
    const std::size_t i = std::min(index, pts.size() - 1);
    return (pts[i] - pts[i - 1]).normalized();
}

int Map::distanceToRoad(const Cell& cell) const {
    if (!inBounds(cell)) return 999;
    int best = 999;
    for (const auto& road : roadCells_) {
        const int d = std::abs(road.r - cell.r) + std::abs(road.c - cell.c);
        best = std::min(best, d);
    }
    for (int route = 0; route < config::kRouteCount; ++route) {
        const Cell end = endCell(route);
        if (!end.valid()) continue;
        best = std::min(best,
                        std::abs(end.r - cell.r) + std::abs(end.c - cell.c));
    }
    return best;
}

bool Map::nearRoad(const Cell& cell, int radiusCells) const {
    return distanceToRoad(cell) <= radiusCells;
}

float Map::RendererNoise(int r, int c, int salt) {
    std::uint32_t h = static_cast<std::uint32_t>(r) * 374761393u +
                      static_cast<std::uint32_t>(c) * 668265263u +
                      static_cast<std::uint32_t>(salt) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

} // namespace cwd
