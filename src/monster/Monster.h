// =============================================================================
//  Monster.h  ·  校园怪物实例（C 模块）
//  ---------------------------------------------------------------------------
//  怪物只沿 Map 的路径标量前进：
//      pathDist += speed * dt
//  位置由 Map::pointAtDistance(pathDist) 求出。
//  好处：拐角不会卡、帧率不影响速度、减速只需改速度系数。
// =============================================================================
#pragma once

#include "../core/Config.h"
#include "../core/Types.h"

#include <algorithm>
#include <string>
#include <vector>

namespace cwd {

struct MonsterStats {
    MonsterKind kind = MonsterKind::Procrastinator;
    const wchar_t* glyph = L"拖";
    const wchar_t* name = L"拖延怪";
    const wchar_t* tag = L"数量多";
    const wchar_t* description = L"";
    float hp = 60.0f;
    float speed = 50.0f;
    int leakDamage = 6;
    int bounty = 8;
    float radius = 16.0f;
    float slowResist = 0.0f;
    float stunResist = 0.0f;
    std::uint32_t color = 0xFFA97649;
    std::uint32_t wash = 0xFFF3E7D6;
};

const MonsterStats& monsterStats(MonsterKind kind);
const std::vector<MonsterKind>& monsterKinds();

// 怪物图鉴：给 UI/答辩用的“威胁 + 克制 + 一句话提醒”。
struct MonsterCodexEntry {
    const wchar_t* threat = L"";
    const wchar_t* counter = L"";
    const wchar_t* note = L"";
};

const MonsterCodexEntry& monsterCodex(MonsterKind kind);

class Monster {
public:
    Monster() = default;
    Monster(int id, MonsterKind kind, float hpScale, float speedScale,
            int route = 0);

    int id() const { return id_; }
    MonsterKind kind() const { return kind_; }
    const MonsterStats& stats() const { return monsterStats(kind_); }
    int route() const { return route_; }
    void setRoute(int route) { route_ = route; }

    std::wstring name() const { return stats().name; }
    std::wstring glyph() const { return stats().glyph; }

    bool alive() const { return !dead_ && !leaked_; }
    bool isBoss() const { return kind_ == MonsterKind::Boss; }
    bool dead() const { return dead_; }
    bool leaked() const { return leaked_; }
    bool elite() const { return elite_; }
    bool enraged() const { return enraged_; }
    bool sleeping() const { return sleepTimer_ > 0.0f; }
    float shield() const { return shield_; }
    float maxShield() const { return shieldMax_; }
    float shieldFlash() const { return shieldFlash_; }
    float enragePulse() const { return enragePulse_; }
    float sleepTimer() const { return sleepTimer_; }
    float abilityClock() const { return abilityTimer_; }
    float summonTimer() const { return summonTimer_; }
    void setSummonTimer(float value) { summonTimer_ = value; }
    void promoteElite();
    void promoteMiniBoss();
    bool miniBoss() const { return miniBoss_; }

    // 抄袭作弊：隐身，需减速 / AOE 显形。
    bool invisible() const { return invisible_; }
    void setInvisible(bool value) { invisible_ = value; }
    // 替考风波：变异 BOSS 被击杀后掉落一座高级塔。
    bool dropTower() const { return dropTower_; }
    void setDropTower(bool value) { dropTower_ = value; }

    // ---- 路径 ---------------------------------------------------------------
    float pathDistance() const { return pathDistance_; }
    void setPathDistance(float value) { pathDistance_ = value; }
    Vec2 position() const { return position_; }
    Vec2 previousPosition() const { return previous_; }
    void setPosition(const Vec2& pos) {
        previous_ = position_;
        position_ = pos;
    }
    float bobPhase() const { return bobPhase_; }
    void setBobPhase(float value) { bobPhase_ = value; }

    // ---- 生命 / 状态 --------------------------------------------------------
    float hp() const { return hp_; }
    float maxHp() const { return maxHp_; }
    float hpRatio() const { return maxHp_ > 0.0f ? hp_ / maxHp_ : 0.0f; }
    // 调整最大生命值（用于前期大 BOSS 降血），当前血量同步回满。
    void reduceMaxHp(float amount);
    void takeDamage(float amount);
    void kill() { hp_ = 0.0f; dead_ = true; }
    void markLeaked() { leaked_ = true; }
    void clearDeadFlags() { dead_ = false; leaked_ = false; }

    float slowPercent() const {
        const float combined =
            1.0f - (1.0f - slowPercent_) * (1.0f - postSlowPercent_);
        return std::min(0.85f, combined);
    }
    float slowTimer() const { return slowTimer_; }
    float postStunSlowPercent() const { return postSlowPercent_; }
    float postStunSlowTimer() const { return postSlowTimer_; }
    float stunTimer() const { return stunTimer_; }
    float flash() const { return flash_; }
    float purgeFlash() const { return purgeFlash_; }
    float attackTimer() const { return attackTimer_; }
    void setAttackTimer(float value) { attackTimer_ = value; }
    int attackCount() const { return attackCount_; }
    void registerAttack() { ++attackCount_; }
    float spawnTimer() const { return spawnTimer_; }
    bool spawning() const { return spawnTimer_ > 0.0f; }
    float cleanseTimer() const { return cleanseTimer_; }
    void setCleanseTimer(float value) { cleanseTimer_ = value; }

    void applySlow(float percent, float duration);
    void applyStun(float duration);
    // 翻译塔：眩晕结束后才生效的独立减速。与 applySlow 使用不同槽位，
    // 因此可以和英语塔的减速同时存在、组合叠加。
    void applyPostStunSlow(float percent, float duration);
    void cleanse();
    void tickStatus(float dt);
    void tickVisual(float dt);

    float currentSpeed() const {
        if (stunTimer_ > 0.0f || sleepTimer_ > 0.0f || spawnTimer_ > 0.0f) {
            return 0.0f;
        }
        return speed_ * (1.0f - slowPercent());
    }

    bool hasDebuff() const {
        return slowTimer_ > 0.0f || postSlowTimer_ > 0.0f ||
               pendingPostSlowDelay_ > 0.0f || stunTimer_ > 0.0f;
    }

    int leakDamage() const {
        return stats().leakDamage + (enraged_ ? 6 : 0);
    }
    int bounty() const { return stats().bounty + (elite_ ? 4 : 0); }
    float radius() const {
        return stats().radius * (miniBoss_ ? 1.25f : 1.0f);
    }
    float pathProgress() const { return pathProgress_; }
    void setPathProgress(float value) { pathProgress_ = value; }

private:
    int id_ = -1;
    MonsterKind kind_ = MonsterKind::Procrastinator;
    int route_ = 0;
    float hp_ = 1.0f;
    float maxHp_ = 1.0f;
    float speed_ = 50.0f;

    float pathDistance_ = 0.0f;
    float pathProgress_ = 0.0f;
    Vec2 position_{};
    Vec2 previous_{};
    float bobPhase_ = 0.0f;

    float slowPercent_ = 0.0f;
    float slowTimer_ = 0.0f;
    float postSlowPercent_ = 0.0f;
    float postSlowTimer_ = 0.0f;
    float pendingPostSlowPercent_ = 0.0f;
    float pendingPostSlowDuration_ = 0.0f;
    float pendingPostSlowDelay_ = 0.0f;
    float stunTimer_ = 0.0f;
    float flash_ = 0.0f;
    float purgeFlash_ = 0.0f;
    float attackTimer_ = 0.0f;
    float cleanseTimer_ = 2.8f;
    float abilityTimer_ = 4.0f;
    float sleepTimer_ = 0.0f;
    float spawnTimer_ = 0.45f;
    float summonTimer_ = 0.0f;
    float shield_ = 0.0f;
    float shieldMax_ = 0.0f;
    float shieldFlash_ = 0.0f;
    float enragePulse_ = 0.0f;
    int attackCount_ = 0;

    bool elite_ = false;
    bool miniBoss_ = false;
    bool enraged_ = false;
    bool dead_ = false;
    bool leaked_ = false;
    bool invisible_ = false;
    bool dropTower_ = false;
};

} // namespace cwd
