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

    const TowerStats& stats() const { return stats_; }//塔的数据
    std::wstring name() const { return towerName(kind_); }//名字
    std::wstring glyph() const { return towerGlyph(kind_); }//字符标识
    std::uint32_t color() const { return towerColor(kind_); }//颜色

    bool isMerged() const { return isMergedTower(kind_); }//判断合成
    int level() const { return level_; }//记录等级
    static constexpr int kMaxLevel = 4;//最大等级
    bool canUpgrade() const { return isMerged() && level_ < kMaxLevel; }//判断能否升级
    int upgradeCost() const {
        if (!canUpgrade()) return 0;
        return stats_.upgradeCosts[level_ - 1];
    }//升级灵感数
    bool upgrade();
    void addInvestment(int amount) { invested_ += amount; }//对单个塔投入的灵感数增加函数
    int invested() const { return invested_; }//总灵感数

    int programTargetId() const { return programTargetId_; }//攻击对象
    int programStacksFor(int targetId) const {
        return targetId == programTargetId_ ? programStacks_ : 0;
    }//连击数
    void noteProgramAttack(int targetId);//记录连击增伤层数
    bool isAura() const { return stats().aura; }//增伤光环判断
    bool isGlobalAura() const { return stats().globalAura; }//全图增伤光环判断
    bool isDefenseAura() const { return stats().defenseAura > 0.0f; }//减伤光环判断
    bool isHealer() const { return stats().healPerSecond > 0.0f; }//治疗光环判断

    Vec2 center(const Map& map) const { return map.cellCenter(cell_); }//塔格子中心像素坐标
    RectF rect(const Map& map) const { return map.cellRect(cell_); }//塔格子矩形区域

    float cooldown() const { return cooldown_; }//攻击冷却
    void setCooldown(float value) { cooldown_ = value; }//设置冷却
    void tickCooldown(float dt) {
        cooldown_ -= dt;
        if (cooldown_ < 0.0f) cooldown_ = 0.0f;
    }//每帧扣冷却

    float attackAnim() const { return attackAnim_; }//攻击动画
    float flash() const { return flash_; }//受击，放塔闪光
    float spawnAnim() const { return spawnAnim_; }//放塔弹出动画
    float utilityTimer() const { return utilityTimer_; }//光环增益周期
    void setUtilityTimer(float value) { utilityTimer_ = value; }//设置周期

    int hp() const { return hp_; }//当前塔血量
    int maxHp() const { return maxHp_; }//塔的最大血量
    float hpRatio() const {
        return maxHp_ > 0 ? static_cast<float>(hp_) / maxHp_ : 0.0f;
    }//当前血量比例（绘图）
    bool alive() const { return alive_; }//判断是否存活

    // 护盾：吸收伤害后才扣血（体/体测塔周期性施加）。
    int shield() const { return shield_; }
    int maxShield() const { return shieldMax_; }
    void addShield(int amount);

    void takeDamage(int amount);//塔扣血
    void heal(int amount);//塔受治疗
    void markDead() { alive_ = false; }//塔死亡判断

    void updateVisual(float dt);//视觉动画每帧更新
    void onAttack();//受击动画
    void onMergeBirth();//合成动画

    int sellValue() const {
        return isMerged() ? invested_ : towerCost(kind_);
    }//卖出价格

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
