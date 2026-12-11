// =============================================================================
//  Map.cpp  ·  网格、占位与路径采样
// =============================================================================
#include "Map.h"

#include "../core/Theme.h"

#include <algorithm>
#include <cmath>

namespace cwd {
namespace {

const Cell kEndCell{config::kRows - 1, 12};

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
    return inBounds(cell) && tiles_[cell.r][cell.c] == TileType::Road;
}

bool Map::isEnd(const Cell& cell) const {
    return inBounds(cell) && tiles_[cell.r][cell.c] == TileType::End;
}

bool Map::canBuild(const Cell& cell) const {
    return inBounds(cell) && tiles_[cell.r][cell.c] == TileType::Grass &&
           !occupied_[cell.r][cell.c];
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
    if (cell == kEndCell) return; // 终点单独用 End 瓦片绘制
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

    // 两条进攻路线，共享右下角答卷终点：
    //   0 号主路 —— 上方入口，先下、右拐、再下，从上方进入答卷；
    //   1 号侧路 —— 左方入口，中段横插，从左侧汇入同一答卷。
    waypoints_ = {
        {{0, 2}, {2, 2}, {2, 7}, {5, 7}, {5, 12}, {8, 12}},
        {{3, 0}, {3, 4}, {6, 4}, {6, 9}, {8, 9}, {8, 12}}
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

        // 采样点：从地图外“走进来”，保证怪物是逐步出现的。
        auto& pts = pathPoints_[route];
        const Vec2 first = cellCenter(waypoints_[route].front());
        if (route == 0) {
            pts.push_back({first.x, config::kMapY - 30.0f});
        } else {
            pts.push_back({config::kMapX - 30.0f, first.y});
        }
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

    tiles_[kEndCell.r][kEndCell.c] = TileType::End;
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
    const int endDist = std::abs(kEndCell.r - cell.r) +
                        std::abs(kEndCell.c - cell.c);
    return std::min(best, endDist);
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
