// =============================================================================
//  MonsterManager.cpp  ·  移动、失忆净化、BOSS 拆塔、死亡/泄漏结算
// =============================================================================
#include "MonsterManager.h"

#include "Effects.h"
#include "../core/Theme.h"
#include "../tower/TowerCatalog.h"
#include "../tower/TowerManager.h"
#include "../ui/GameState.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cwd {
namespace {

float distSq(const Vec2& a, const Vec2& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

} // namespace

void MonsterManager::reset() {
    monsters_.clear();
    nextId_ = 1;
    level_ = 1;
    time_ = 0.0f;
    invisibleSpawnFraction_ = 0.0f;
    bossEnrageAnnounced_ = false;
    bossSummoned_ = false;
}

int MonsterManager::spawn(MonsterKind kind, float hpScale, float speedScale,
                          int route, bool miniBoss) {
    if (static_cast<int>(monsters_.size()) >= config::kMaxMonsters) {
        return -1;
    }
    const int id = nextId_++;

    // 随波次“全面升级”：基础属性再乘一个全局成长系数。
    const float globalHp = config::waveHpScale(level_);
    const float globalSpeed = config::waveSpeedScale(level_);
    monsters_.emplace_back(id, kind, hpScale * globalHp,
                           speedScale * globalSpeed, route);

    // 前期（第 1 天）出场的大 BOSS 血量下调 2000；第 2 天起恢复正常。
    if (kind == MonsterKind::Boss && !miniBoss &&
        level_ <= config::kWavesPerDay) {
        monsters_.back().reduceMaxHp(config::kEarlyBossHpCut);
    }

    if (miniBoss) {
        monsters_.back().promoteMiniBoss();
    } else if (kind != MonsterKind::Boss && id >= 5 && id % 5 == 0) {
        // 每 5 只普通怪出现一只“补考精英”：更厚、更快、带一层护盾。
        monsters_.back().promoteElite();
    }

    // 抄袭作弊：事件在开波瞬间触发，此时还没有怪；因此对后续刷出的
    // 非 BOSS 怪物继续按同一比例判定隐身。
    if (invisibleSpawnFraction_ > 0.0f && kind != MonsterKind::Boss &&
        Renderer::noise01(id, 7, 3) < invisibleSpawnFraction_) {
        monsters_.back().setInvisible(true);
    }
    return id;
}

float MonsterManager::drowsyFactor(const Vec2& p) const {
    float best = 1.0f;
    for (const auto& m : monsters_) {
        if (!m.alive()) continue;
        const bool sleepy = m.kind() == MonsterKind::Sleepy;
        if (!sleepy && !m.isBoss()) continue;

        // 小 BOSS / 大 BOSS 的瞌睡光环更强、范围更大。
        const float range = m.isBoss()      ? config::kCell * 2.6f
                            : m.miniBoss() ? config::kCell * 3.2f
                                           : config::kCell * 2.6f;
        const float floor = m.isBoss()      ? 0.72f
                            : m.miniBoss() ? 0.45f
                                           : 0.55f;
        const float d = distance(m.position(), p);
        if (d >= range) continue;
        const float f = floor + (1.0f - floor) * (d / range);
        best = std::min(best, f);
    }
    return best;
}

void MonsterManager::markInvisibleRandom(float fraction) {
    for (auto& m : monsters_) {
        if (!m.alive() || m.isBoss()) continue;
        if (Renderer::noise01(m.id(), 7, 3) < fraction) {
            m.setInvisible(true);
        }
    }
}

int MonsterManager::spawnSubstituteBoss(int route) {
    if (static_cast<int>(monsters_.size()) >= config::kMaxMonsters) return -1;
    const int id = nextId_++;
    const float globalHp = config::waveHpScale(level_);
    const float globalSpeed = config::waveSpeedScale(level_);
    // 1.8 倍血量（再乘波次成长），击杀后掉落一座高级塔。
    monsters_.emplace_back(id, MonsterKind::Boss, 1.8f * globalHp,
                           globalSpeed, route);
    monsters_.back().setDropTower(true);
    return id;
}

void MonsterManager::update(float dt, Map& map, GameState& state,
                            Effects& effects, TowerManager& towers) {
    time_ += dt;
    updateForgetful(dt, effects);
    updateMiniBoss(dt, map, state, effects, towers);
    updateBoss(dt, map, state, effects, towers);
    updateMovement(dt, map, state, effects);
    syncBossState(state);

    monsters_.erase(
        std::remove_if(monsters_.begin(), monsters_.end(),
                       [](const Monster& m) { return m.dead() || m.leaked(); }),
        monsters_.end());
}

void MonsterManager::updateMovement(float dt, Map& map, GameState& state,
                                    Effects& effects) {
    for (auto& monster : monsters_) {
        if (!monster.alive()) continue;
        monster.tickStatus(dt);
        monster.tickVisual(dt);

        const int route = monster.route();
        const float total = std::max(1.0f, map.pathLength(route));
        // 地形影响：减速带 / 加速带改变当前格子的移动速度。
        const float terrain = map.terrainSpeedFactor(map.cellFromPoint(monster.position()));
        const float speed = monster.currentSpeed() * terrain * state.speedMult;
        monster.setPathDistance(monster.pathDistance() + speed * dt);
        monster.setPathProgress(
            std::clamp(monster.pathDistance() / total, 0.0f, 1.0f));

        if (monster.pathDistance() >= total) {
            monster.markLeaked();
            onLeaked(monster, state, effects);
            continue;
        }

        const Vec2 pos = map.pointAtDistance(route, monster.pathDistance());
        monster.setPosition(pos);
    }
}

void MonsterManager::updateForgetful(float dt, Effects& effects) {
    for (auto& monster : monsters_) {
        if (!monster.alive()) continue;
        const bool forgetful = monster.kind() == MonsterKind::Forgetful;
        if (!forgetful && !monster.isBoss()) continue;

        monster.setCleanseTimer(monster.cleanseTimer() - dt);
        if (monster.cleanseTimer() > 0.0f) continue;

        // 大 BOSS 也会周期净化；带净化能力的失忆小 BOSS 半径更大、间隔更短。
        monster.setCleanseTimer(monster.isBoss()      ? 4.0f
                                : monster.miniBoss() ? 2.4f
                                                     : 2.8f);
        const float radius = monster.isBoss()      ? config::kCell * 3.0f
                             : monster.miniBoss() ? config::kCell * 4.0f
                                                  : config::kCell * 3.0f;

        // 净化光环：清空范围内所有怪的减速 / 眩晕，是团队的“解控奶妈”。
        int purged = 0;
        for (auto& other : monsters_) {
            if (!other.alive()) continue;
            if (distance(other.position(), monster.position()) > radius) {
                continue;
            }
            if (other.hasDebuff()) {
                other.cleanse();
                ++purged;
            }
        }

        effects.ring(monster.position(), 8.0f, radius,
                     withAlpha(monster.stats().color, 0.55f), 0.5f, 1.6f);
        const std::wstring tag =
            purged > 0 ? monster.glyph() + L" · 净化" : monster.glyph();
        effects.floatingText({monster.position().x,
                              monster.position().y - 26.0f},
                             tag, monster.stats().color, 12.0f, 18.0f);
    }
}

void MonsterManager::updateMiniBoss(float dt, Map& map, GameState& state,
                                    Effects& effects, TowerManager& towers) {
    struct Summon {
        Vec2 at{};
        float pathDistance = 0.0f;
        int route = 0;
        std::uint32_t color = 0xFFFFFFFF;
    };
    std::vector<Summon> summons;

    for (auto& monster : monsters_) {
        if (!monster.alive() || !monster.miniBoss()) continue;

        // 所有小 BOSS 都会间歇性攻击附近塔。
        monster.setAttackTimer(monster.attackTimer() - dt);
        if (monster.attackTimer() <= 0.0f) {
            monster.setAttackTimer(5.0f);
            miniBossAttack(monster, map, state, effects, towers);
        }

        // 拖延领主：额外周期性召唤拖延怪。
        if (monster.kind() != MonsterKind::Procrastinator) continue;
        monster.setSummonTimer(monster.summonTimer() - dt);
        if (monster.summonTimer() > 0.0f) continue;
        monster.setSummonTimer(6.0f);
        summons.push_back({monster.position(), monster.pathDistance(),
                           monster.route(), monster.stats().color});
    }

    // 先结束遍历再 spawn，避免 vector 失效（与 BOSS 召唤同理）。
    for (const auto& s : summons) {
        for (int i = 0; i < 3; ++i) {
            const int id = spawn(MonsterKind::Procrastinator, 1.0f, 1.0f,
                                 s.route);
            if (id < 0) break;
            if (Monster* add = find(id)) {
                add->setPathDistance(
                    std::max(0.0f, s.pathDistance - 30.0f - i * 26.0f));
            }
        }
        effects.ring(s.at, 12.0f, 150.0f, withAlpha(s.color, 0.7f), 0.6f, 3.0f);
        effects.floatingText({s.at.x, s.at.y - 46.0f}, L"拖延召唤", s.color,
                             14.0f, 26.0f);
    }
}

void MonsterManager::miniBossAttack(Monster& monster, Map& map,
                                    GameState& state, Effects& effects,
                                    TowerManager& towers) {
    // 攻击范围内最近的塔。
    Tower* target = nullptr;
    float best = 100000.0f;
    for (const auto& item : towers.towers()) {
        if (!item || !item->alive()) continue;
        const float d = distance(monster.position(), item->center(map));
        if (d < 160.0f && d < best) {
            best = d;
            target = item.get();
        }
    }
    if (!target) return;

    const Vec2 tp = target->center(map);
    effects.ring(monster.position(), 10.0f, 150.0f,
                 withAlpha(monster.stats().color, 0.75f), 0.5f, 3.0f);
    effects.beam(monster.position(), tp,
                 withAlpha(monster.stats().color, 0.9f), 3.0f, 0.3f);
    effects.floatingText({monster.position().x,
                          monster.position().y - 40.0f},
                         L"冲击", theme::kRedDeep, 13.0f, 24.0f);
    const int damage = 36 + state.waveNo * 5;
    towers.damageTowerAt(map, target->cell(), damage, state, effects);
}

void MonsterManager::updateBoss(float dt, Map& map, GameState& state,
                                Effects& effects, TowerManager& towers) {
    bool summonAdds = false;
    Vec2 summonAt{};
    float summonDistance = 0.0f;
    int summonRoute = 0;

    for (auto& monster : monsters_) {
        if (!monster.alive() || !monster.isBoss()) continue;

        monster.setAttackTimer(monster.attackTimer() - dt);
        if (monster.enraged() && !bossEnrageAnnounced_) {
            bossEnrageAnnounced_ = true;
            effects.ring(monster.position(), 20.0f, 240.0f,
                         withAlpha(theme::kRed, 0.9f), 0.8f, 4.0f);
            effects.screenShake(9.0f, 0.7f);
            state.showBanner(L"挂科 BOSS · 狂暴", 2.6f);
            state.toast(L"BOSS 血量降到 40%，速度提升、泄漏伤害增加！", 3.0f);
        }
        if (!bossSummoned_ && monster.hpRatio() <= 0.62f) {
            bossSummoned_ = true;
            summonAdds = true;
            summonAt = monster.position();
            summonDistance = monster.pathDistance();
            summonRoute = monster.route();
        }
        if (monster.attackTimer() <= 0.0f) {
            bossAttack(monster, map, state, effects, towers);
            monster.setAttackTimer(6.0f);
        }
    }

    // 62% 血线召唤两只“补考拖延怪”。先结束遍历再 spawn，避免 vector 失效。
    if (summonAdds) {
        effects.ring(summonAt, 30.0f, 180.0f,
                     withAlpha(theme::kPurple, 0.85f), 0.7f, 3.0f);
        effects.floatingText({summonAt.x, summonAt.y - 54.0f},
                             L"补考大军", theme::kInk, 16.0f, 32.0f);
        state.showBanner(L"补考大军抵达", 2.2f);
        for (int i = 0; i < 2; ++i) {
            const int id = spawn(MonsterKind::Procrastinator, 1.15f, 1.0f,
                                 summonRoute);
            if (id < 0) break;
            if (Monster* add = find(id)) {
                add->setPathDistance(std::max(0.0f, summonDistance - 34.0f -
                                                       static_cast<float>(i) * 30.0f));
            }
        }
    }
}

void MonsterManager::bossAttack(Monster& monster, Map& map, GameState& state,
                                Effects& effects, TowerManager& towers) {
    monster.registerAttack();

    // 每第三次攻击：挂科冲击波，惩罚围在 BOSS 身边的塔群。
    if (monster.attackCount() % 3 == 0) {
        effects.ring(monster.position(), 24.0f, 230.0f,
                     withAlpha(theme::kRed, 0.9f), 0.6f, 4.0f);
        effects.screenShake(6.5f, 0.45f);
        state.toast(L"挂科冲击波：周围塔受到范围伤害！", 2.2f);
        const int waveDamage = 34 + state.waveNo * 6;
        for (const auto& item : towers.towers()) {
            if (!item || !item->alive()) continue;
            if (distance(monster.position(), item->center(map)) <= 230.0f) {
                towers.damageTowerAt(map, item->cell(), waveDamage, state,
                                     effects);
            }
        }
    }

    // 已删除嘲讽：BOSS 直接攻击离自己最近的塔（体测塔靠高血 + 减伤光环抗线）。
    Tower* target = nullptr;
    float bestNear = 100000.0f;
    for (const auto& item : towers.towers()) {
        if (!item || !item->alive()) continue;
        const float d = distance(monster.position(), item->center(map));
        if (d < 190.0f && d < bestNear) {
            bestNear = d;
            target = item.get();
        }
    }

    if (!target) {
        effects.ring(monster.position(), 14.0f, 90.0f,
                     withAlpha(monster.stats().color, 0.5f), 0.35f, 2.0f);
        return;
    }

    const Vec2 towerPos = target->center(map);

    effects.ring(monster.position(), 18.0f, 190.0f,
                 withAlpha(monster.stats().color, 0.85f), 0.55f, 3.0f);
    effects.beam(monster.position(), towerPos,
                 withAlpha(monster.stats().color, 0.9f), 4.0f, 0.32f);
    effects.floatingText({monster.position().x, monster.position().y - 42.0f},
                         L"挂科冲击", theme::kRedDeep, 14.0f, 26.0f);
    effects.screenShake(4.5f, 0.35f);

    const int damage = 70 + state.waveNo * 9;
    towers.damageTowerAt(map, target->cell(), damage, state, effects);
}

void MonsterManager::syncBossState(GameState& state) const {
    state.bossAlive = false;
    state.bossHp = 0.0f;
    state.bossMaxHp = 0.0f;
    for (const auto& monster : monsters_) {
        if (monster.alive() && monster.isBoss()) {
            state.bossAlive = true;
            state.bossHp = monster.hp();
            state.bossMaxHp = monster.maxHp();
            return;
        }
    }
}

void MonsterManager::onKilled(Monster& monster, GameState& state,
                              Effects& effects) {
    if (state.focusTargetId == monster.id()) state.focusTargetId = -1;
    state.kills += 1;
    state.points += static_cast<int>(std::lround(monster.bounty() * state.goldMult));
    state.score += monster.bounty() * 3;
    if (monster.elite()) state.eliteKills += 1;
    if (monster.isBoss()) state.bossKills += 1;
    if (monster.dropTower()) {
        ++state.dropTowerPending;  // 替考风波：变异 BOSS 掉落一座高级塔
    }

    effects.ring(monster.position(), 6.0f, monster.radius() * 2.6f,
                 withAlpha(monster.stats().color, 0.8f), 0.35f, 1.8f);
    effects.burst(monster.position(), monster.stats().color,
                  monster.isBoss() ? 34 : 8, monster.isBoss() ? 190.0f : 80.0f);

    if (monster.isBoss()) {
        effects.screenShake(7.0f, 0.6f);
        state.showBanner(L"挂科 BOSS 已被击退", 3.0f);
        state.toast(L"BOSS 倒下，答卷保住了！", 2.6f);
    }
}

void MonsterManager::onLeaked(Monster& monster, GameState& state,
                              Effects& effects) {
    if (state.focusTargetId == monster.id()) state.focusTargetId = -1;
    const int damage = monster.leakDamage();
    state.hp = std::max(0, state.hp - damage);
    const Vec2 end = monster.position();

    effects.ring(end, 10.0f, 64.0f, withAlpha(theme::kRed, 0.9f), 0.55f, 3.0f);
    effects.burst(end, theme::kRed, 16, 110.0f);
    effects.floatingText({end.x, end.y - 24.0f}, L"-" + std::to_wstring(damage),
                         theme::kRedDeep, 18.0f, 38.0f);
    effects.screenShake(damage >= 10 ? 5.0f : 2.0f, 0.3f);
    state.toast(L"答卷被撕掉 " + std::to_wstring(damage) + L" 点耐久！", 1.8f);
}

int MonsterManager::aliveCount() const {
    int count = 0;
    for (const auto& monster : monsters_) {
        if (monster.alive()) ++count;
    }
    return count;
}

bool MonsterManager::bossAlive() const {
    for (const auto& monster : monsters_) {
        if (monster.alive() && monster.isBoss()) return true;
    }
    return false;
}

const Monster* MonsterManager::boss() const {
    for (const auto& monster : monsters_) {
        if (monster.alive() && monster.isBoss()) return &monster;
    }
    return nullptr;
}

Monster* MonsterManager::find(int id) {
    for (auto& monster : monsters_) {
        if (monster.id() == id) return &monster;
    }
    return nullptr;
}

const Monster* MonsterManager::find(int id) const {
    for (const auto& monster : monsters_) {
        if (monster.id() == id) return &monster;
    }
    return nullptr;
}

const Monster* MonsterManager::monsterAt(const Vec2& point,
                                         float extraRadius) const {
    const Monster* best = nullptr;
    float bestProgress = -1.0f;
    for (const auto& monster : monsters_) {
        if (!monster.alive()) continue;
        const float r = monster.radius() + extraRadius;
        if (distSq(monster.position(), point) <= r * r) {
            if (monster.pathProgress() > bestProgress) {
                bestProgress = monster.pathProgress();
                best = &monster;
            }
        }
    }
    return best;
}

const Monster* MonsterManager::bestTargetInRange(const Vec2& center,
                                                 float rangePx) const {
    const Monster* best = nullptr;
    float bestProgress = -1.0f;
    float bestDist = 1e9f;
    const float range2 = rangePx * rangePx;

    for (const auto& monster : monsters_) {
        if (!monster.alive()) continue;
        const float d2 = distSq(monster.position(), center);
        if (d2 > range2) continue;

        // 优先打“最靠近终点”的怪，避免只打最近而漏怪。
        if (monster.pathProgress() > bestProgress + 0.0001f ||
            (std::abs(monster.pathProgress() - bestProgress) < 0.0001f &&
             d2 < bestDist)) {
            bestProgress = monster.pathProgress();
            bestDist = d2;
            best = &monster;
        }
    }
    return best;
}

void MonsterManager::damage(int id, float amount, TowerKind source,
                            bool critical, Effects& effects,
                            GameState& state) {
    Monster* monster = find(id);
    if (!monster || !monster->alive()) return;

    const float before = monster->hp() + monster->shield();
    monster->takeDamage(amount);
    state.damageDealt += std::min(before, amount);
    effects.damageNumber({monster->position().x,
                          monster->position().y - monster->radius() * 0.4f},
                         static_cast<int>(std::lround(amount)), critical);
    if (monster->dead()) {
        onKilled(*monster, state, effects);
    } else {
        effects.impact(monster->position(), withAlpha(towerColor(source), 0.8f),
                       monster->radius() * 0.8f);
    }
}

void MonsterManager::damageArea(const Vec2& center, float radius, float amount,
                                TowerKind source, int primaryId, bool critical,
                                Effects& effects, GameState& state) {
    const float r2 = radius * radius;
    for (auto& monster : monsters_) {
        if (!monster.alive()) continue;
        const bool isPrimary = monster.id() == primaryId;
        if (!isPrimary && distSq(monster.position(), center) > r2) continue;

        const float before = monster.hp() + monster.shield();
        monster.takeDamage(amount);
        state.damageDealt += std::min(before, amount);
        effects.damageNumber(
            {monster.position().x, monster.position().y - monster.radius() * 0.4f},
            static_cast<int>(std::lround(amount)), critical && isPrimary);
        // 抄袭作弊：题塔 AOE 能显形隐身怪。
        if (source == TowerKind::Question || source == TowerKind::RealQuestion) {
            monster.setInvisible(false);
        }
        if (monster.dead()) {
            onKilled(monster, state, effects);
        }
    }
    effects.ring(center, radius * 0.25f, radius,
                 withAlpha(towerColor(source), 0.7f), 0.3f, 2.0f);
}

void MonsterManager::applySlow(int id, float percent, float duration) {
    if (Monster* monster = find(id)) {
        monster->applySlow(percent, duration);
        monster->setInvisible(false);  // 抄袭作弊：减速显形
    }
}

void MonsterManager::applySlowArea(const Vec2& center, float radius,
                                   float percent, float duration) {
    const float r2 = radius * radius;
    for (auto& monster : monsters_) {
        if (!monster.alive()) continue;
        if (distSq(monster.position(), center) <= r2) {
            monster.applySlow(percent, duration);
            monster.setInvisible(false);
        }
    }
}

void MonsterManager::applyStun(int id, float duration) {
    if (Monster* monster = find(id)) {
        monster->applyStun(duration);
    }
}

void MonsterManager::stunArea(const Vec2& center, float radius, float duration) {
    const float r2 = radius * radius;
    for (auto& monster : monsters_) {
        if (!monster.alive()) continue;
        if (distSq(monster.position(), center) <= r2) {
            monster.applyStun(duration);
        }
    }
}

void MonsterManager::applyPostStunSlow(int id, float percent,
                                       float duration) {
    if (Monster* monster = find(id)) {
        monster->applyPostStunSlow(percent, duration);
    }
}

void MonsterManager::postStunSlowArea(const Vec2& center, float radius,
                                      float percent, float duration) {
    const float r2 = radius * radius;
    for (auto& monster : monsters_) {
        if (!monster.alive()) continue;
        if (distSq(monster.position(), center) <= r2) {
            monster.applyPostStunSlow(percent, duration);
        }
    }
}

} // namespace cwd
