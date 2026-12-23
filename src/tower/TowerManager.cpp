// =============================================================================
//  TowerManager.cpp  ·  建造、合体、光环、索敌、弹道结算
//  ---------------------------------------------------------------------------
//  关键规则（答辩可讲）：
//      · 索敌选“路径进度最大”的怪，而不是最近的怪，能显著减少漏怪；
//      · 光环先算倍率，再乘学科克制，最终伤害 = 基础 × 光环 × 克制；
//      · 合体不花钱，但两座塔必须四邻且配方命中，合体后占格不变；
//      · 目标提前死亡时，弹道飞向最后记录位置，不会凭空消失。
// =============================================================================
#include "TowerManager.h"

#include "TowerCatalog.h"
#include "../core/Sound.h"
#include "../core/Theme.h"
#include "../monster/Effects.h"
#include "../monster/MonsterManager.h"
#include "../ui/GameState.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace cwd {
namespace {

float projectileSpeed(TowerKind kind) {
    switch (kind) {
        case TowerKind::Code:         return 780.0f;
        case TowerKind::Program:      return 920.0f;
        case TowerKind::Math:         return 560.0f;
        case TowerKind::English:      return 470.0f;
        case TowerKind::Translation:  return 540.0f;
        case TowerKind::Question:     return 410.0f;
        case TowerKind::RealQuestion: return 430.0f;
        case TowerKind::Physique:     return 390.0f;
        case TowerKind::Fitness:      return 360.0f;
        default:                      return 500.0f;
    }
}

} // namespace
//重开一局清空上一局所有塔
void TowerManager::reset(Map& map) {
    for (const auto& tower : towers_) {
        if (tower) map.occupy(tower->cell(), false);
    }
    towers_.clear();
    projectiles_.clear();
    beams_.clear();
    nextId_ = 1;
    inspirationAccum_ = 0.0f;
    time_ = 0.0f;
}
//使用到智能指针生成函数make_unique(类似new，但会自动释放堆空间内存)
Tower* TowerManager::addTower(Map& map, TowerKind kind, const Cell& cell) {
    towers_.push_back(std::make_unique<Tower>(nextId_++, kind, cell));
    Tower* tower = towers_.back().get();
    map.occupy(cell, true);
    return tower;
}

bool TowerManager::place(Map& map, const Cell& cell, TowerKind kind,
                         GameState& state, Effects& effects) {
    if (!isBaseTower(kind)) {
        state.toast(L"合体塔不能直接建造，请先放两座基础塔");
        return false;
    }
    if (!map.inBounds(cell)) return false;
    if (map.occupied(cell)) {
        state.toast(L"这个格子已经有塔了");
        return false;
    }
    if (!map.canBuild(cell)) {
        state.toast(L"道路和答卷格不能建造");
        return false;
    }
    if (count() >= config::kMaxTowers) {
        state.toast(L"塔位已达上限");
        return false;
    }
    //不能放塔的情况全排除
    const int cost = towerCost(kind);
    if (state.points < cost) {
        state.toast(L"灵感不足：需要 " + std::to_wstring(cost) +
            L"，当前 " + std::to_wstring(state.points));
        return false;
    }//放塔花费

    state.points -= cost;
    Tower* tower = addTower(map, kind, cell);
    tower->onMergeBirth();
    state.built += 1;
    state.selectedCell = cell;
    state.buildKind = kind; // 保持建造模式，方便连续放同类塔

    const Vec2 pos = tower->center(map);//取像素中心作为特效中心
    effects.ring(pos, 6.0f, config::kCell * 0.74f,
                 withAlpha(towerColor(kind), 0.8f), 0.45f, 2.0f);//放塔后的光晕特效
    effects.burst(pos, towerColor(kind), 8, 70.0f);//光晕扩散特效
    effects.floatingText({pos.x, pos.y - 26.0f}, L"-" + std::to_wstring(cost),
                         theme::kInkSoft, 11.0f, 22.0f);//字符飘动特效
    sound::placeTower();//放塔声音
    return true;
}

bool TowerManager::sell(Map& map, const Cell& cell, GameState& state,
                        Effects& effects) {
    Tower* tower = find(cell);
    if (!tower) return false;

    const int refund = static_cast<int>(tower->sellValue() * 0.6f);//铲塔返回灵感数
    const Vec2 pos = tower->center(map);
    const std::wstring name = tower->name();
    state.points += refund;
    state.selectedCell = {-1, -1};
    removeTowerAt(cell, map, true);//原有塔移除
    //产塔特效
    effects.ring(pos, 5.0f, 42.0f, 0xC08F7A55, 0.35f, 1.5f);
    effects.burst(pos, theme::kInkFaint, 5, 45.0f);
    effects.floatingText({pos.x, pos.y - 22.0f}, L"+" + std::to_wstring(refund),
                         theme::kGoldDeep, 12.0f, 24.0f);
    state.toast(L"已拆除 " + name + L"，返还 " + std::to_wstring(refund) +
                L" 灵感");
    sound::sellTower();
    return true;
}

bool TowerManager::upgrade(Map& map, const Cell& cell, GameState& state,
                           Effects& effects) {//排除无法升级的情况
    Tower* tower = find(cell);
    if (!tower) return false;
    if (!tower->isMerged()) {
        state.toast(L"只有合体塔可以升级");
        return false;
    }
    if (!tower->canUpgrade()) {
        state.toast(L"这座塔已经满级");
        return false;
    }

    const int cost = tower->upgradeCost();
    if (state.points < cost) {
        state.toast(L"灵感不足：升级需要 " + std::to_wstring(cost) +
                    L"，当前 " + std::to_wstring(state.points));
        return false;
    }

    state.points -= cost;
    tower->addInvestment(cost);
    const int newLevel = tower->level() + 1;
    tower->upgrade();
    const Vec2 pos = tower->center(map);

    effects.ring(pos, 8.0f, config::kCell * 0.95f,
                 withAlpha(theme::kGold, 0.9f), 0.55f, 2.6f);
    effects.burst(pos, theme::kGold, 14, 95.0f);
    effects.floatingText({pos.x, pos.y - 30.0f},
                         L"Lv." + std::to_wstring(newLevel) + L" 升级",
                         theme::kGoldDeep, 13.0f, 26.0f);
    state.toast(tower->name() + L" 升到 Lv." + std::to_wstring(newLevel));
    sound::merge();
    return true;
}

//游戏核心机制：塔的合体
bool TowerManager::canMerge(const Cell& a, const Cell& b) const {
    if (!a.valid() || !b.valid() || !adjacent(a, b)) return false;//valid()仅仅判断塔坐标是否为负
    const Tower* first = find(a);
    const Tower* second = find(b);
    if (!first || !second || !first->alive() || !second->alive()) return false;//缩小查找范围，要求在9*16地图中且均存活
    if (first->level() > 1 || second->level() > 1) return false;
    TowerKind result = TowerKind::None;
    return findMerge(first->kind(), second->kind(), result);
}

bool TowerManager::tryMerge(Map& map, const Cell& a, const Cell& b,
                            GameState& state, Effects& effects) {
    if (!a.valid() || !b.valid()) return false;
    if (!adjacent(a, b)) {
        state.toast(L"合体需要两个四邻的格子");
        return false;
    }

    Tower* first = find(a);
    Tower* second = find(b);
    if (!first || !second) {
        state.toast(L"请在两个相邻的塔之间合体");
        return false;
    }//基础塔不能升级，这个函数暂时冗余
    if (first->level() > 1 || second->level() > 1) {
        state.toast(L"已升级的塔不能参与合体，升级投入会损失");
        return false;
    }

    TowerKind result = TowerKind::None;
    const MergeRecipe* recipe = nullptr;
    if (!findMerge(first->kind(), second->kind(), result, &recipe)) {
        state.toast(L"这两个字没有合体配方");
        return false;
    }

    const Vec2 pos = map.cellCenter(a);
    const std::wstring formulaText =
        recipe ? recipeFormula(*recipe) : L"合体成功";
    state.score += 80 + state.waveNo * 5;
    state.merges += 1;

    removeTowerAt(a, map, true);
    removeTowerAt(b, map, true);
    Tower* merged = addTower(map, result, a);
    merged->onMergeBirth();
    state.selectedCell = a;
    state.buildKind = TowerKind::None;

    state.mergeBanner = formulaText + L"　合体成功";//合成提示词
    state.mergeBannerTimer = 2.8f;//提示词显示时长
    state.toast(L"获得 " + towerName(result));
    effects.mergeBurst(pos);
    effects.screenShake(2.2f, 0.22f);//屏幕震颤
    sound::merge();
    return true;
}

Tower* TowerManager::find(const Cell& cell) {
    for (auto& tower : towers_) {
        if (tower && tower->cell() == cell) return tower.get();//get()是unique_prt的一个成员函数，返回保留的原始指针
    }
    return nullptr;
}

const Tower* TowerManager::find(const Cell& cell) const {
    for (const auto& tower : towers_) {
        if (tower && tower->cell() == cell) return tower.get();
    }
    return nullptr;
}//重载

void TowerManager::removeTowerAt(const Cell& cell, Map& map,
                                 bool releaseCell) {
    const auto it = std::find_if(
        towers_.begin(), towers_.end(),
        [&cell](const std::unique_ptr<Tower>& tower) {
            return tower && tower->cell() == cell;
        });//lambda表达式设置查找条件
    if (it == towers_.end()) return;
    if (releaseCell) map.occupy(cell, false);//铲塔后将原有塔指针以及当前方格占有情况重置
    towers_.erase(it);
}
//增伤计算
float TowerManager::auraMultiplierFor(const Tower& tower, const Map& map) const {
    float bonus = 0.0f;
    const Vec2 center = tower.center(map);

    for (const auto& other : towers_) {
        if (!other || !other->alive() || !other->isAura()) continue;
        const auto& s = other->stats();
        if (s.globalAura) {
            bonus += s.auraBonus;
        } else if (distance(center, other->center(map)) <= s.rangeCells *
                                                               config::kCell) {
            bonus += s.auraBonus;
        }
    }
    return std::min(2.6f, 1.0f + bonus);
}

float TowerManager::defenseMultiplierFor(const Tower& tower,
                                         const Map& map) const {
    // 体测塔的减伤光环：周围塔受到的怪物伤害按比例降低，叠加后最多减到 60%。
    float reduction = 0.0f;
    const Vec2 center = tower.center(map);
    for (const auto& other : towers_) {
        if (!other || !other->alive() || !other->isDefenseAura()) continue;
        const auto& s = other->stats();
        if (distance(center, other->center(map)) <=
            s.defenseRangeCells * config::kCell) {
            reduction += s.defenseAura;
        }
    }
    return std::max(0.4f, 1.0f - reduction);
}
/*1. 算塔的射程（格 → 像素）
2. 如果射程小于等于 0，返回“没有目标”
3. 算塔中心的屏幕坐标
4. 在怪物列表里找射程内、最靠近终点的一只怪
5. 找到就返回它的 ID，没找到就返回 - 1*/
int TowerManager::bestTarget(const Tower& tower,
                             const MonsterManager& monsters) const {
    const float range = tower.stats().rangeCells * config::kCell;
    if (range <= 0.0f) return -1;//无效怪-1
    const Vec2 pos{
        config::kMapX + (tower.cell().c + 0.5f) * config::kCell,
        config::kMapY + (tower.cell().r + 0.5f) * config::kCell};//+0.5f就是以塔中心为参照
    const Monster* target = monsters.bestTargetInRange(pos, range);
    return target ? target->id() : -1;
}

int TowerManager::nearestTarget(const Tower& tower,
                                const MonsterManager& monsters,
                                int excludeId) const {
    const float range = tower.stats().rangeCells * config::kCell;
    const Vec2 center{
        config::kMapX + (tower.cell().c + 0.5f) * config::kCell,
        config::kMapY + (tower.cell().r + 0.5f) * config::kCell};

    int bestId = -1;
    float bestDistance = 1.0e30f;
    for (const auto& monster : monsters.monsters()) {
        if (!monster.alive() || monster.id() == excludeId) continue;
        const float d = distance(center, monster.position());
        if (d > range || d >= bestDistance) continue;
        bestDistance = d;
        bestId = monster.id();
    }
    return bestId;
}

int TowerManager::priorityTarget(const Tower& tower,
                                 const MonsterManager& monsters) const {
    // 题库/真题是全图塔，不受射程限制；优先级只决定“先打谁”。
    (void)tower;
    int bestId = -1;
    int bestRank = -1;
    float bestHp = -1.0f;
    float bestProgress = -1.0f;
    for (const auto& monster : monsters.monsters()) {
        if (!monster.alive()) continue;
        const int rank = monster.isBoss() ? 3 : (monster.miniBoss() ? 2 : 1);
        const float hp = monster.hp() + monster.shield();
        if (rank > bestRank ||
            (rank == bestRank &&
             (hp > bestHp + 0.01f ||
              (std::abs(hp - bestHp) <= 0.01f &&
               monster.pathProgress() > bestProgress)))) {
            bestRank = rank;
            bestHp = hp;
            bestProgress = monster.pathProgress();
            bestId = monster.id();
        }
    }
    return bestId;
}

std::vector<int> TowerManager::nearestTargets(const Tower& tower,
                                              const MonsterManager& monsters,
                                              int maxCount) const {
    const float range = tower.stats().rangeCells * config::kCell;
    const Vec2 center{
        config::kMapX + (tower.cell().c + 0.5f) * config::kCell,
        config::kMapY + (tower.cell().r + 0.5f) * config::kCell};

    std::vector<std::pair<float, int>> candidates;
    for (const auto& monster : monsters.monsters()) {
        if (!monster.alive()) continue;
        const float d = distance(center, monster.position());
        if (d <= range) candidates.push_back({d, monster.id()});
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    std::vector<int> result;
    result.reserve(std::min<int>(maxCount, static_cast<int>(candidates.size())));
    for (int i = 0; i < maxCount && i < static_cast<int>(candidates.size()); ++i) {
        result.push_back(candidates[i].second);
    }
    return result;
}
//所有索敌机制的汇总
void TowerManager::fire(Tower& tower, MonsterManager& monsters, const Map& map,
                        GameState& state, Effects& effects) {
    const auto& s = tower.stats();
    if (s.aura) return;
    // 功能塔（翻译=纯控制）也能发射弹道，只是伤害为 0；
    // 体/体测这种纯肉盾没有任何弹道效果，则不发射。
    const bool hasEffect = s.damage > 0.0f || s.percentMaxHp > 0.0f ||
                           s.slowPercent > 0.0f || s.stunDuration > 0.0f ||
                           s.splashCells > 0.0f;
    if (!hasEffect) return;

    int targetId = -1;
    // 题库 / 真题：全图自动索敌；优先 BOSS、小 BOSS，再打当前血量最多的怪。
    if (s.globalRange) {
        targetId = priorityTarget(tower, monsters);
    } else if (state.focusTargetId >= 0) {//瞄准镜手动锁敌
        const Monster* focused = monsters.find(state.focusTargetId);
        if (focused && focused->alive()) {
            const float range = s.rangeCells * config::kCell;//格子转像素
            if (distance(tower.center(map), focused->position()) <= range) {
                targetId = focused->id();
            }
        }
    }
    if (targetId < 0 && !s.globalRange) {
        targetId = bestTarget(tower, monsters);
    }
    if (targetId < 0) return;
    const Monster* target = monsters.find(targetId);
    if (!target || !target->alive()) return;

    tower.onAttack();
    tower.setCooldown(s.interval);

    if (s.chain) {//算法塔专属弹道
        fireBeam(tower, targetId, monsters, map, state, effects);
        return;
    }

    const float aura = auraMultiplierFor(tower, map);
    const float stageBonus = map.towerDamageBonus(tower.cell());  // 舞台 buff 格

    auto spawnProjectile = [&](int id, const Monster& victim, float damage) {
        Projectile p;
        p.kind = tower.kind();
        p.level = tower.level();
        p.targetId = id;
        p.targetPos = victim.position();
        if (tower.kind() == TowerKind::RealQuestion) {
            // 真题：导弹从目标头顶的空中落下，而非从塔飞出。
            p.fromSky = true;
            p.pos = {victim.position().x, victim.position().y - 360.0f};
            p.speed = 1500.0f;
        } else {
            p.pos = tower.center(map);
            p.speed = s.globalRange ? 900.0f : projectileSpeed(tower.kind());
        }
        p.prev = p.pos;
        p.damage = damage;
        p.percentMaxHp = s.percentMaxHp;
        p.splashDamageRatio = s.splashDamageRatio;
        p.splashPx = s.splashCells * config::kCell;
        p.slowPercent = s.slowPercent;
        p.slowDuration = s.slowDuration;
        p.stunDuration = s.stunDuration;
        p.postStunSlowPercent = s.postStunSlowPercent;
        p.postStunSlowDuration = s.postStunSlowDuration;
        p.slowWaveCells = s.slowWaveCells;
        p.stunWaveCells = s.stunWaveCells;
        p.critical = towerBonus(tower.kind(), victim.kind()) > 1.05f;
        p.maxLife = s.globalRange ? 6.0f : 2.4f;
        projectiles_.push_back(p);
    };

    auto damageAgainst = [&](const Monster& victim, float baseDamage) {
        const float bonus = towerBonus(tower.kind(), victim.kind());
        return baseDamage * aura * bonus * stageBonus;
    };

    if (tower.kind() == TowerKind::Program) {
        const int stacks = tower.programStacksFor(targetId);
        // 连续命中同一主目标：每层 +5 伤害，最多 5 层（+25）。
        const float primaryDamage = damageAgainst(
            *target, s.damage + 5.0f * static_cast<float>(stacks));

        // 先收集候选目标；但真正的“发数”固定为 programShots。
        // 目标不足时循环回主目标，保证单怪也能打出完整三连发/四连发/五连发/六连发。
        std::vector<int> targets;
        targets.push_back(targetId);
        for (int id : nearestTargets(tower, monsters, s.programShots)) {
            if (std::find(targets.begin(), targets.end(), id) != targets.end()) {
                continue;
            }
            targets.push_back(id);
        }

        for (int shot = 0; shot < s.programShots; ++shot) {
            const int victimId = targets[static_cast<std::size_t>(shot) %
                                         targets.size()];
            const Monster* victim = monsters.find(victimId);
            if (!victim || !victim->alive()) continue;
            const float damage =
                shot == 0 ? primaryDamage : damageAgainst(*victim, s.damage);
            spawnProjectile(victim->id(), *victim, damage);
        }
        tower.noteProgramAttack(targetId);
    } else {
        const float damage = damageAgainst(*target, s.damage);
        spawnProjectile(targetId, *target, damage);
    }

    // 塔口的细小后坐力粒子
    const Vec2 dir = (target->position() - tower.center(map)).normalized();
    const Vec2 muzzle = tower.center(map);
    effects.beam(muzzle + dir * 8.0f, muzzle + dir * 16.0f,
                 withAlpha(towerColor(tower.kind()), 0.55f), 1.5f, 0.05f);
    const std::uint32_t muzzleColor = towerColor(tower.kind());
    if (tower.kind() == TowerKind::Math) {
        // 高数塔：开火瞬间塔口闪一圈金色星环并迸出金粉。
        effects.ring(muzzle, 5.0f, 20.0f, withAlpha(theme::kGoldPale, 0.7f),
                     0.20f, 1.6f);
        effects.burst(muzzle, theme::kGold, 4, 55.0f);
    } else if (tower.kind() == TowerKind::Question) {
        // 题塔：塔口飘出几片碎纸屑。
        effects.burst(muzzle, mixColor(muzzleColor, 0xFFFFFFFF, 0.35f), 3,
                      46.0f);
    } else if (tower.kind() == TowerKind::RealQuestion) {
        effects.ring(muzzle, 5.0f, 18.0f, withAlpha(muzzleColor, 0.6f), 0.20f,
                     1.5f);
    } else {
        effects.ring(muzzle, 3.5f, 13.0f, withAlpha(muzzleColor, 0.5f), 0.14f,
                     1.3f);
    }
}

void TowerManager::fireBeam(Tower& tower, int primaryId,
                            MonsterManager& monsters, const Map& map,
                            GameState& state, Effects& effects) {
    const auto& s = tower.stats();
    const Monster* primary = monsters.find(primaryId);
    if (!primary || !primary->alive()) return;

    const float aura = auraMultiplierFor(tower, map);
    const Vec2 origin = tower.center(map);
    Vec2 previous = origin;
    std::vector<int> hitIds;

    // 算法塔蓄能光束：塔口迸出一圈金色光环与星芒。
    effects.ring(origin, 5.0f, 24.0f, withAlpha(theme::kGoldPale, 0.65f),
                 0.22f, 1.8f);
    effects.burst(origin, theme::kGold, 4, 60.0f);

    const Monster* current = primary;
    const int targetCount = std::clamp(s.penetrationTargets, 1, 4);
    for (int link = 0; link < targetCount && current; ++link) {
        const bool first = (link == 0);
        const float bonus = towerBonus(tower.kind(), current->kind());
        const float falloff = (link >= 0 && link < 4)
                                  ? s.penetrationRatios[link]
                                  : 0.0f;
        if (falloff <= 0.0f) break;
        const float damage = s.damage * aura * bonus * falloff *
                             map.towerDamageBonus(tower.cell());
        const bool critical = bonus > 1.05f;

        effects.beam(previous, current->position(),
                     withAlpha(towerColor(tower.kind()), 0.95f),
                     first ? 3.0f : 1.6f, 0.24f);
        effects.impact(current->position(), towerColor(tower.kind()),
                       current->radius() * 0.7f);
        effects.burst(current->position(), 0xFFFBE7B8,
                      first ? 5 : 3, first ? 90.0f : 60.0f);
        effects.subjectImpact(current->position(), tower.kind(),
                              towerColor(tower.kind()));
        monsters.damage(current->id(), damage, tower.kind(), critical, effects,
                        state);

        previous = current->position();
        hitIds.push_back(current->id());

        // 连锁：找离上一目标最近、且没被打过的怪
        const Monster* next = nullptr;
        float best = 150.0f;
        for (const auto& candidate : monsters.monsters()) {
            if (!candidate.alive()) continue;
            if (std::find(hitIds.begin(), hitIds.end(), candidate.id()) !=
                hitIds.end()) {
                continue;
            }
            const float d = distance(previous, candidate.position());
            if (d < best) {
                best = d;
                next = &candidate;
            }
        }
        current = next;
    }
}

void TowerManager::update(float dt, Map& map, MonsterManager& monsters,
                          GameState& state, Effects& effects) {
    time_ += dt;
    for (auto& tower : towers_) {
        if (!tower || !tower->alive()) continue;
        // 瞌睡怪的“困”光环会拖慢周围塔的攻速（冷却走得更慢）。
        const float drowsy = monsters.drowsyFactor(tower->center(map));
        tower->tickCooldown(dt * drowsy);
        tower->updateVisual(dt);

        if (tower->cooldown() > 0.0f || tower->isAura()) continue;
        fire(*tower, monsters, map, state, effects);
    }

    updateUtility(dt, map, monsters, state, effects);
    updateProjectiles(dt, monsters, state, effects);

    // 光束只保留 0.22 秒；Effects 已单独绘制，这里清掉占位数据即可。
    for (auto& beam : beams_) beam.life -= dt;
    beams_.erase(std::remove_if(beams_.begin(), beams_.end(),
                                [](const Beam& b) { return b.life <= 0.0f; }),
                 beams_.end());
}

void TowerManager::updateUtility(float dt, Map& map, MonsterManager& monsters,
                                 GameState& state, Effects& effects) {
    float pointsPerSecond = 0.0f;
    Vec2 generatorPos{};
    bool hasGenerator = false;

    for (auto& tower : towers_) {
        if (!tower || !tower->alive()) continue;
        const auto& s = tower->stats();

        if (s.generatesPoints) {
            pointsPerSecond += s.pointsPerSecond;
            if (!hasGenerator) {
                generatorPos = tower->center(map);
                hasGenerator = true;
            }
        }

        // 思政/综测塔：每秒为范围内受伤的塔回复耐久。
        if (s.healPerSecond > 0.0f) {
            tower->setUtilityTimer(tower->utilityTimer() + dt);
            if (tower->utilityTimer() >= 1.0f) {
                tower->setUtilityTimer(0.0f);
                const Vec2 pos = tower->center(map);
                const float radius = s.rangeCells * config::kCell;
                for (auto& other : towers_) {
                    if (!other || !other->alive()) continue;
                    if (other.get() == tower.get()) continue;
                    if (other->hp() >= other->maxHp()) continue;
                    if (distance(pos, other->center(map)) <= radius) {
                        float healAmount = s.healPerSecond;
                        const int upgradeCount = tower->level() - 1;
                        if (s.healMaxHpRatioPerLevel > 0.0f &&
                            upgradeCount > 0) {
                            healAmount +=
                                static_cast<float>(other->maxHp()) *
                                s.healMaxHpRatioPerLevel *
                                static_cast<float>(upgradeCount);
                        }
                        other->heal(static_cast<int>(std::lround(healAmount)));
                    }
                }
                // 思政/综测：金色思想涟漪，向四周扩散“思”字。
                effects.ring(pos, radius * 0.4f, radius,
                             withAlpha(theme::kGold, 0.5f), 0.8f, 2.2f);
                effects.ring(pos, radius * 0.2f, radius * 0.82f,
                             withAlpha(theme::kGoldPale, 0.35f), 0.55f, 1.4f);
                effects.burst(pos, theme::kGold, 5, 42.0f);
                effects.floatingText({pos.x, pos.y - 34.0f}, L"思",
                                     theme::kGoldDeep, 14.0f, 26.0f);
            }
        }

        // 体/体测塔：周期性给范围内塔套护盾（范围光波）。
        if (s.shieldPerWave > 0) {
            tower->setUtilityTimer(tower->utilityTimer() + dt);
            if (tower->utilityTimer() >= s.shieldInterval) {
                tower->setUtilityTimer(0.0f);
                const Vec2 pos = tower->center(map);
                const float radius = s.defenseRangeCells * config::kCell;
                for (auto& other : towers_) {
                    if (!other || !other->alive()) continue;
                    if (distance(pos, other->center(map)) > radius) continue;
                    other->addShield(s.shieldPerWave);
                    // 被套盾的塔脚下亮起一圈绿色护盾光环。
                    effects.ring(other->center(map), 8.0f, 26.0f,
                                 withAlpha(theme::kGreen, 0.45f), 0.35f, 1.4f);
                }
                effects.ring(pos, radius * 0.3f, radius,
                             withAlpha(theme::kGreen, 0.4f), 0.6f, 2.4f);
                effects.ring(pos, radius * 0.2f, radius * 0.75f,
                             withAlpha(0xFFB8F2C8, 0.30f), 0.45f, 1.4f);
                effects.floatingText({pos.x, pos.y - 36.0f}, L"体",
                                     theme::kGreen, 14.0f, 26.0f);
            }
        }
    }

    if (pointsPerSecond > 0.0f) {
        inspirationAccum_ += pointsPerSecond * dt;
        int gained = 0;
        while (inspirationAccum_ >= 1.0f) {
            inspirationAccum_ -= 1.0f;
            ++gained;
        }
        if (gained > 0) {
            state.points += gained;
            if (hasGenerator) {
                effects.ring(generatorPos, 4.0f, 32.0f,
                             withAlpha(theme::kGold, 0.55f), 0.45f, 1.6f);
                effects.burst(generatorPos, theme::kGoldPale, 4, 40.0f);
                effects.floatingText({generatorPos.x, generatorPos.y - 36.0f},
                                     L"+" + std::to_wstring(gained) + L" 灵感",
                                     theme::kGoldDeep, 11.0f, 22.0f);
            }
        }
    }
}

void TowerManager::updateProjectiles(float dt, MonsterManager& monsters,
                                     GameState& state, Effects& effects) {
    for (auto& p : projectiles_) {
        if (!p.active) continue;
        p.life += dt;
        p.prev = p.pos;

        const Monster* target = monsters.find(p.targetId);
        if (target && target->alive()) {
            p.targetPos = target->position();
        }

        const Vec2 delta = p.targetPos - p.pos;
        const float dist = delta.length();
        const float step = p.speed * dt;

        if (dist <= std::max(step, config::kProjectileHit) ||
            p.life >= p.maxLife) {
            p.pos = dist <= step ? p.targetPos : p.pos;
            p.active = false;

            // 题库 / 真题：按目标最大生命值结算；主目标全额，溅射按比例。
            if (p.percentMaxHp > 0.0f) {
                const float radius = std::max(0.0f, p.splashPx);
                for (const auto& monster : monsters.monsters()) {
                    if (!monster.alive()) continue;
                    const bool primary = monster.id() == p.targetId;
                    if (!primary && radius <= 0.0f) continue;
                    if (!primary &&
                        distance(p.pos, monster.position()) > radius) {
                        continue;
                    }
                    const float amount =
                        static_cast<float>(monster.maxHp()) * p.percentMaxHp *
                        (primary ? 1.0f : p.splashDamageRatio);
                    monsters.damage(monster.id(), amount, p.kind, false,
                                    effects, state);
                }
                if (radius > 0.0f) {
                    effects.ring(p.pos, radius * 0.25f, radius,
                                 withAlpha(towerColor(p.kind), 0.5f), 0.5f,
                                 2.2f);
                }
            } else if (p.damage > 0.0f) {
                monsters.damageArea(p.pos, p.splashPx, p.damage, p.kind,
                                    p.targetId, p.critical, effects, state);
            }

            // 减速/眩晕以“范围光波”施加：命中点向外扩散一圈，命中范围内所有怪。
            if (p.slowPercent > 0.0f) {
                const float wave = p.slowWaveCells * config::kCell;
                if (wave > 0.0f) {
                    monsters.applySlowArea(p.pos, wave, p.slowPercent,
                                           p.slowDuration);
                    effects.ring(p.pos, wave * 0.3f, wave,
                                 withAlpha(theme::kBlue, 0.5f), 0.55f, 2.2f);
                    effects.ring(p.pos, wave * 0.15f, wave * 0.8f,
                                 withAlpha(0xFFD6F0FF, 0.38f), 0.42f, 1.4f);
                } else {
                    monsters.applySlow(p.targetId, p.slowPercent,
                                       p.slowDuration);
                }
            }
            if (p.stunDuration > 0.0f) {
                const float wave = p.stunWaveCells * config::kCell;
                if (wave > 0.0f) {
                    monsters.stunArea(p.pos, wave, p.stunDuration);
                    effects.ring(p.pos, wave * 0.3f, wave,
                                 withAlpha(theme::kGold, 0.55f), 0.55f, 2.2f);
                    effects.ring(p.pos, wave * 0.2f, wave * 0.72f,
                                 withAlpha(0xFFFFF3D0, 0.45f), 0.40f, 1.6f);
                } else {
                    monsters.applyStun(p.targetId, p.stunDuration);
                }
            }
            if (p.postStunSlowPercent > 0.0f) {
                const float wave = p.stunWaveCells * config::kCell;
                if (wave > 0.0f) {
                    monsters.postStunSlowArea(p.pos, wave,
                                              p.postStunSlowPercent,
                                              p.postStunSlowDuration);
                    effects.ring(p.pos, wave * 0.35f, wave,
                                 withAlpha(theme::kPurple, 0.55f), 0.7f, 2.4f);
                } else {
                    monsters.applyPostStunSlow(p.targetId,
                                               p.postStunSlowPercent,
                                               p.postStunSlowDuration);
                }
            }

            const float radius = p.splashPx > 0.0f
                                     ? p.splashPx * 0.6f
                                     : config::kCell * 0.22f;
            effects.impact(p.pos, towerColor(p.kind), radius);
            // 学科专属命中：公式/代码/英文/试卷散落；试卷会同时触发屏幕震颤。
            effects.subjectImpact(p.pos, p.kind, towerColor(p.kind));
            if (p.fromSky) {
                // 真题导弹：落地大爆炸，范围/火光/震屏随等级扩大。
                const float blast = (p.splashPx > 0.0f ? p.splashPx : 120.0f) *
                                    (0.9f + 0.15f * p.level);
                effects.ring(p.pos, 12.0f, blast * 1.35f,
                             withAlpha(towerColor(p.kind), 0.9f), 0.7f, 5.0f);
                effects.ring(p.pos, 4.0f, blast * 0.7f, 0xFFFFE0A0, 0.5f, 3.0f);
                effects.burst(p.pos, towerColor(p.kind), 30 + 6 * p.level,
                              230.0f + 28.0f * p.level);
                effects.burst(p.pos, 0xFFFFA050, 20, 170.0f);
                effects.screenShake(5.0f + 0.8f * p.level, 0.45f);
            }
        } else {
            p.pos += delta / std::max(0.001f, dist) * std::min(step, dist);
        }
    }

    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(),
                       [](const Projectile& p) { return !p.active; }),
        projectiles_.end());
}

void TowerManager::damageTowerAt(Map& map, const Cell& cell, int amount,
                                 GameState& state, Effects& effects) {
    Tower* tower = find(cell);
    if (!tower || !tower->alive()) return;

    // 体测塔的减伤光环：降低怪物对塔造成的伤害。
    const int reduced = static_cast<int>(
        std::lround(static_cast<float>(amount) * defenseMultiplierFor(*tower, map)));
    tower->takeDamage(reduced);
    const Vec2 pos = tower->center(map);
    effects.floatingText({pos.x, pos.y - 24.0f}, L"-" + std::to_wstring(reduced),
                         theme::kRedDeep, 13.0f, 26.0f);
    effects.burst(pos, theme::kRed, 7, 65.0f);

    if (!tower->alive()) {
        const std::wstring name = tower->name();
        if (state.selectedCell == cell) state.selectedCell = {-1, -1};
        removeTowerAt(cell, map, true);
        effects.ring(pos, 8.0f, 50.0f, withAlpha(theme::kRed, 0.8f), 0.5f, 2.0f);
        effects.burst(pos, theme::kRedDeep, 16, 115.0f);
        state.toast(name + L" 被挂科冲击拆毁！", 2.2f);
    }
}

void TowerManager::shuffleAllTowers(Map& map, GameState& state,
                                    Effects& effects) {
    // 收集所有存活的塔，先释放它们的占位。
    std::vector<TowerKind> kinds;
    for (auto& tower : towers_) {
        if (!tower || !tower->alive()) continue;
        kinds.push_back(tower->kind());
        map.occupy(tower->cell(), false);
    }
    if (kinds.empty()) return;

    // 收集所有可建草地。
    std::vector<Cell> cells;
    for (int r = 0; r < map.rows(); ++r) {
        for (int c = 0; c < map.cols(); ++c) {
            if (map.canBuild({r, c})) cells.push_back({r, c});
        }
    }

    // 用确定性噪声洗牌（每次事件 time_ 不同，结果也不同）。
    for (std::size_t i = cells.size(); i > 1; --i) {
        const int j = static_cast<int>(
            Renderer::noise01(static_cast<int>(i),
                              static_cast<int>(time_ * 1000.0f), 3) *
            i);
        std::swap(cells[i - 1], cells[j]);
    }

    // 重新分配塔位。
    std::size_t idx = 0;
    for (auto& tower : towers_) {
        if (!tower || !tower->alive()) continue;
        if (idx < cells.size()) {
            tower->setCell(cells[idx]);
            map.occupy(cells[idx], true);
            ++idx;
        }
    }
    state.toast(L"大扫除！所有塔的位置被打乱了", 3.0f);
    effects.screenShake(4.0f, 0.4f);
}

bool TowerManager::placeRandomMergedTower(Map& map, GameState& state,
                                          Effects& effects) {
    static const TowerKind merged[] = {
        TowerKind::Algorithm,    TowerKind::Translation,
        TowerKind::RealQuestion, TowerKind::Comprehensive,
        TowerKind::Fitness,      TowerKind::Program};
    const int mergedCount = 6;

    std::vector<Cell> cells;
    for (int r = 0; r < map.rows(); ++r) {
        for (int c = 0; c < map.cols(); ++c) {
            if (map.canBuild({r, c})) cells.push_back({r, c});
        }
    }
    if (cells.empty()) {
        state.points += 150;
        state.toast(L"没有空位，掉落塔折现 +150 灵感", 2.5f);
        return false;
    }

    const int seed = static_cast<int>(time_ * 1000.0f);
    const int ci = static_cast<int>(
        Renderer::noise01(1, seed, 7) * cells.size());
    const int ki = static_cast<int>(
        Renderer::noise01(2, seed, 11) * mergedCount);
    const TowerKind kind = merged[ki];

    Tower* tower = addTower(map, kind, cells[ci]);
    tower->onMergeBirth();
    state.merges += 1;
    effects.mergeBurst(tower->center(map));
    state.toast(L"掉落高级塔：" + tower->name(), 2.6f);
    return true;
}

} // namespace cwd
