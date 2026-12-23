// =============================================================================
//  EventSystem.h  ·  随机事件的生命周期与多态分发（A 模块）
//  ---------------------------------------------------------------------------
//  设计重点：
//      · 每种事件是一个 GameEvent 派生类，规则写在各自的 onStart/update
//        等虚函数里；EventSystem 只负责“什么时候让谁上场、什么时候收场”；
//      · 事件分发不在 Game 里写 switch：核心接入 = 新增派生类并注册；
//        若要让新事件参与正常随机选型或 F6 演示，还要同步补 EventType、
//        eventName 和相应的选型/演示列表；
//      · 同时只允许一个事件生效，避免“事件叠加后倍率/计时互相覆盖”；
//      · 波次翻倍仍由 WaveManager 读取 nextWaveDoubled 执行，
//        这是事件与波次之间保留的一条数据约定。
// =============================================================================
#pragma once

#include "FactoryRegistry.h"
#include "../core/Types.h"

#include <memory>

namespace cwd {

class WaveManager;
class MonsterManager;
class TowerManager;
class Map;
class Effects;
struct GameState;

// 给事件使用的窄上下文：不传 Game*，事件只能操作这里列出的模块。
// 按值传递很便宜（六个引用），各成员函数通过引用修改真实对象。
struct EventContext {
    GameState& state;
    WaveManager& waves;
    MonsterManager& monsters;
    TowerManager& towers;
    Map& map;
    Effects& effects;
};

class GameEvent {
public:
    virtual ~GameEvent() = default;

    virtual EventType type() const = 0;

    // 事件开始时调用一次：写状态、提示、必要时直接改地图/怪物/塔。
    virtual void onStart(EventContext& ctx) = 0;

    // 新波次开始。只有跨波次的事件（例如论文查重等待下一波）才需要处理。
    virtual void onWaveStart(EventContext& ctx) { (void)ctx; }

    // 波次清空、进入准备阶段时调用。
    virtual void onWaveEnd(EventContext& ctx) { (void)ctx; }

    // 论文查重弹窗：Y 接受 / N 拒绝。
    virtual void onChoice(bool accepted, EventContext& ctx) {
        (void)accepted;
        (void)ctx;
    }

    virtual void update(float dt, EventContext& ctx) {
        (void)dt;
        (void)ctx;
    }

    // 返回 true 后 EventSystem 会销毁该事件并复位共享字段。
    virtual bool finished() const = 0;
};

class EventSystem {
public:
    EventSystem();

    void reset();

    // 进入战斗波次时调用。若当前事件还在等待下一波，会先通知它。
    void onWaveStart(EventContext& ctx, float time);
    void onWaveEnd(EventContext& ctx);
    void update(float dt, EventContext& ctx);
    void onChoice(bool accepted, EventContext& ctx);

    // 验收演示用：按 F6 为“下一波”预约随机事件（循环六种，沿用波次出现条件）。
    // 战斗中按会给当前波的下一波预约；准备阶段按会给即将开始的这一波预约。
    void queueDemoEvent(GameState& state);

    bool hasActiveEvent() const { return active_ != nullptr; }
    EventType activeType() const {
        return active_ ? active_->type() : EventType::None;
    }

private:
    EventType rollType(const EventContext& ctx, float time) const;
    void startEvent(EventType type, EventContext& ctx);
    void reapFinished(EventContext& ctx);
    void clearSharedState(EventContext& ctx) const;

    FactoryRegistry<EventType, GameEvent> registry_;
    std::unique_ptr<GameEvent> active_;
    EventType forcedNext_ = EventType::None;
    int demoIndex_ = -1;
};

} // namespace cwd
