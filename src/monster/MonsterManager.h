// =============================================================================
//  MonsterManager.h  ·  怪物群、伤害与 BOSS 行为（C 模块）
//  ---------------------------------------------------------------------------
//  这里集中处理所有“怪”的规则：
//      · 沿路径移动，到终点扣答卷耐久；
//      · 失忆怪与大 BOSS 周期释放净化光环，清空半径内所有怪的 debuff；
//      · 大小 BOSS 间歇性攻击离自己最近的塔；
//      · 死亡结算灵感/分数，泄漏结算耐久；
//      · 提供范围伤害、减速、眩晕给 B 模块调用。
// =============================================================================
#pragma once

#include "../core/Map.h"
#include "../core/Renderer.h"
#include "../core/Types.h"
#include "Monster.h"

#include <vector>

namespace cwd {

class Effects;
class TowerManager;
struct GameState;

class MonsterManager {
public:
    void reset();

    int spawn(MonsterKind kind, float hpScale = 1.0f,
              float speedScale = 1.0f, int route = 0, bool miniBoss = false);

    // 波次等级：随波次给全体怪物“全面升级”（血 / 速）。
    void setLevel(int level) { level_ = level; }
    int level() const { return level_; }

    // 瞌睡怪光环：返回附近塔攻速系数（1.0=正常，0.55=被严重拖慢）。
    float drowsyFactor(const Vec2& p) const;

    // 抄袭作弊：随机让部分存活怪隐身（需减速 / 题 AOE 显形）。
    void markInvisibleRandom(float fraction);
    // 本波后续刷出的怪按比例隐身。波次开始的那一刻通常还没有怪，
    // 只对“当前存活怪”标记会让事件完全落空，所以需要一个刷怪期开关。
    // 传 0 关闭；由 CheatEvent 在波次结束时清除。
    void setInvisibleSpawnFraction(float fraction) {
        invisibleSpawnFraction_ = fraction;
    }
    // 替考风波：生成一只 1.8 倍血量的变异 BOSS（击杀后掉落高级塔）。
    int spawnSubstituteBoss(int route);

    void update(float dt, Map& map, GameState& state, Effects& effects,
                TowerManager& towers);
    void draw(Renderer& renderer, const Map& map, int focusTargetId,
              float time) const;

    // ---- 查询 ---------------------------------------------------------------
    int aliveCount() const;
    bool bossAlive() const;
    const Monster* boss() const;
    Monster* find(int id);
    const Monster* find(int id) const;
    const std::vector<Monster>& monsters() const { return monsters_; }
    const Monster* monsterAt(const Vec2& point, float extraRadius = 4.0f) const;
    const Monster* bestTargetInRange(const Vec2& center,
                                     float rangePx) const;

    // ---- 伤害 / 控制（B 模块调用） -----------------------------------------
    void damage(int id, float amount, TowerKind source, bool critical,
                Effects& effects, GameState& state);
    void damageArea(const Vec2& center, float radius, float amount,
                    TowerKind source, int primaryId, bool critical,
                    Effects& effects, GameState& state);
    void applySlow(int id, float percent, float duration);
    void applySlowArea(const Vec2& center, float radius, float percent,
                       float duration);
    void applyStun(int id, float duration);
    void stunArea(const Vec2& center, float radius, float duration);
    void applyPostStunSlow(int id, float percent, float duration);
    void postStunSlowArea(const Vec2& center, float radius, float percent,
                          float duration);

private:
    void updateMovement(float dt, Map& map, GameState& state, Effects& effects);
    void updateBoss(float dt, Map& map, GameState& state, Effects& effects,
                    TowerManager& towers);
    void updateForgetful(float dt, Effects& effects);
    void updateMiniBoss(float dt, Map& map, GameState& state, Effects& effects,
                        TowerManager& towers);
    void miniBossAttack(Monster& monster, Map& map, GameState& state,
                        Effects& effects, TowerManager& towers);
    void syncBossState(GameState& state) const;
    void onKilled(Monster& monster, GameState& state, Effects& effects);
    void onLeaked(Monster& monster, GameState& state, Effects& effects);
    void bossAttack(Monster& monster, Map& map, GameState& state,
                    Effects& effects, TowerManager& towers);

    std::vector<Monster> monsters_;
    int nextId_ = 1;
    int level_ = 1;
    float time_ = 0.0f;
    float invisibleSpawnFraction_ = 0.0f;
    bool bossEnrageAnnounced_ = false;
    bool bossSummoned_ = false;
};

} // namespace cwd
