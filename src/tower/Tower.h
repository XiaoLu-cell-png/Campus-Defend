// =============================================================================
//  Tower.h  ·  单个汉字塔实例（B 模块）
//  ---------------------------------------------------------------------------
//  Tower 只保存“这一座塔”的状态：
//      位置、类型、冷却、血量、动画计时。
//  攻击目标筛选、合体、弹道统一放在 TowerManager，避免塔自己去找怪。
// =============================================================================
#pragma once

#include "../core/Config.h"
#include "../core/Map.h"
#include "../core/Types.h"
#include "TowerCatalog.h"

#include <string>

namespace cwd {

class Tower {
public:
    Tower() = default;
    Tower(int id, TowerKind kind, const Cell& cell);

    int id() const { return id_; }
    TowerKind kind() const { return kind_; }
    const Cell& cell() const { return cell_; }
    void setCell(const Cell& cell) { cell_ = cell; }

    const TowerStats& stats() const { return stats_; }
    std::wstring name() const { return towerName(kind_); }
    std::wstring glyph() const { return towerGlyph(kind_); }
    std::uint32_t color() const { return towerColor(kind_); }

    bool isMerged() const { return isMergedTower(kind_); }
    int level() const { return level_; }
    static constexpr int kMaxLevel = 4;
    bool canUpgrade() const { return isMerged() && level_ < kMaxLevel; }
    int upgradeCost() const {
        if (!canUpgrade()) return 0;
        return stats_.upgradeCosts[level_ - 1];
    }
    bool upgrade();
    void addInvestment(int amount) { invested_ += amount; }
    int invested() const { return invested_; }

    int programTargetId() const { return programTargetId_; }
    int programStacksFor(int targetId) const {
        return targetId == programTargetId_ ? programStacks_ : 0;
    }
    void noteProgramAttack(int targetId);
    bool isAura() const { return stats().aura; }
    bool isGlobalAura() const { return stats().globalAura; }
    bool isDefenseAura() const { return stats().defenseAura > 0.0f; }
    bool isHealer() const { return stats().healPerSecond > 0.0f; }

    Vec2 center(const Map& map) const { return map.cellCenter(cell_); }
    RectF rect(const Map& map) const { return map.cellRect(cell_); }

    float cooldown() const { return cooldown_; }
    void setCooldown(float value) { cooldown_ = value; }
    void tickCooldown(float dt) {
        cooldown_ -= dt;
        if (cooldown_ < 0.0f) cooldown_ = 0.0f;
    }

    float attackAnim() const { return attackAnim_; }
    float flash() const { return flash_; }
    float spawnAnim() const { return spawnAnim_; }
    float utilityTimer() const { return utilityTimer_; }
    void setUtilityTimer(float value) { utilityTimer_ = value; }

    int hp() const { return hp_; }
    int maxHp() const { return maxHp_; }
    float hpRatio() const {
        return maxHp_ > 0 ? static_cast<float>(hp_) / maxHp_ : 0.0f;
    }
    bool alive() const { return alive_; }

    // 护盾：吸收伤害后才扣血（体/体测塔周期性施加）。
    int shield() const { return shield_; }
    int maxShield() const { return shieldMax_; }
    void addShield(int amount);

    void takeDamage(int amount);
    void heal(int amount);
    void markDead() { alive_ = false; }

    void updateVisual(float dt);
    void onAttack();
    void onMergeBirth();

    int sellValue() const {
        return isMerged() ? invested_ : towerCost(kind_);
    }

private:
    int id_ = -1;
    TowerKind kind_ = TowerKind::Math;
    Cell cell_{};
    int level_ = 1;
    TowerStats stats_{};
    int invested_ = 0;
    int programTargetId_ = -1;
    int programStacks_ = 0;

    float cooldown_ = 0.0f;
    float attackAnim_ = 0.0f;
    float flash_ = 0.0f;
    float spawnAnim_ = 1.0f;
    float utilityTimer_ = 0.0f;

    int hp_ = 100;
    int maxHp_ = 100;
    int shield_ = 0;
    int shieldMax_ = 0;
    bool alive_ = true;
};

} // namespace cwd
