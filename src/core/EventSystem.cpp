// =============================================================================
//  EventSystem.cpp  ·  六种事件的实现与事件系统调度
// =============================================================================
#include "EventSystem.h"

#include "../core/Config.h"
#include "../core/Map.h"
#include "../core/Renderer.h"
#include "../monster/Effects.h"
#include "../monster/MonsterManager.h"
#include "../tower/TowerManager.h"
#include "../ui/GameState.h"
#include "../ui/WaveManager.h"

#include <algorithm>
#include <string>

namespace cwd {
namespace {

// ---- 具体事件 ----------------------------------------------------------------

// 突击测验：15 秒内怪物移速 +30%，击杀灵感翻倍；计时结束自动复位。
class QuizEvent final : public GameEvent {
public:
    EventType type() const override { return EventType::Quiz; }

    void onStart(EventContext& ctx) override {
        GameState& s = ctx.state;
        s.eventType = EventType::Quiz;
        s.eventTimer = 15.0f;
        s.speedMult = 1.30f;
        s.goldMult = 2.0f;
        s.showBanner(L"【突击测验】", 2.2f);
        s.toast(L"15 秒内怪物移速 +30%，但击杀灵感翻倍！", 3.2f);
    }

    void update(float dt, EventContext& ctx) override {
        GameState& s = ctx.state;
        if (finished_) return;
        s.eventTimer -= dt;
        if (s.eventTimer > 0.0f) return;
        s.eventTimer = 0.0f;
        s.speedMult = 1.0f;
        s.goldMult = 1.0f;
        finished_ = true;
        s.toast(L"突击测验结束，怪物恢复正常", 2.0f);
    }

    bool finished() const override { return finished_; }

private:
    bool finished_ = false;
};

// 宿舍断网：随机封锁一条路线，本波怪物只走另一条路。
class NetworkDownEvent final : public GameEvent {
public:
    EventType type() const override { return EventType::NetworkDown; }

    void onStart(EventContext& ctx) override {
        GameState& s = ctx.state;
        s.eventType = EventType::NetworkDown;
        const int route =
            (Renderer::noise01(3, s.waveNo, 9) < 0.5f) ? 0 : 1;
        s.eventRoute = route;
        ctx.waves.blockRoute(route, s);
        s.showBanner(L"【宿舍断网】", 2.2f);
        s.toast(route == 0 ? L"主路断网，本波怪物只走侧门"
                           : L"侧门断网，本波怪物只走主路",
                3.2f);
    }

    void onWaveEnd(EventContext&) override { finished_ = true; }

    bool finished() const override { return finished_; }

private:
    bool finished_ = false;
};

// 替考风波：刷 1~2 只变异 BOSS，击杀后掉落高级塔。属于即时事件。
class SubstituteEvent final : public GameEvent {
public:
    EventType type() const override { return EventType::Substitute; }

    void onStart(EventContext& ctx) override {
        GameState& s = ctx.state;
        s.eventType = EventType::Substitute;
        const int count =
            1 + ((Renderer::noise01(4, s.waveNo, 13) < 0.5f) ? 1 : 0);
        for (int i = 0; i < count; ++i) {
            ctx.monsters.spawnSubstituteBoss(i % 2);
        }
        s.showBanner(L"【替考风波】", 2.2f);
        s.toast(L"变异 BOSS 混入考场！击杀后掉落高级塔", 3.2f);
    }

    bool finished() const override { return true; }
};

// 抄袭作弊：本波 35% 的非 BOSS 怪隐身，需要减速或 AOE 显形。
// 开波瞬间场上还没有新怪，所以它要持续一整波：一方面给已存活的怪标记，
// 另一方面让 MonsterManager 对本波后续刷出的怪按比例隐身，波次结束再清除。
class CheatEvent final : public GameEvent {
public:
    EventType type() const override { return EventType::Cheat; }

    void onStart(EventContext& ctx) override {
        GameState& s = ctx.state;
        s.eventType = EventType::Cheat;
        ctx.monsters.markInvisibleRandom(0.35f);
        ctx.monsters.setInvisibleSpawnFraction(0.35f);
        s.showBanner(L"【抄袭作弊】", 2.2f);
        s.toast(L"部分怪隐身了！用英语塔减速或题库塔 AOE 显形", 3.2f);
    }

    void onWaveEnd(EventContext& ctx) override {
        ctx.monsters.setInvisibleSpawnFraction(0.0f);
        finished_ = true;
    }

    bool finished() const override { return finished_; }

private:
    bool finished_ = false;
};

// 大扫除：打乱所有塔的位置。即时事件。
class CleanupEvent final : public GameEvent {
public:
    EventType type() const override { return EventType::Cleanup; }

    void onStart(EventContext& ctx) override {
        GameState& s = ctx.state;
        s.eventType = EventType::Cleanup;
        ctx.towers.shuffleAllTowers(ctx.map, s, ctx.effects);
        s.showBanner(L"【大扫除】", 2.2f);
    }

    bool finished() const override { return true; }
};

// 论文查重：提议 → 接受后等下一波 → 挑战波 30 秒限时清空 → 波次结束结算。
// 状态机写在一个类里，避免 EventSystem / Game / WaveManager 三处各自记标志。
class PlagiarismEvent final : public GameEvent {
public:
    EventType type() const override { return EventType::Plagiarism; }

    void onStart(EventContext& ctx) override {
        GameState& s = ctx.state;
        phase_ = Phase::Offered;
        s.eventType = EventType::Plagiarism;
        s.plagiarismOffer = true;
        s.nextWaveDoubled = 0;
        s.showBanner(L"【论文查重】", 2.2f);
        s.toast(L"是否接受限时挑战？（Y 接受 / N 拒绝）", 3.2f);
    }

    void onWaveStart(EventContext& ctx) override {
        if (phase_ != Phase::AwaitingWave) return;
        GameState& s = ctx.state;
        phase_ = Phase::Running;
        s.eventType = EventType::Plagiarism;
        s.eventTimer = 30.0f;
        s.showBanner(L"【论文查重】限时挑战", 2.2f);
        s.toast(L"30 秒内清空本波怪物，奖励免死金牌", 3.0f);
    }

    void onChoice(bool accepted, EventContext& ctx) override {
        if (phase_ != Phase::Offered) return;
        GameState& s = ctx.state;
        s.plagiarismOffer = false;
        s.eventType = EventType::None;
        if (accepted) {
            s.nextWaveDoubled = 1;
            s.toast(L"接受挑战：下一波怪物翻倍，30 秒内清空 +10 耐久", 3.2f);
            phase_ = Phase::AwaitingWave;
        } else {
            s.toast(L"拒绝了论文查重挑战", 2.0f);
            phase_ = Phase::Finished;
        }
    }

    void onWaveEnd(EventContext& ctx) override {
        GameState& s = ctx.state;
        if (phase_ == Phase::Offered) {
            // 本波结束仍未选择：自动放弃，避免弹窗跨波残留。
            s.plagiarismOffer = false;
            s.eventType = EventType::None;
            s.toast(L"本波未选择，论文查重挑战视为放弃", 2.2f);
            phase_ = Phase::Finished;
            return;
        }
        if (phase_ != Phase::Running) return;

        if (s.eventTimer > 0.0f) {
            s.maxHp += 10;
            s.hp = std::min(s.maxHp, s.hp + 10);
            s.showBanner(L"免死金牌！答卷耐久 +10", 3.0f);
            s.toast(L"限时清空成功，获得免死金牌", 3.0f);
        } else {
            s.toast(L"论文查重超时，挑战失败", 2.5f);
        }
        s.eventType = EventType::None;
        s.eventTimer = 0.0f;
        phase_ = Phase::Finished;
    }

    void update(float dt, EventContext& ctx) override {
        if (phase_ != Phase::Running) return;
        GameState& s = ctx.state;
        if (s.eventTimer <= 0.0f) return;
        s.eventTimer = std::max(0.0f, s.eventTimer - dt);
    }

    bool finished() const override { return phase_ == Phase::Finished; }

private:
    enum class Phase { Offered, AwaitingWave, Running, Finished };

    Phase phase_ = Phase::Offered;
};

bool isRandomEventEligible(EventType type, int waveNo, int routeMask) {
    if (type == EventType::None || waveNo < 2) return false;
    if (type == EventType::Substitute && waveNo < 6) return false;
    // 宿舍断网必须封锁“两条都有怪”的路线之一；单路波次触发会直接清空整波。
    if (type == EventType::NetworkDown && (routeMask & 0x3) != 0x3) return false;
    return true;
}

} // namespace

EventSystem::EventSystem() {
    registry_.registerType<QuizEvent>(EventType::Quiz);
    registry_.registerType<NetworkDownEvent>(EventType::NetworkDown);
    registry_.registerType<SubstituteEvent>(EventType::Substitute);
    registry_.registerType<CheatEvent>(EventType::Cheat);
    registry_.registerType<PlagiarismEvent>(EventType::Plagiarism);
    registry_.registerType<CleanupEvent>(EventType::Cleanup);
}

void EventSystem::reset() {
    active_.reset();
    forcedNext_ = EventType::None;
    demoIndex_ = -1;
}

EventType EventSystem::rollType(const EventContext& ctx, float time) const {
    GameState& s = ctx.state;
    if (s.waveNo < 2) return EventType::None;

    // 触发概率与选型顺序：先掷 35% 的“是否触发”，再按波次/时间决定种类。
    const float roll = Renderer::noise01(
        s.waveNo, static_cast<int>(time * 1000.0f), 1);
    if (roll >= config::kEventChance) return EventType::None;

    static const EventType types[6] = {
        EventType::Quiz,       EventType::NetworkDown,
        EventType::Substitute, EventType::Cheat,
        EventType::Plagiarism, EventType::Cleanup};
    int index = static_cast<int>(
        Renderer::noise01(s.waveNo, 2, 5) * 6.0f);
    index = std::clamp(index, 0, 5);
    EventType type = types[index];
    const int routeMask = ctx.waves.usedRouteMask();
    // 替考风波（变异 BOSS）前期太致命，第 6 波起才会出现；早期改触发突击测验。
    if (!isRandomEventEligible(type, s.waveNo, routeMask)) {
        // 沿用“用突击测验替代不可用事件”的既有做法，保证本波仍有一个事件。
        type = EventType::Quiz;
    }
    return type;
}

void EventSystem::startEvent(EventType type, EventContext& ctx) {
    if (type == EventType::None || !registry_.contains(type)) return;

    std::unique_ptr<GameEvent> event = registry_.create(type);
    event->onStart(ctx);
    if (event->finished()) {
        // 替考/大扫除这类即时事件没有持续状态，提示放完即可收场；
        // 抄袭作弊需要持续整波，不在这里收场。
        clearSharedState(ctx);
        return;
    }
    active_ = std::move(event);
}

void EventSystem::onWaveStart(EventContext& ctx, float time) {
    if (active_) {
        // 上一波留下来的跨波事件（论文查重等）先进入本波阶段。
        active_->onWaveStart(ctx);
        reapFinished(ctx);
        return;
    }

    EventType type = forcedNext_;
    forcedNext_ = EventType::None;
    if (type != EventType::None &&
        !isRandomEventEligible(type, ctx.state.waveNo,
                               ctx.waves.usedRouteMask())) {
        type = EventType::None;
    }
    if (type == EventType::None) {
        type = rollType(ctx, time);
    }
    startEvent(type, ctx);
}

void EventSystem::onWaveEnd(EventContext& ctx) {
    if (!active_) return;
    active_->onWaveEnd(ctx);
    reapFinished(ctx);
}

void EventSystem::update(float dt, EventContext& ctx) {
    if (!active_) return;
    active_->update(dt, ctx);
    reapFinished(ctx);
}

void EventSystem::onChoice(bool accepted, EventContext& ctx) {
    if (!active_) return;
    active_->onChoice(accepted, ctx);
    reapFinished(ctx);
}

void EventSystem::queueDemoEvent(GameState& state) {
    if (state.phase != Phase::Running) {
        return;
    }
    // 准备阶段：当前 waveNo 就是即将开始的波次；战斗中：下一波是 waveNo + 1。
    const int targetWave = state.inPrep ? state.waveNo : state.waveNo + 1;
    if (targetWave < 2) {
        state.toast(L"第 2 波起才会出现随机事件，先守过第一波", 2.2f);
        return;
    }
    if (active_) {
        state.toast(L"当前事件尚未结束，下一波事件无法预约", 1.8f);
        return;
    }

    static const EventType types[6] = {
        EventType::Quiz,       EventType::NetworkDown,
        EventType::Substitute, EventType::Cheat,
        EventType::Plagiarism, EventType::Cleanup};
    for (int step = 0; step < 6; ++step) {
        demoIndex_ = (demoIndex_ + 1) % 6;
        const EventType type = types[demoIndex_];
        // 预约时还不知道下一波是否双路都有怪（NetworkDown 的路线条件），
        // 所以这里只检查波次条件；开波时会再按真实路线计划校验一次。
        if (!isRandomEventEligible(type, targetWave, 0x3)) continue;
        forcedNext_ = type;
        state.toast(std::wstring(L"演示：下一波随机事件 → ") +
                        eventName(type) + L"（再按 F6 换下一个）",
                    2.6f);
        return;
    }
    state.toast(L"当前波次没有可预约的随机事件", 2.0f);
}

void EventSystem::reapFinished(EventContext& ctx) {
    if (!active_ || !active_->finished()) return;
    clearSharedState(ctx);
    active_.reset();
}

void EventSystem::clearSharedState(EventContext& ctx) const {
    GameState& s = ctx.state;
    s.eventType = EventType::None;
    s.eventTimer = 0.0f;
    s.eventRoute = -1;
    s.plagiarismOffer = false;
    s.speedMult = 1.0f;
    s.goldMult = 1.0f;
    s.nextWaveDoubled = 0;
}

} // namespace cwd
