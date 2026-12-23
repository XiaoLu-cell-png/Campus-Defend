// =============================================================================
//  Tower.cpp  ·  单塔状态
// =============================================================================
#include "Tower.h"

#include <algorithm>

namespace cwd {

Tower::Tower(int id, TowerKind kind, const Cell& cell)
    : id_(id), kind_(kind), cell_(cell) {
    stats_ = towerStats(kind_);
    invested_ = isMerged() ? mergedSellValue(kind_) : stats_.cost;
    maxHp_ = std::max(1, stats_.maxHp);
    hp_ = maxHp_;
    // 错开首发时间，避免一排塔同一帧同时开火，视觉上像在“排队”。
    cooldown_ = 0.08f + 0.09f * static_cast<float>((cell.r * 3 + cell.c) % 4);
    spawnAnim_ = 0.0f;
}

bool Tower::upgrade() {
    if (!canUpgrade()) return false;

    ++level_;
    stats_ = upgradedTowerStats(kind_, level_ - 1);

    //升级后的现有血量计算
    const int newMaxHp = std::max(1, stats_.maxHp);
    const int delta = newMaxHp - maxHp_;
    maxHp_ = newMaxHp;
    if (delta > 0) {
        hp_ = std::min(maxHp_, hp_ + delta);
    } else {
        hp_ = std::min(hp_, maxHp_);
    }

    // 升级后立即可以打出下一发；程序塔的连击层数重置。
    cooldown_ = 0.0f;
    programTargetId_ = -1;
    programStacks_ = 0;
    onMergeBirth();
    return true;
}

//连击次数对同个单位和不同单位的计算
void Tower::noteProgramAttack(int targetId) {
    if (targetId == programTargetId_) {
        programStacks_ = std::min(5, programStacks_ + 1);
    } else {
        programTargetId_ = targetId;
        programStacks_ = 1;
    }
}


void Tower::takeDamage(int amount) {
    if (!alive_) return;
    int incoming = std::max(0, amount);//伤害量计算
    // 护盾先吸收伤害，剩余才扣血。
    if (shield_ > 0) {
        const int absorbed = std::min(shield_, incoming);
        shield_ -= absorbed;
        incoming -= absorbed;
    }
    hp_ -= incoming;
    flash_ = 0.35f;
    if (hp_ <= 0) {
        hp_ = 0;
        alive_ = false;
    }
}

void Tower::addShield(int amount) {
    if (!alive_) return;
    amount = std::max(0, amount);
    // 护盾取当前值与新脉冲值的较大者，同值不重复叠加；耗尽后可被下一次脉冲补上。
    shield_ = std::max(shield_, amount);
    shieldMax_ = std::max(shieldMax_, amount);
}

void Tower::heal(int amount) {
    if (!alive_) return;
    hp_ = std::min(maxHp_, hp_ + std::max(0, amount));
}

void Tower::updateVisual(float dt) {
    if (attackAnim_ > 0.0f) {
        attackAnim_ = std::max(0.0f, attackAnim_ - dt * 6.0f);
    }
    if (flash_ > 0.0f) {
        flash_ = std::max(0.0f, flash_ - dt * 3.0f);
    }
    if (spawnAnim_ < 1.0f) {
        spawnAnim_ = std::min(1.0f, spawnAnim_ + dt * 4.5f);
    }
}

void Tower::onAttack() {
    attackAnim_ = 1.0f;
}

void Tower::onMergeBirth() {
    spawnAnim_ = 0.0f;
    flash_ = 0.55f;
    attackAnim_ = 0.0f;
}

} // namespace cwd
