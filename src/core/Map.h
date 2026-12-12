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
    Grass,      // 草地：可建塔
    Road,       // 道路：怪物行走
    End,        // 终点答卷
    SlowRoad,   // 减速带：怪物经过时移速降低
    SpeedRoad,  // 加速带：怪物经过时移速提升
    Obstacle,   // 讲台障碍：不可建塔的装饰格
    Stage       // 舞台 buff 格：可建塔，塔在此 +伤害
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

    // 地形对怪物移速的影响：减速带 0.55、加速带 1.35、其余 1.0。
    float terrainSpeedFactor(const Cell& cell) const;

    // 舞台 buff 格：塔放在这里额外 +35% 伤害。
    bool isStage(const Cell& cell) const;
    float towerDamageBonus(const Cell& cell) const;

    void occupy(const Cell& cell, bool value);
    bool occupied(const Cell& cell) const;

    // ---- 坐标转换 -----------------------------------------------------------
    Vec2 cellCenter(const Cell& cell) const;
    RectF cellRect(const Cell& cell) const;
    Cell cellFromPoint(const Vec2& point) const;

    // ---- 路径（支持多条进攻路线，怪物按 route 选择） ------------------------
    int routeCount() const { return config::kRouteCount; }
    int endCount() const { return config::kEndCount; }
    Cell endCell(int route) const;  // 该路线的终点答卷格子
    const std::vector<Cell>& pathCells() const { return roadCells_; }
    const std::vector<Vec2>& pathPoints(int route = 0) const {
        return pathPoints_[route];
    }
    const std::vector<Cell>& waypoints(int route = 0) const {
        return waypoints_[route];
    }

    float pathLength(int route = 0) const { return pathLength_[route]; }
    Vec2 pointAtDistance(int route, float distance) const;
    Vec2 headingAtDistance(int route, float distance) const;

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
    std::vector<std::vector<Cell>> waypoints_;
    std::vector<std::vector<Vec2>> pathPoints_;
    std::vector<std::vector<float>> cumulative_;
    std::vector<float> pathLength_;
};

} // namespace cwd
