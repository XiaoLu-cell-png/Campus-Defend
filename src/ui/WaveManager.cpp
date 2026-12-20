// =============================================================================
//  WaveManager.cpp  ·  无尽模式 + 经典 8 波数据表（后者为未启用的扩展接口）
//  ---------------------------------------------------------------------------
//  刷怪不用“每帧刷一只”，而是计时器攒间隔：
//      spawnTimer -= dt;  while (spawnTimer <= 0) { 刷; spawnTimer += interval; }
//  这样即使某一帧卡顿，也会补刷，且长期平均间隔准确。
// =============================================================================
#include "WaveManager.h"

#include "../core/Sound.h"
#include "../core/Theme.h"
#include "../monster/Effects.h"
#include "../monster/MonsterManager.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cwd {

void WaveManager::buildPlans() {
    waves_.clear();

    // 经典 8 波校园考试数据表。
    // 注意：当前主流程 reset() 直接进入无尽模式，菜单没有调用本函数；
    // 它保留为“经典模式”扩展接口，不要把它当作已开放玩法。
    // route 0=主路（上方入口），route 1=侧路（左方入口）。
    // 怪物血量/移速还会随波次由 waveHpScale / waveSpeedScale 全面升级。

    // 第 1 波：认识敌人。
    waves_.push_back({
        {
            {MonsterKind::Procrastinator, 6, 1.05f, 1.0f, 1.0f, 0},
            {MonsterKind::Sleepy,         3, 1.65f, 1.0f, 1.0f, 0}
        },
        L"小试身手",
        L"先放数塔和码塔；瞌睡怪会拖慢周围塔攻速"
    });

    // 第 2 波：主路封路，怪物改走侧门；失忆怪登场，会群体净化 debuff。
    waves_.push_back({
        {
            {MonsterKind::Procrastinator, 10, 0.92f, 1.0f, 1.0f, 1},
            {MonsterKind::Forgetful,       4, 1.90f, 1.0f, 1.0f, 1},
            {MonsterKind::Sleepy,          4, 1.75f, 1.0f, 1.0f, 1}
        },
        L"失忆来袭 · 主路封闭",
        L"主路施工！怪改走侧门，快把火力调到右侧入口"
    });

    // 第 3 波：侧门开启，怪分两路进攻。
    waves_.push_back({
        {
            {MonsterKind::Sleepy,          5, 1.55f, 1.0f, 1.0f, 0},
            {MonsterKind::Procrastinator,  8, 0.80f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,       5, 1.55f, 1.0f, 1.0f, 1},
            {MonsterKind::Procrastinator,  6, 0.85f, 1.0f, 1.0f, 1}
        },
        L"侧门开启",
        L"第二条路线开启，注意左下方侧门"
    });

    // 第 4 波：BOSS 初登场。
    waves_.push_back({
        {
            {MonsterKind::Boss,            1, 3.50f, 1.0f, 1.0f, 0},
            {MonsterKind::Procrastinator,  8, 0.86f, 1.0f, 1.0f, 0},
            {MonsterKind::Sleepy,          4, 1.60f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,       6, 1.45f, 1.0f, 1.0f, 1},
            {MonsterKind::Procrastinator,  6, 0.86f, 1.0f, 1.0f, 1}
        },
        L"挂科预警",
        L"BOSS 会拆塔：体测塔给周围减伤，思塔回血"
    });

    // 第 5 波：混合潮。
    waves_.push_back({
        {
            {MonsterKind::Sleepy,          6, 1.35f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,       6, 1.40f, 1.0f, 1.0f, 0},
            {MonsterKind::Procrastinator,  8, 0.75f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,       6, 1.40f, 1.0f, 1.0f, 1},
            {MonsterKind::Procrastinator,  8, 0.75f, 1.0f, 1.0f, 1}
        },
        L"期中加压",
        L"试试「数 + 码 = 算法」，或用瞄准镜集火"
    });

    // 第 6 波：双 BOSS 分路推进，首只小 BOSS 登场。
    waves_.push_back({
        {
            {MonsterKind::Boss,            1, 4.00f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,       8, 1.25f, 1.0f, 1.0f, 0},
            {MonsterKind::Procrastinator,  8, 0.72f, 1.0f, 1.0f, 0},
            {MonsterKind::Sleepy,          1, 2.00f, 1.0f, 1.0f, 0, true},
            {MonsterKind::Boss,            1, 4.00f, 1.0f, 1.0f, 1},
            {MonsterKind::Sleepy,          6, 1.45f, 1.0f, 1.0f, 1},
            {MonsterKind::Procrastinator,  8, 0.72f, 1.0f, 1.0f, 1}
        },
        L"双线 BOSS",
        L"困小BOSS登场：会拖慢附近塔，优先集火"
    });

    // 第 7 波：期末决战，忘 / 拖小 BOSS 双路夹击。
    waves_.push_back({
        {
            {MonsterKind::Sleepy,          8, 1.30f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,       8, 1.30f, 1.0f, 1.0f, 0},
            {MonsterKind::Procrastinator, 10, 0.66f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,       1, 2.00f, 1.0f, 1.0f, 0, true},
            {MonsterKind::Forgetful,       8, 1.30f, 1.0f, 1.0f, 1},
            {MonsterKind::Procrastinator,  1, 2.00f, 1.0f, 1.0f, 1, true},
            {MonsterKind::Sleepy,          6, 1.35f, 1.0f, 1.0f, 1},
            {MonsterKind::Procrastinator, 10, 0.66f, 1.0f, 1.0f, 1}
        },
        L"期末决战",
        L"忘小BOSS免疫控制，拖小BOSS会召唤拖延怪"
    });

    // 第 8 波：毕业答辩，双 BOSS + 三种小 BOSS + 全怪总攻。
    waves_.push_back({
        {
            {MonsterKind::Boss,            1, 4.20f, 1.0f, 1.0f, 0},
            {MonsterKind::Forgetful,      10, 1.20f, 1.0f, 1.0f, 0},
            {MonsterKind::Sleepy,          8, 1.30f, 1.0f, 1.0f, 0},
            {MonsterKind::Procrastinator, 12, 0.62f, 1.0f, 1.0f, 0},
            {MonsterKind::Sleepy,          1, 2.00f, 1.0f, 1.0f, 0, true},
            {MonsterKind::Forgetful,       1, 2.00f, 1.0f, 1.0f, 0, true},
            {MonsterKind::Boss,            1, 4.20f, 1.0f, 1.0f, 1},
            {MonsterKind::Forgetful,      10, 1.20f, 1.0f, 1.0f, 1},
            {MonsterKind::Procrastinator,  1, 2.00f, 1.0f, 1.0f, 1, true},
            {MonsterKind::Procrastinator, 12, 0.62f, 1.0f, 1.0f, 1}
        },
        L"毕业答辩",
        L"最终一波！小 BOSS 与双大 BOSS 齐出，守住答卷"
    });
}

void WaveManager::reset(GameState& state) {
    // 直接进入无尽模式：从第 1 天第 1 波开始，动态生成后续波次。
    waves_.clear();
    waves_.push_back(makeEndlessWave(1));
    waveIndex_ = 0;
    groupIndex_ = 0;
    spawnInGroup_ = 0;
    spawnedTotal_ = 0;
    quota_ = planQuota(waves_[0]);
    spawnTimer_ = 0.0f;
    prepTimer_ = config::kFirstPrep;
    stateInPrep_ = true;
    active_ = false;
    finished_ = false;
    endless_ = true;

    state.totalWaves = totalWaves();
    state.waveNo = 1;
    state.quota = quota_;
    state.spawned = 0;
    state.remain = quota_;
    state.inPrep = true;
    state.prepTimer = prepTimer_;
    state.allWavesCleared = false;
    state.endless = true;
    state.showBanner(L"第 1 天 · 第 1 波 · 准备", 2.4f);
    state.toast(L"无尽模式：一天 10 波，撑得越久分数越高", 3.0f);
}

void WaveManager::update(float dt, GameState& state, MonsterManager& monsters,
                         Effects& effects, const Map& map) {
    if (finished_) return;

    if (stateInPrep_) {
        prepTimer_ = std::max(0.0f, prepTimer_ - dt);
        state.prepTimer = prepTimer_;
        state.inPrep = true;
        if (prepTimer_ <= 0.0f) {
            beginWave(state, monsters, effects, map);
        }
        // 准备阶段也同步剩余，避免 UI 显示上一波遗留数
        state.remain = std::max(0, quota_ - spawnedTotal_) +
                       monsters.aliveCount();
        return;
    }

    if (!active_) return;

    spawnTimer_ -= dt;
    int guard = 0;
    while (spawnTimer_ <= 0.0f && guard < 24) {
        const SpawnGroup* group = activeGroup();
        if (!group) break;
        if (!spawnNext(state, monsters, effects, map)) break;
        spawnTimer_ += std::max(0.08f, group->interval);
        ++guard;
    }

    state.spawned = spawnedTotal_;
    state.quota = quota_;
    state.remain = std::max(0, quota_ - spawnedTotal_) + monsters.aliveCount();

    // 清场判定：配额刷完 + 场上无活怪
    if (spawnedTotal_ >= quota_ && monsters.aliveCount() == 0) {
        active_ = false;
        const int clearedWave = waveIndex_ + 1;
        const int award = config::kWaveClearBase +
                          clearedWave * config::kWaveClearStep;
        state.points += award;
        state.score += 100 * clearedWave;

        const bool lastWave = (waveIndex_ + 1 >= totalWaves());
        if (lastWave && !endless_) {
            finished_ = true;
            stateInPrep_ = false;
            state.allWavesCleared = true;
            state.remain = 0;
            state.inPrep = false;
            state.score += 500;
            state.showBanner(L"全部波次完成 · 答卷守住", 5.0f);
            state.toast(L"你成功守住了期末答卷！", 4.0f);
            effects.screenShake(6.0f, 0.7f);
            return;
        }

        state.showBanner(L"第 " + std::to_wstring(clearedWave) +
                             L" 波守住　+" + std::to_wstring(award) + L" 灵感",
                         3.0f);
        state.toast(waves_[waveIndex_].hint, 3.4f);
        sound::waveCleared();

        ++waveIndex_;
        if (endless_) {
            // 无尽模式：动态生成下一波，怪物血量/移速随波次持续上升。
            waves_.push_back(makeEndlessWave(waveIndex_ + 1));
            // 论文查重：接受了挑战则下一波怪物总数翻倍。
            if (state.nextWaveDoubled == 1) {
                for (auto& g : waves_.back().groups) g.count *= 2;
                state.nextWaveDoubled = 2;
            }
            state.totalWaves = totalWaves();
        }
        beginPreparation(state, config::kBetweenPrep);
        effects.ring({config::kMapX + 4.5f * config::kCell,
                      config::kMapY + 2.5f * config::kCell},
                     10.0f, 80.0f, withAlpha(theme::kGreen, 0.5f), 0.6f, 2.0f);
    }
}

void WaveManager::beginPreparation(GameState& state, float seconds) {
    stateInPrep_ = true;
    active_ = false;
    prepTimer_ = seconds;
    spawnTimer_ = 0.0f;
    groupIndex_ = 0;
    spawnInGroup_ = 0;
    spawnedTotal_ = 0;
    quota_ = planQuota(waves_[waveIndex_]);

    state.waveNo = waveIndex_ + 1;
    state.quota = quota_;
    state.spawned = 0;
    state.remain = quota_;
    state.inPrep = true;
    state.prepTimer = prepTimer_;
    const int prepWave = waveIndex_ + 1;
    const int prepDay = (prepWave - 1) / config::kWavesPerDay + 1;
    const int prepWid = (prepWave - 1) % config::kWavesPerDay + 1;
    state.showBanner(L"第 " + std::to_wstring(prepDay) + L" 天 · 第 " +
                         std::to_wstring(prepWid) + L" 波 · 准备",
                     2.2f);

    // 封路提示：本波只开部分路线时，提醒玩家哪条路不通。
    const int mask = usedRouteMask();
    for (int route = 0; route < config::kRouteCount; ++route) {
        if (!((mask >> route) & 1)) {
            state.toast(route == 0 ? L"🚧 主路施工封闭，本波怪物只走侧门"
                                   : L"🚧 侧门施工封闭，本波怪物只走主路",
                        3.4f);
        }
    }
}

void WaveManager::beginWave(GameState& state, MonsterManager& monsters,
                            Effects& effects, const Map& map) {
    stateInPrep_ = false;
    active_ = true;
    groupIndex_ = 0;
    spawnInGroup_ = 0;
    spawnedTotal_ = 0;
    quota_ = planQuota(waves_[waveIndex_]);
    spawnTimer_ = 0.0f;

    // 随波次给全体怪物“全面升级”。
    monsters.setLevel(waveIndex_ + 1);

    state.inPrep = false;
    state.prepTimer = 0.0f;
    state.waveNo = waveIndex_ + 1;
    state.quota = quota_;
    state.spawned = 0;
    state.remain = quota_;

    const WavePlan& plan = waves_[waveIndex_];
    state.showBanner(plan.title, 2.8f);
    state.toast(plan.hint, 3.6f);

    // 在每个实际使用的入口都打一个开波提示环。
    for (int route = 0; route < map.routeCount(); ++route) {
        bool used = false;
        for (const auto& group : plan.groups) {
            if (group.route == route) {
                used = true;
                break;
            }
        }
        if (!used) continue;
        const Vec2 entry = map.pointAtDistance(route, 0.0f);
        effects.ring(entry, 8.0f, 86.0f,
                     withAlpha(route == 0 ? theme::kRed : theme::kBlue, 0.65f),
                     0.55f, 2.5f);
    }
    effects.screenShake(2.4f, 0.3f);
    sound::waveStart();
}

bool WaveManager::spawnNext(GameState& state, MonsterManager& monsters,
                            Effects& effects, const Map& map) {
    (void)state;
    const SpawnGroup* group = activeGroup();
    if (!group) return false;

    const int id = monsters.spawn(group->kind, group->hpScale,
                                  group->speedScale, group->route,
                                  group->miniBoss);
    if (id < 0) return false;

    const Vec2 entry = map.pointAtDistance(group->route, 0.0f);
    effects.ring(entry, 2.0f, 24.0f,
                 withAlpha(monsterStats(group->kind).color, 0.35f), 0.3f, 1.0f);

    ++spawnInGroup_;
    ++spawnedTotal_;
    if (spawnInGroup_ >= group->count) {
        groupIndex_++;
        spawnInGroup_ = 0;
    }
    return true;
}

int WaveManager::planQuota(const WavePlan& plan) const {
    int total = 0;
    for (const auto& group : plan.groups) total += group.count;
    return total;
}

const WaveManager::SpawnGroup* WaveManager::activeGroup() const {
    if (waveIndex_ < 0 || waveIndex_ >= static_cast<int>(waves_.size())) {
        return nullptr;
    }
    const auto& groups = waves_[waveIndex_].groups;
    if (groupIndex_ < 0 || groupIndex_ >= static_cast<int>(groups.size())) {
        return nullptr;
    }
    return &groups[groupIndex_];
}

int WaveManager::skipReward() const {
    if (!stateInPrep_ || finished_) return 0;
    return config::kSkipBase +
           static_cast<int>(std::lround(prepTimer_ * config::kSkipPerSec));
}

int WaveManager::usedRouteMask() const {
    int mask = 0;
    if (waveIndex_ >= 0 && waveIndex_ < static_cast<int>(waves_.size())) {
        for (const auto& group : waves_[waveIndex_].groups) {
            if (group.route >= 0 && group.route < config::kRouteCount) {
                mask |= (1 << group.route);
            }
        }
    }
    return mask == 0 ? ((1 << config::kRouteCount) - 1) : mask;
}

void WaveManager::blockRoute(int route, GameState& state) {
    if (waveIndex_ < 0 || waveIndex_ >= static_cast<int>(waves_.size())) return;
    auto& groups = waves_[waveIndex_].groups;
    groups.erase(std::remove_if(groups.begin(), groups.end(),
                                [route](const SpawnGroup& g) {
                                    return g.route == route;
                                }),
                 groups.end());
    quota_ = planQuota(waves_[waveIndex_]);
    state.quota = quota_;
    state.remain = quota_;
}

bool WaveManager::skipPreparation(GameState& state, MonsterManager& monsters,
                                  Effects& effects, const Map& map) {
    if (!stateInPrep_ || finished_) return false;

    const int reward = skipReward();
    state.points += reward;
    state.score += 20;
    effects.floatingText({config::kMapX + 4.5f * config::kCell,
                          config::kMapY + 1.5f * config::kCell},
                         L"+" + std::to_wstring(reward) + L" 提前开波",
                         theme::kGoldDeep, 13.0f, 28.0f);
    beginWave(state, monsters, effects, map);
    return true;
}

void WaveManager::startEndless(GameState& state) {
    if (!finished_ || endless_) return;
    endless_ = true;
    finished_ = false;
    state.endless = true;
    state.allWavesCleared = false;

    // 清场后 waveIndex_ 停在第 8 波，推进到第 9 波并生成无尽首波。
    ++waveIndex_;
    waves_.push_back(makeEndlessWave(waveIndex_ + 1));
    state.totalWaves = totalWaves();
    beginPreparation(state, config::kBetweenPrep);
}

WaveManager::WavePlan WaveManager::makeEndlessWave(int waveNumber) const {
    WavePlan plan;
    const int day = (waveNumber - 1) / config::kWavesPerDay + 1;
    const int waveInDay = (waveNumber - 1) % config::kWavesPerDay + 1;
    plan.title = L"第 " + std::to_wstring(day) + L" 天 · 第 " +
                 std::to_wstring(waveInDay) + L" 波";
    plan.hint = L"撑得越久分数越高，当心随机事件";

    // 第 20 波起进入 Boss Rush：全是大 BOSS + 逐渐增多的小 BOSS。
    if (waveNumber >= 20) {
        const int e = waveNumber - 20;
        const int bossPerRoute = 1 + e / 5;
        const int miniPerRoute = 1 + e / 2;
        plan.title += L" · BOSS 车轮战";

        const MonsterKind kinds[3] = {MonsterKind::Sleepy,
                                      MonsterKind::Procrastinator,
                                      MonsterKind::Forgetful};
        for (int route = 0; route < 2; ++route) {
            for (int b = 0; b < bossPerRoute; ++b) {
                plan.groups.push_back(
                    {MonsterKind::Boss, 1, 4.0f, 1.0f, 1.0f, route});
            }
            for (int m = 0; m < miniPerRoute; ++m) {
                plan.groups.push_back(
                    {kinds[(e + m) % 3], 1, 2.0f, 1.0f, 1.0f, route, true});
            }
        }
        return plan;
    }

    // 第 1~19 波：混合升级波，难度随波次平滑上升。
    // 早期波次是缓坡（第 1 波 9 只，逐波加压），第 5 波起出小 BOSS，
    // 第 6 波起出大 BOSS；第 12 波起大 BOSS 双路齐出。
    const int e = std::max(0, waveNumber - 1);
    const bool bossWave = (e % 3 == 2) && e >= 5;   // 第 6/9/12/… 波
    const bool miniWave = (e % 3 == 1) && e >= 4;   // 第 5/8/11/… 波
    const float interval =
        std::max(0.32f, 0.62f - 0.015f * static_cast<float>(e));

    // 数量曲线：前 6 波手工缓坡（前两波只走主路），之后按波次平滑增长。
    struct EarlyCounts {
        int r0Procrast, r0Sleepy, r0Forget, r1Procrast, r1Forget;
    };
    static const EarlyCounts kEarly[6] = {
        {6, 3, 0, 0, 0},    // 第 1 波：9 只，只走主路，偏教学
        {6, 3, 3, 0, 0},    // 第 2 波：12 只，失忆怪登场
        {7, 3, 2, 3, 1},    // 第 3 波：16 只，侧门开启
        {8, 3, 3, 4, 2},    // 第 4 波：20 只
        {9, 3, 4, 5, 2},    // 第 5 波：23 只 + 首只小 BOSS
        {10, 4, 4, 7, 3},   // 第 6 波：28 只 + 首只大 BOSS
    };
    int r0Procrast = 0, r0Sleepy = 0, r0Forget = 0;
    int r1Procrast = 0, r1Forget = 0;
    if (e < 6) {
        const auto& c = kEarly[e];
        r0Procrast = c.r0Procrast;
        r0Sleepy = c.r0Sleepy;
        r0Forget = c.r0Forget;
        r1Procrast = c.r1Procrast;
        r1Forget = c.r1Forget;
    } else {
        const int g = e - 6;
        r0Procrast = 11 + g;
        r0Sleepy = 4 + (g + 2) / 3;
        r0Forget = 4 + (g + 2) / 3;
        r1Procrast = 9 + g;
        r1Forget = 4 + (g + 2) / 3;
    }

    // 主路（route 0）；数量为 0 的组不加入，usedRouteMask 自然只亮启用的入口。
    if (r0Procrast > 0) {
        plan.groups.push_back({MonsterKind::Procrastinator, r0Procrast,
                               interval, 1.0f, 1.0f, 0});
    }
    if (r0Sleepy > 0) {
        plan.groups.push_back(
            {MonsterKind::Sleepy, r0Sleepy, 1.30f, 1.0f, 1.0f, 0});
    }
    if (r0Forget > 0) {
        plan.groups.push_back(
            {MonsterKind::Forgetful, r0Forget, 1.20f, 1.0f, 1.0f, 0});
    }
    if (bossWave) {
        plan.groups.push_back({MonsterKind::Boss, 1, 4.0f, 1.0f, 1.0f, 0});
    }

    // 小 BOSS：周期性在主路出一只，种类按 困/拖/忘 轮换。
    if (miniWave) {
        const MonsterKind kinds[3] = {MonsterKind::Sleepy,
                                      MonsterKind::Procrastinator,
                                      MonsterKind::Forgetful};
        plan.groups.push_back(
            {kinds[((e - 4) / 3) % 3], 1, 2.0f, 1.0f, 1.0f, 0, true});
    }

    // 侧路（route 1）
    if (r1Procrast > 0) {
        plan.groups.push_back({MonsterKind::Procrastinator, r1Procrast,
                               interval, 1.0f, 1.0f, 1});
    }
    if (r1Forget > 0) {
        plan.groups.push_back(
            {MonsterKind::Forgetful, r1Forget, 1.20f, 1.0f, 1.0f, 1});
    }
    if (bossWave && e >= 11) {
        // 第 12 波起双路大 BOSS 齐出；第 6、9 波只走主路一只。
        plan.groups.push_back({MonsterKind::Boss, 1, 4.0f, 1.0f, 1.0f, 1});
    }

    return plan;
}

std::wstring WaveManager::nextSpawnHint() const {
    if (finished_) return L"全部波次完成";
    if (stateInPrep_) {
        return L"准备中 · 倒计时 " +
               std::to_wstring(static_cast<int>(std::ceil(prepTimer_))) + L" 秒";
    }
    const SpawnGroup* group = activeGroup();
    if (!group) {
        return L"本波已刷完 · 清场中";
    }
    const int left = group->count - spawnInGroup_;
    return L"下一只：" + std::wstring(monsterStats(group->kind).name) +
           L" ×" + std::to_wstring(left);
}

} // namespace cwd
