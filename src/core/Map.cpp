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

    // PPT 第 3 页的路径：上→下→右→下→右→下，终点是右下角答卷。
    waypoints_ = {
        {0, 2},
        {2, 2},
        {2, 7},
        {5, 7},
        {5, 12},
        {8, 12}
    };

    for (std::size_t i = 0; i + 1 < waypoints_.size(); ++i) {
        addSegment(waypoints_[i], waypoints_[i + 1]);
    }
    tiles_[kEndCell.r][kEndCell.c] = TileType::End;

    // 路径采样点：从地图上边缘外进入，保证怪物是“走进来”的。
    const Vec2 first = cellCenter(waypoints_.front());
    pathPoints_.push_back({first.x, config::kMapY - 30.0f});
    for (const auto& wp : waypoints_) {
        const Vec2 p = cellCenter(wp);
        if (pathPoints_.empty() || distanceSq(pathPoints_.back(), p) > 0.01f) {
            pathPoints_.push_back(p);
        }
    }

    cumulative_.resize(pathPoints_.size(), 0.0f);
    for (std::size_t i = 1; i < pathPoints_.size(); ++i) {
        cumulative_[i] = cumulative_[i - 1] +
                         distance(pathPoints_[i - 1], pathPoints_[i]);
    }
    pathLength_ = cumulative_.empty() ? 0.0f : cumulative_.back();
}

Vec2 Map::pointAtDistance(float d) const {
    if (pathPoints_.empty()) return {config::kMapX, config::kMapY};
    if (d <= 0.0f) return pathPoints_.front();
    if (d >= pathLength_) return pathPoints_.back();

    // cumulative_ 单调递增，二分找到所在线段。
    const auto it = std::upper_bound(cumulative_.begin(), cumulative_.end(), d);
    const std::size_t index = static_cast<std::size_t>(
        std::max<std::ptrdiff_t>(1, it - cumulative_.begin()));
    const std::size_t i = std::min(index, pathPoints_.size() - 1);
    const float segStart = cumulative_[i - 1];
    const float segLen = cumulative_[i] - segStart;
    const float t = segLen > 0.0001f ? (d - segStart) / segLen : 0.0f;
    return lerp(pathPoints_[i - 1], pathPoints_[i], t);
}

Vec2 Map::headingAtDistance(float d) const {
    if (pathPoints_.size() < 2) return {0.0f, 1.0f};
    if (d <= 0.0f) return (pathPoints_[1] - pathPoints_[0]).normalized();
    if (d >= pathLength_) {
        return (pathPoints_.back() - pathPoints_[pathPoints_.size() - 2])
            .normalized();
    }

    const auto it = std::upper_bound(cumulative_.begin(), cumulative_.end(), d);
    const std::size_t index = static_cast<std::size_t>(
        std::max<std::ptrdiff_t>(1, it - cumulative_.begin()));
    const std::size_t i = std::min(index, pathPoints_.size() - 1);
    return (pathPoints_[i] - pathPoints_[i - 1]).normalized();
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
