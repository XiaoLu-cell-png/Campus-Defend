// =============================================================================
//  GameState.h  ·  跨模块共享的局面数据（D 模块维护）
//  ---------------------------------------------------------------------------
//  D 模块的核心约定：
//      · 状态只有一个 Phase，同一时刻不可能“又赢又输”；
//      · 绘制只接收 const GameState&；点击只改 buildKind / tool / selectedCell
//        这类交互选择，不直接扣血、加分或改波次；
//      · 胜负只在 Game::update() 的 checkEnd() 里判一次；
//      · remain 是派生量：未刷出 + 场上存活，每帧重算，不手工维护。
// =============================================================================
#pragma once

#include "../core/Config.h"
#include "../core/Types.h"

#include <string>

namespace cwd {

// 游戏速度档位映射：1× / 2× / 3× / 5×。
inline int speedMultiplier(int level) {
    static const int table[] = {1, 2, 3, 5};
    int idx = level - 1;
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    return table[idx];
}

struct GameState {
    // ---- 流程 ---------------------------------------------------------------
    Phase phase = Phase::Ready;
    int   waveNo = 0;                 // 当前/即将开始的波次；准备阶段显示下一波
    int   totalWaves = config::kTotalWaves;
    bool  allWavesCleared = false;    // 经典 8 波扩展接口使用；现入口恒为 false
    bool  endless = false;            // 无尽模式：波次无限上升
    int   speedLevel = 1;             // 游戏速度 1×/2×/3×/5×

    // ---- 资源 ---------------------------------------------------------------
    int   hp = config::kStartHP;
    int   maxHp = config::kStartHP;
    int   points = config::kStartPoints;
    int   score = 0;

    // ---- 波次派生信息（D 负责算，UI 只显示） -------------------------------
    int   remain = 0;                 // 未刷出 + 场上存活
    int   spawned = 0;
    int   quota = 0;
    float prepTimer = 0.0f;
    bool  inPrep = true;

    // ---- BOSS 血条 ----------------------------------------------------------
    bool  bossAlive = false;
    float bossHp = 0.0f;
    float bossMaxHp = 0.0f;

    // ---- 交互临时状态 -------------------------------------------------------
    TowerKind buildKind = TowerKind::None; // 当前选中的建造卡
    ToolMode tool = ToolMode::None;        // 铲子 / 瞄准镜工具
    int   focusTargetId = -1;              // 瞄准镜标记的集火目标怪物 id
    Cell  hoverCell{-1, -1};
    Cell  selectedCell{-1, -1};
    bool  pointerOnMap = false;
    bool  helpOpen = false;

    // ---- 提示 / 动效文字 ----------------------------------------------------
    std::wstring notice;
    float        noticeTimer = 0.0f;
    std::wstring waveBanner;
    float        waveBannerTimer = 0.0f;
    std::wstring mergeBanner;
    float        mergeBannerTimer = 0.0f;

    // ---- 结算统计 -----------------------------------------------------------
    int   kills = 0;
    int   built = 0;
    int   merges = 0;
    int   eliteKills = 0;
    int   bossKills = 0;
    float damageDealt = 0.0f;
    float elapsed = 0.0f;

    // ---- 里程碑成就（无尽模式） ---------------------------------------------
    bool  achievement[4] = {false, false, false, false}; // 早八全勤/钉子户/毕业/延毕

    // ---- 随机事件 -----------------------------------------------------------
    EventType eventType = EventType::None;  // 当前生效的事件
    float   eventTimer = 0.0f;              // 事件剩余时间
    int     eventRoute = -1;                // 宿舍断网：被封锁的路线
    bool    plagiarismOffer = false;        // 论文查重：等待玩家选择
    int     nextWaveDoubled = 0;            // 论文查重：0无/1下一波翻倍/2挑战进行中
    float   speedMult = 1.0f;               // 突击测验：全局怪物移速倍率
    float   goldMult = 1.0f;                // 突击测验：击杀灵感（points）倍率
    int     dropTowerPending = 0;           // 替考风波：待掉落的高级塔数量

    // -------------------------------------------------------------------------
    // 开局 / 重开
    // -------------------------------------------------------------------------
    void reset() {
        phase = Phase::Ready;
        waveNo = 0;
        totalWaves = config::kTotalWaves;
        allWavesCleared = false;
        endless = false;
        speedLevel = 1;

        hp = config::kStartHP;
        maxHp = config::kStartHP;
        points = config::kStartPoints;
        score = 0;

        remain = 0;
        spawned = 0;
        quota = 0;
        prepTimer = 0.0f;
        inPrep = true;

        bossAlive = false;
        bossHp = 0.0f;
        bossMaxHp = 0.0f;

        buildKind = TowerKind::None;
        tool = ToolMode::None;
        focusTargetId = -1;
        hoverCell = {-1, -1};
        selectedCell = {-1, -1};
        pointerOnMap = false;
        helpOpen = false;

        notice.clear();
        noticeTimer = 0.0f;
        waveBanner.clear();
        waveBannerTimer = 0.0f;
        mergeBanner.clear();
        mergeBannerTimer = 0.0f;

        kills = 0;
        built = 0;
        merges = 0;
        eliteKills = 0;
        bossKills = 0;
        damageDealt = 0.0f;
        elapsed = 0.0f;

        achievement[0] = achievement[1] = achievement[2] = achievement[3] = false;
        eventType = EventType::None;
        eventTimer = 0.0f;
        eventRoute = -1;
        plagiarismOffer = false;
        nextWaveDoubled = 0;
        speedMult = 1.0f;
        goldMult = 1.0f;
        dropTowerPending = 0;
    }

    // 显示一个小提示（不覆盖更长的重要提示）
    void toast(const std::wstring& text, float seconds = 2.2f) {
        notice = text;
        noticeTimer = seconds;
    }

    // 大号波次横幅
    void showBanner(const std::wstring& text, float seconds = 2.4f) {
        waveBanner = text;
        waveBannerTimer = seconds;
    }

    bool isRunning() const { return phase == Phase::Running; }
    bool isFinished() const { return phase == Phase::Won || phase == Phase::Lost; }

    float hpRatio() const {
        return maxHp > 0 ? static_cast<float>(hp) / static_cast<float>(maxHp) : 0.0f;
    }

    // 当前是第几天（1 天 = kWavesPerDay 波）。
    int day() const {
        return waveNo > 0 ? (waveNo - 1) / config::kWavesPerDay + 1 : 1;
    }
    // 当天第几波（1..kWavesPerDay）。
    int waveInDay() const {
        return waveNo > 0 ? (waveNo - 1) % config::kWavesPerDay + 1 : 1;
    }
};

} // namespace cwd
