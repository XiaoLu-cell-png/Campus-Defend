// =============================================================================
//  TowerManager.h  ·  建造、合体、索敌、弹道（B 模块）
//  ---------------------------------------------------------------------------
//  B 模块的核心不是“画塔”，而是三套规则：
//      1. 经济：灵感点数够不够、卖塔返还多少；
//      2. 合体：四邻 + 配方表 + 两塔替换成一塔；
//      3. 战斗：光环叠加 → 选最靠近终点的怪 → 发射弹道 → 结算伤害。
// =============================================================================
#pragma once

#include "../core/Map.h"
#include "../core/Renderer.h"
#include "../core/Types.h"
#include "Tower.h"

#include <memory>
#include <vector>

namespace cwd {

class MonsterManager;
class Effects;
struct GameState;

// 抛射物：记录目标 id，飞行途中持续追踪；目标提前死亡则飞向最后位置。
struct Projectile {
    bool active = true;//子弹存活情况
    int targetId = -1;//锁定目标
    TowerKind kind = TowerKind::Math;//发射塔类型
    Vec2 pos{};//子弹当前坐标
    Vec2 prev{};//子弹上一帧坐标
    Vec2 targetPos{};//子弹飞向位置
    float speed = 480.0f;
    float damage = 0.0f;
    // >0 时按目标最大生命值结算（题库/真题），忽略 damage。
    float percentMaxHp = 0.0f;
    float splashDamageRatio = 0.5f;
    float splashPx = 0.0f;
    float slowPercent = 0.0f;
    float slowDuration = 0.0f;
    float stunDuration = 0.0f;
    // 翻译塔升级后的“眩晕结束再减速”，单独结算，可与英语塔减速叠加。
    float postStunSlowPercent = 0.0f;
    float postStunSlowDuration = 0.0f;
    float slowWaveCells = 0.0f;   // 减速光波半径（格），0=单体
    float stunWaveCells = 0.0f;   // 眩晕光波半径（格），0=单体
    bool critical = false;
    bool fromSky = false;         // 真题：从天而降的导弹
    int  level = 1;               // 发射时塔的等级，用于升级变化的弹道
    float life = 0.0f;//子弹飞行时间
    float maxLife = 3.0f;//子弹最长飞行时间
};

// 算法塔的连锁光束
struct Beam {
    Vec2 a{};
    Vec2 b{};
    std::uint32_t color = 0xFFC6A14A;
    float width = 2.0f;
    float life = 0.0f;
    float maxLife = 0.22f;
};

class TowerManager {
public:
    void reset(Map& map);

    // ---- 建造 / 出售 --------------------------------------------------------
    bool place(Map& map, const Cell& cell, TowerKind kind, GameState& state,
               Effects& effects);
    bool sell(Map& map, const Cell& cell, GameState& state, Effects& effects);
    bool upgrade(Map& map, const Cell& cell, GameState& state, Effects& effects);

    // 随机事件：大扫除（打乱所有塔位）、替考风波（掉落高级塔）。
    void shuffleAllTowers(Map& map, GameState& state, Effects& effects);
    bool placeRandomMergedTower(Map& map, GameState& state, Effects& effects);

    // ---- 合体 ---------------------------------------------------------------
    bool canMerge(const Cell& a, const Cell& b) const;
    bool tryMerge(Map& map, const Cell& a, const Cell& b, GameState& state,
                  Effects& effects);

    // ---- 查询 ---------------------------------------------------------------
    Tower* find(const Cell& cell);
    const Tower* find(const Cell& cell) const;
    const std::vector<std::unique_ptr<Tower>>& towers() const { return towers_; }
    int count() const { return static_cast<int>(towers_.size()); }

    // ---- 每帧更新 -----------------------------------------------------------
    void update(float dt, Map& map, MonsterManager& monsters, GameState& state,
                Effects& effects);

    // ---- 绘制 ---------------------------------------------------------------
    void draw(Renderer& renderer, const Map& map, const GameState& state,
              const MonsterManager& monsters, float time) const;
    void drawGhost(Renderer& renderer, const Map& map,
                   const GameState& state, float time) const;

    // BOSS 的挂科冲击：扣塔血，塔毁则释放格子。
    void damageTowerAt(Map& map, const Cell& cell, int amount,
                       GameState& state, Effects& effects);

    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    const std::vector<Beam>& beams() const { return beams_; }

private:
    Tower* addTower(Map& map, TowerKind kind, const Cell& cell);
    void removeTowerAt(const Cell& cell, Map& map, bool releaseCell);
    void fire(Tower& tower, MonsterManager& monsters, const Map& map,
              GameState& state, Effects& effects);//攻击与弹道
    void fireBeam(Tower& tower, int primaryId, MonsterManager& monsters,
                  const Map& map, GameState& state, Effects& effects);
    void updateProjectiles(float dt, MonsterManager& monsters,
                           GameState& state, Effects& effects);
    void updateUtility(float dt, Map& map, MonsterManager& monsters,
                       GameState& state, Effects& effects);
    float auraMultiplierFor(const Tower& tower, const Map& map) const;//增益计算
    float defenseMultiplierFor(const Tower& tower, const Map& map) const;
    int bestTarget(const Tower& tower, const MonsterManager& monsters) const;//索敌机制
    int nearestTarget(const Tower& tower, const MonsterManager& monsters,
                      int excludeId = -1) const;//最近目标
    // 题库/真题专用：BOSS > 小BOSS > 普通怪，同档优先当前血量更多者。
    int priorityTarget(const Tower& tower,
                       const MonsterManager& monsters) const;//优先敌
    std::vector<int> nearestTargets(const Tower& tower,
                                    const MonsterManager& monsters,
                                    int maxCount) const;

    int nextId_ = 1;
    float inspirationAccum_ = 0.0f;
    float time_ = 0.0f;
    std::vector<std::unique_ptr<Tower>> towers_;
    std::vector<Projectile> projectiles_;
    std::vector<Beam> beams_;
};

} // namespace cwd
