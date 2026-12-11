// =============================================================================
//  Tower.cpp  ·  单塔状态
// =============================================================================
#include "Tower.h"

#include <algorithm>

namespace cwd {

Tower::Tower(int id, TowerKind kind, const Cell& cell)
    : id_(id), kind_(kind), cell_(cell) {
    const auto& s = stats();
    maxHp_ = std::max(1, s.maxHp);
    hp_ = maxHp_;
    // 错开首发时间，避免一排塔同一帧同时开火，视觉上像在“排队”。
    cooldown_ = 0.08f + 0.09f * static_cast<float>((cell.r * 3 + cell.c) % 4);
    spawnAnim_ = 0.0f;
}

void Tower::takeDamage(int amount) {
    if (!alive_) return;
    int incoming = std::max(0, amount);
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
    // 叠加到最高值，不无限堆叠；护盾耗尽后可被下一次脉冲重新补上。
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
