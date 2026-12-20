// =============================================================================
//  Monster.cpp  ·  怪物数值与状态
// =============================================================================
#include "Monster.h"

#include "../core/Theme.h"

#include <algorithm>
#include <array>

namespace cwd {
namespace {

constexpr int kMonsterCount = 4;

int indexOf(MonsterKind kind) {
    return static_cast<int>(kind);
}

std::array<MonsterStats, kMonsterCount> buildMonsters() {
    std::array<MonsterStats, kMonsterCount> table{};

    {
        auto& s = table[indexOf(MonsterKind::Procrastinator)];
        s.kind = MonsterKind::Procrastinator;
        s.glyph = L"拖";
        s.name = L"拖延怪";
        s.tag = L"数量多 · 中等速度";
        s.description = L"“再玩五分钟。”——然后天就亮了。数量最多，容易堆在拐角。";
        s.hp = 85.0f;
        s.speed = 54.0f;
        s.leakDamage = 7;
        s.bounty = 5;
        s.radius = 15.0f;
        s.color = 0xFFE8A152;
        s.wash = 0xFFFBF0DE;
    }

    {
        auto& s = table[indexOf(MonsterKind::Sleepy)];
        s.kind = MonsterKind::Sleepy;
        s.glyph = L"困";
        s.name = L"瞌睡怪";
        s.tag = L"血厚 · 拖慢塔攻速";
        s.description = L"血厚，移动正常，但靠近它会拖慢周围塔的攻速。用高数塔点它，克制伤害 +35%。";
        s.hp = 210.0f;
        s.speed = 48.0f;
        s.leakDamage = 11;
        s.bounty = 9;
        s.radius = 18.0f;
        s.slowResist = 0.10f;
        s.color = 0xFF9B7BF0;
        s.wash = 0xFFEFE9FC;
    }

    {
        auto& s = table[indexOf(MonsterKind::Forgetful)];
        s.kind = MonsterKind::Forgetful;
        s.glyph = L"忘";
        s.name = L"失忆怪";
        s.tag = L"净化光环 · 克控制";
        s.description = L"自身免疫减速与眩晕，每 2.8 秒放出净化光环，清空周围所有怪的 debuff。别只靠英语塔。";
        s.hp = 150.0f;
        s.speed = 46.0f;
        s.leakDamage = 9;
        s.bounty = 8;
        s.radius = 16.0f;
        s.slowResist = 1.0f;   // 免疫所有减速
        s.stunResist = 1.0f;   // 免疫所有眩晕
        s.color = 0xFF5FB3E8;
        s.wash = 0xFFE4F2FB;
    }

    {
        auto& s = table[indexOf(MonsterKind::Boss)];
        s.kind = MonsterKind::Boss;
        s.glyph = L"挂";
        s.name = L"挂科 BOSS";
        s.tag = L"终极 · 会拆塔";
        s.description = L"免疫减速与眩晕，超高血量，拥有瞌睡光环、净化、召唤等全部小 BOSS 能力；会攻击附近塔，每第三次攻击发动范围“挂科冲击”，血量降到 40% 以下后狂暴。";
        s.hp = 5200.0f;
        s.speed = 24.0f;
        s.leakDamage = 30;
        s.bounty = 110;
        s.radius = 27.0f;
        s.slowResist = 1.0f;   // 免疫减速
        s.stunResist = 1.0f;   // 免疫眩晕
        s.color = 0xFFF0524D;
        s.wash = 0xFFF6E1DC;
    }

    return table;
}

const std::array<MonsterStats, kMonsterCount>& table() {
    static const std::array<MonsterStats, kMonsterCount> data = buildMonsters();
    return data;
}

} // namespace

const MonsterStats& monsterStats(MonsterKind kind) {
    const int index = indexOf(kind);
    if (index < 0 || index >= kMonsterCount) return table()[0];
    return table()[index];
}

const std::vector<MonsterKind>& monsterKinds() {
    static const std::vector<MonsterKind> kinds = {
        MonsterKind::Procrastinator, MonsterKind::Sleepy,
        MonsterKind::Forgetful, MonsterKind::Boss
    };
    return kinds;
}

const MonsterCodexEntry& monsterCodex(MonsterKind kind) {
    static const std::array<MonsterCodexEntry, kMonsterCount> codex = {{
        {L"数量多，容易在拐角堆成一堵墙",
         L"题塔 AOE / 码塔连击",
         L"别只造单体，拐角处放一座题塔能一次清一串。"},
        {L"血厚，靠近会拖慢周围塔攻速",
         L"数塔克制，伤害 +35%",
         L"它路过时附近塔会“犯困”，优先点掉它保输出。"},
        {L"自身免疫减速与眩晕，每 2.8 秒放净化光环清空周围怪 debuff",
         L"码塔、题塔直接压血",
         L"英语塔的减速和眩晕对它完全无效，输出要跟上。"},
        {L"血量极厚，拥有瞌睡光环、净化、召唤等全部小 BOSS 能力；血量降到 40% 以下后狂暴拆塔",
         L"体测塔减伤 + 题塔爆发",
         L"看到红环就准备卖塔换位，别让 BOSS 贴脸。"}
    }};
    const int index = indexOf(kind);
    if (index < 0 || index >= kMonsterCount) return codex[0];
    return codex[index];
}

Monster::Monster(int id, MonsterKind kind, float hpScale, float speedScale,
                 int route)
    : id_(id), kind_(kind), route_(route) {
    const auto& s = stats();
    maxHp_ = s.hp * hpScale;
    hp_ = maxHp_;
    speed_ = s.speed * speedScale;
    bobPhase_ = static_cast<float>(id % 17) * 0.37f;
    pathProgress_ = 0.0f;
    attackTimer_ = isBoss() ? 4.5f : 0.0f;
    abilityTimer_ = 2.4f + static_cast<float>(id % 5) * 0.55f;
}

void Monster::promoteElite() {
    if (isBoss() || elite_) return;
    elite_ = true;
    maxHp_ *= 1.45f;
    hp_ = maxHp_;
    speed_ *= 1.06f;
    shieldMax_ = maxHp_ * 0.20f;
    shield_ = shieldMax_;
    abilityTimer_ = 1.6f;
}

void Monster::promoteMiniBoss() {
    if (miniBoss_ || isBoss()) return;
    miniBoss_ = true;
    maxHp_ *= 3.2f;
    hp_ = maxHp_;
    speed_ *= 1.15f;
    shieldMax_ = maxHp_ * 0.25f;
    shield_ = shieldMax_;
    summonTimer_ = 3.0f;
    attackTimer_ = 4.0f;  // 小 BOSS 也会间歇性攻击附近塔
}

void Monster::reduceMaxHp(float amount) {
    if (amount <= 0.0f) return;
    maxHp_ = std::max(1.0f, maxHp_ - amount);
    hp_ = maxHp_;
}

void Monster::takeDamage(float amount) {
    if (!alive()) return;
    float incoming = std::max(0.0f, amount);
    if (shield_ > 0.0f) {
        const float absorbed = std::min(shield_, incoming);
        shield_ -= absorbed;
        incoming -= absorbed;
        shieldFlash_ = 0.28f;
    }
    hp_ -= incoming;
    flash_ = 0.18f;
    if (hp_ <= 0.0f) {
        hp_ = 0.0f;
        dead_ = true;
    }
}

void Monster::applySlow(float percent, float duration) {
    if (!alive() || duration <= 0.0f) return;
    percent *= (1.0f - stats().slowResist);
    if (percent <= 0.001f) return;
    // 取更强的减速；如果新的更弱，只延长一点时间，避免叠成永久定身。
    if (percent >= slowPercent_ - 0.001f) {
        slowPercent_ = std::min(0.85f, percent);
        slowTimer_ = std::max(slowTimer_, duration);
    } else {
        slowTimer_ = std::max(slowTimer_, duration * 0.55f);
    }
}

void Monster::applyStun(float duration) {
    if (!alive() || duration <= 0.0f) return;
    const float actual = duration * (1.0f - stats().stunResist);
    stunTimer_ = std::max(stunTimer_, actual);
}

void Monster::applyPostStunSlow(float percent, float duration) {
    if (!alive() || duration <= 0.0f) return;
    percent *= (1.0f - stats().slowResist);
    if (percent <= 0.001f) return;
    percent = std::min(0.85f, percent);

    // 还在眩晕：先记下，等眩晕结束再挂到独立的后减速槽位。
    if (stunTimer_ > 0.001f) {
        if (percent >= pendingPostSlowPercent_ - 0.001f) {
            pendingPostSlowPercent_ = percent;
            pendingPostSlowDuration_ = std::max(pendingPostSlowDuration_,
                                                duration);
        } else {
            pendingPostSlowDuration_ = std::max(pendingPostSlowDuration_,
                                                duration * 0.55f);
        }
        pendingPostSlowDelay_ = std::max(pendingPostSlowDelay_, stunTimer_);
        return;
    }

    postSlowPercent_ = std::max(postSlowPercent_, percent);
    postSlowTimer_ = std::max(postSlowTimer_, duration);
}

void Monster::cleanse() {
    if (!alive()) return;
    slowPercent_ = 0.0f;
    slowTimer_ = 0.0f;
    postSlowPercent_ = 0.0f;
    postSlowTimer_ = 0.0f;
    pendingPostSlowPercent_ = 0.0f;
    pendingPostSlowDuration_ = 0.0f;
    pendingPostSlowDelay_ = 0.0f;
    stunTimer_ = 0.0f;
    purgeFlash_ = 0.65f;
}

void Monster::tickStatus(float dt) {
    if (slowTimer_ > 0.0f) {
        slowTimer_ -= dt;
        if (slowTimer_ <= 0.0f) {
            slowTimer_ = 0.0f;
            slowPercent_ = 0.0f;
        }
    }
    if (pendingPostSlowDelay_ > 0.0f) {
        pendingPostSlowDelay_ -= dt;
        if (pendingPostSlowDelay_ <= 0.0f) {
            pendingPostSlowDelay_ = 0.0f;
            postSlowPercent_ =
                std::max(postSlowPercent_, pendingPostSlowPercent_);
            postSlowTimer_ =
                std::max(postSlowTimer_, pendingPostSlowDuration_);
            pendingPostSlowPercent_ = 0.0f;
            pendingPostSlowDuration_ = 0.0f;
        }
    }
    if (postSlowTimer_ > 0.0f) {
        postSlowTimer_ -= dt;
        if (postSlowTimer_ <= 0.0f) {
            postSlowTimer_ = 0.0f;
            postSlowPercent_ = 0.0f;
        }
    }
    if (stunTimer_ > 0.0f) {
        stunTimer_ = std::max(0.0f, stunTimer_ - dt);
    }
    if (shieldFlash_ > 0.0f) {
        shieldFlash_ = std::max(0.0f, shieldFlash_ - dt);
    }
    if (spawnTimer_ > 0.0f) {
        spawnTimer_ = std::max(0.0f, spawnTimer_ - dt);
    }
    if (summonTimer_ > 0.0f) {
        summonTimer_ = std::max(0.0f, summonTimer_ - dt);
    }

    // 挂科 BOSS 血量降到 40% 以下后狂暴：速度提升、泄漏伤害 +6，并持续红脉冲。
    if (isBoss()) {
        enragePulse_ += dt;
        if (!enraged_ && hpRatio() <= 0.40f) {
            enraged_ = true;
            speed_ *= 1.35f;
            enragePulse_ = 0.0f;
        }
    }
}

void Monster::tickVisual(float dt) {
    if (flash_ > 0.0f) flash_ = std::max(0.0f, flash_ - dt * 4.5f);
    if (purgeFlash_ > 0.0f) purgeFlash_ = std::max(0.0f, purgeFlash_ - dt);
}

} // namespace cwd
