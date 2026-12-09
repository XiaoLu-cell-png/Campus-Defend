// =============================================================================
//  Map.h  ·  地图与路径（A 模块）
//  ---------------------------------------------------------------------------
//  A 模块负责的“地基”：
//      1. 16×9 网格，草地/道路/终点三种格子；
//      2. 由 PPT 的 7 个路点生成完整可走路径；
//      3. 鼠标像素坐标 → 格子坐标；
//      4. 占位检测：道路、终点、已有塔都不能放；
//      5. 沿路径取点：怪物按“已经走了多少像素”移动，天然支持任意帧率。
// =============================================================================
#pragma once

#include "../core/Config.h"
#include "../core/Types.h"

#include <vector>

namespace cwd {

enum class TileType {
    Grass,
    Road,
    End
};

class Map {
public:
    Map();

    void reset();

    // ---- 网格 ---------------------------------------------------------------
    bool inBounds(const Cell& cell) const;
    TileType tile(const Cell& cell) const;
    bool isRoad(const Cell& cell) const;
    bool isEnd(const Cell& cell) const;

    bool canBuild(const Cell& cell) const;  // 地形允许 + 未被塔占用
    bool canPlace(const Cell& cell) const { return canBuild(cell); }

    void occupy(const Cell& cell, bool value);
    bool occupied(const Cell& cell) const;

    // ---- 坐标转换 -----------------------------------------------------------
    Vec2 cellCenter(const Cell& cell) const;
    RectF cellRect(const Cell& cell) const;
    Cell cellFromPoint(const Vec2& point) const;

    // ---- 路径 ---------------------------------------------------------------
    const std::vector<Cell>& pathCells() const { return roadCells_; }
    const std::vector<Vec2>& pathPoints() const { return pathPoints_; }
    const std::vector<Cell>& waypoints() const { return waypoints_; }

    float pathLength() const { return pathLength_; }
    Vec2 pointAtDistance(float distance) const;
    Vec2 headingAtDistance(float distance) const;

    // 格子到道路的曼哈顿距离（用于绘制“推荐塔位”）
    int distanceToRoad(const Cell& cell) const;
    bool nearRoad(const Cell& cell, int radiusCells = 2) const;

    int rows() const { return config::kRows; }
    int cols() const { return config::kCols; }

    // 地图内部的确定性装饰随机数，保证每帧纹理不闪
    float decoration(int r, int c, int salt = 0) const {
        return RendererNoise(r, c, salt);
    }

private:
    void buildPath();
    void addRoadCell(const Cell& cell);
    void addSegment(const Cell& a, const Cell& b);
    static float RendererNoise(int r, int c, int salt);

    TileType tiles_[config::kRows][config::kCols];
    bool occupied_[config::kRows][config::kCols];

    std::vector<Cell> roadCells_;
    std::vector<Cell> waypoints_;
    std::vector<Vec2> pathPoints_;
    std::vector<float> cumulative_;
    float pathLength_ = 0.0f;
};

} // namespace cwd
