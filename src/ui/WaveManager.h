// =============================================================================
//  WaveManager.h  ·  波次编排（D 模块）
//  ---------------------------------------------------------------------------
//  D 模块的“时间导演”：
//      · 准备倒计时 → 开波横幅 → 按组刷怪 → 清场结算 → 下一波；
//      · 配额、已刷、剩余全部写回 GameState，UI 只读；
//      · 提前开波奖励随剩余准备时间递增，鼓励玩家用操作换经济。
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

    // “提前开波”按钮：准备阶段直接开打，奖励随剩余准备时间递增。
    bool skipPreparation(GameState& state, MonsterManager& monsters,
                         Effects& effects, const Map& map);

    // 经典 8 波通关后继续无尽；当前主流程启动即进入无尽模式，本入口作为
    // 后续“经典模式”扩展接口保留，尚未从菜单开放。
    void startEndless(GameState& state);

    // 宿舍断网：封锁当前波某条路线（移除该路线所有刷怪组）。
    void blockRoute(int route, GameState& state);

    int currentWave() const { return waveIndex_ + 1; }
    int totalWaves() const { return static_cast<int>(waves_.size()); }
    bool allCleared() const { return finished_; }
    bool inPreparation() const { return stateInPrep_; }
    bool endless() const { return endless_; }
    int quota() const { return quota_; }
    int skipReward() const;
    // 本波实际启用的路线位掩码（bit0=主路, bit1=侧路），用于路径预览与封路提示。
    int usedRouteMask() const;
    std::wstring nextSpawnHint() const;

private:
    struct SpawnGroup {
        MonsterKind kind = MonsterKind::Procrastinator;
        int count = 1;
        float interval = 1.0f;
        float hpScale = 1.0f;
        float speedScale = 1.0f;
        int route = 0;       // 0 号主路 / 1 号侧路
        bool miniBoss = false;
    };

    struct WavePlan {
        std::vector<SpawnGroup> groups;
        std::wstring title;
        std::wstring hint;
    };

    void buildPlans();
    WavePlan makeEndlessWave(int waveNumber) const;
    void beginWave(GameState& state, MonsterManager& monsters, Effects& effects,
                   const Map& map);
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
    bool endless_ = false;
};

} // namespace cwd
