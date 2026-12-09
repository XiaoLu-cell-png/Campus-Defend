// =============================================================================
//  WaveManager.cpp  ·  五波校园考试
//  ---------------------------------------------------------------------------
//  刷怪不用“每帧刷一只”，而是计时器攒间隔：
//      spawnTimer -= dt;  while (spawnTimer <= 0) { 刷; spawnTimer += interval; }
//  这样即使某一帧卡顿，也会补刷，且长期平均间隔准确。
// =============================================================================
#include "WaveManager.h"

#include "../core/Theme.h"
#include "../monster/Effects.h"
#include "../monster/MonsterManager.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cwd {

void WaveManager::buildPlans() {
    waves_.clear();

    // 第 1 波：认识敌人。拖延怪多、瞌睡怪少，给玩家熟悉建造。
    waves_.push_back({
        {
            {MonsterKind::Procrastinator, 6, 1.05f, 1.00f, 1.00f},
            {MonsterKind::Sleepy,         3, 1.65f, 0.90f, 0.92f}
        },
        L"小试身手",
        L"先放一座数塔和一座码塔，别急着合体"
    });

    // 第 2 波：失忆怪登场，纯减速开始不够用。
    waves_.push_back({
        {
            {MonsterKind::Procrastinator, 10, 0.92f, 1.10f, 1.02f},
            {MonsterKind::Forgetful,       4, 1.90f, 1.10f, 1.00f},
            {MonsterKind::Sleepy,          4, 1.75f, 1.10f, 0.94f}
        },
        L"失忆来袭",
        L"失忆怪会清 debuff，补一座题塔做真伤害"
    });

    // 第 3 波：血厚 + 净化，逼玩家第一次合体。
    waves_.push_back({
        {
            {MonsterKind::Sleepy,          6, 1.55f, 1.26f, 0.96f},
            {MonsterKind::Forgetful,       8, 1.55f, 1.26f, 1.02f},
            {MonsterKind::Procrastinator, 10, 0.75f, 1.26f, 1.04f}
        },
        L"期中加压",
        L"尝试「数 + 码 = 算法」，超远射程能救场"
    });

    // 第 4 波：BOSS 初登场，体测塔要提前准备。
    waves_.push_back({
        {
            {MonsterKind::Boss,            1, 3.50f, 1.42f, 1.00f},
            {MonsterKind::Procrastinator, 10, 0.86f, 1.42f, 1.05f},
            {MonsterKind::Forgetful,       8, 1.45f, 1.42f, 1.03f},
            {MonsterKind::Sleepy,          4, 1.60f, 1.42f, 0.98f}
        },
        L"挂科预警",
        L"BOSS 会拆塔：体 + 体 = 体测，1500 血替队友挡刀"
    });

    // 第 5 波：双 BOSS + 混合潮，考验收官能力。
    waves_.push_back({
        {
            {MonsterKind::Boss,            2, 4.00f, 1.58f, 1.02f},
            {MonsterKind::Forgetful,      10, 1.25f, 1.58f, 1.06f},
            {MonsterKind::Sleepy,         10, 1.35f, 1.58f, 1.00f},
            {MonsterKind::Procrastinator, 12, 0.68f, 1.58f, 1.08f}
        },
        L"期末决战",
        L"双 BOSS！把真题塔和算法塔堆在最后一个拐角"
    });
}

void WaveManager::reset(GameState& state) {
    if (waves_.empty()) buildPlans();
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

    state.totalWaves = totalWaves();
    state.waveNo = 1;
    state.quota = quota_;
    state.spawned = 0;
    state.remain = quota_;
    state.inPrep = true;
    state.prepTimer = prepTimer_;
    state.allWavesCleared = false;
    state.showBanner(L"第 1 波 · 准备阶段", 2.4f);
    state.toast(L"点击右侧塔卡，再点地图草地建塔", 3.0f);
}

void WaveManager::update(float dt, GameState& state, MonsterManager& monsters,
                         Effects& effects, const Map& map) {
    if (finished_) return;

    if (stateInPrep_) {
        prepTimer_ = std::max(0.0f, prepTimer_ - dt);
        state.prepTimer = prepTimer_;
        state.inPrep = true;
        if (prepTimer_ <= 0.0f) {
            beginWave(state, effects, map);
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

        if (waveIndex_ + 1 >= totalWaves()) {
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

        ++waveIndex_;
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
    state.showBanner(L"第 " + std::to_wstring(waveIndex_ + 1) + L" 波 · 准备",
                     2.2f);
}

void WaveManager::beginWave(GameState& state, Effects& effects,
                            const Map& map) {
    stateInPrep_ = false;
    active_ = true;
    groupIndex_ = 0;
    spawnInGroup_ = 0;
    spawnedTotal_ = 0;
    quota_ = planQuota(waves_[waveIndex_]);
    spawnTimer_ = 0.0f;

    state.inPrep = false;
    state.prepTimer = 0.0f;
    state.waveNo = waveIndex_ + 1;
    state.quota = quota_;
    state.spawned = 0;
    state.remain = quota_;

    const WavePlan& plan = waves_[waveIndex_];
    state.showBanner(L"第 " + std::to_wstring(waveIndex_ + 1) + L" 波 · " +
                         plan.title,
                     2.8f);
    state.toast(plan.hint, 3.6f);

    const Vec2 entry = map.pointAtDistance(0.0f);
    effects.ring(entry, 8.0f, 86.0f, withAlpha(theme::kRed, 0.65f), 0.55f,
                 2.5f);
    effects.screenShake(2.4f, 0.3f);
}

bool WaveManager::spawnNext(GameState& state, MonsterManager& monsters,
                            Effects& effects, const Map& map) {
    (void)state;
    const SpawnGroup* group = activeGroup();
    if (!group) return false;

    const int id = monsters.spawn(group->kind, group->hpScale,
                                  group->speedScale);
    if (id < 0) return false;

    const Vec2 entry = map.pointAtDistance(0.0f);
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

bool WaveManager::skipPreparation(GameState& state, Effects& effects,
                                  const Map& map) {
    if (!stateInPrep_ || finished_) return false;

    state.points += static_cast<int>(config::kSkipBonus);
    state.score += 20;
    effects.floatingText({config::kMapX + 4.5f * config::kCell,
                          config::kMapY + 1.5f * config::kCell},
                         L"+" + std::to_wstring(
                                     static_cast<int>(config::kSkipBonus)) +
                             L" 提前开波",
                         theme::kGoldDeep, 13.0f, 28.0f);
    beginWave(state, effects, map);
    return true;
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
