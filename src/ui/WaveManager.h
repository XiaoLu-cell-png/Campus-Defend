// =============================================================================
//  WaveManager.h  ·  波次编排（D 模块）
//  ---------------------------------------------------------------------------
//  D 模块的“时间导演”：
//      · 准备倒计时 → 开波横幅 → 按组刷怪 → 清场结算 → 下一波；
//      · 配额、已刷、剩余全部写回 GameState，UI 只读；
//      · 提前开波给 30 灵感，鼓励玩家用操作换经济。
// =============================================================================
#pragma once

#include "../core/Map.h"
#include "../core/Types.h"
#include "GameState.h"

#include <string>
#include <vector>

namespace cwd {

class MonsterManager;
class Effects;

class WaveManager {
public:
    void reset(GameState& state);

    void update(float dt, GameState& state, MonsterManager& monsters,
                Effects& effects, const Map& map);

    // “提前开波”按钮：准备阶段直接开打，返还 30 灵感。
    bool skipPreparation(GameState& state, Effects& effects, const Map& map);

    int currentWave() const { return waveIndex_ + 1; }
    int totalWaves() const { return static_cast<int>(waves_.size()); }
    bool allCleared() const { return finished_; }
    bool inPreparation() const { return stateInPrep_; }
    int quota() const { return quota_; }
    std::wstring nextSpawnHint() const;

private:
    struct SpawnGroup {
        MonsterKind kind = MonsterKind::Procrastinator;
        int count = 1;
        float interval = 1.0f;
        float hpScale = 1.0f;
        float speedScale = 1.0f;
    };

    struct WavePlan {
        std::vector<SpawnGroup> groups;
        const wchar_t* title = L"";
        const wchar_t* hint = L"";
    };

    void buildPlans();
    void beginWave(GameState& state, Effects& effects, const Map& map);
    void beginPreparation(GameState& state, float seconds);
    bool spawnNext(GameState& state, MonsterManager& monsters,
                   Effects& effects, const Map& map);
    int planQuota(const WavePlan& plan) const;
    const SpawnGroup* activeGroup() const;

    std::vector<WavePlan> waves_;
    int waveIndex_ = 0;
    int groupIndex_ = 0;
    int spawnInGroup_ = 0;
    int spawnedTotal_ = 0;
    int quota_ = 0;
    float spawnTimer_ = 0.0f;
    float prepTimer_ = 0.0f;
    bool stateInPrep_ = true;
    bool active_ = false;
    bool finished_ = false;
};

} // namespace cwd
