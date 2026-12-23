// =============================================================================
//  [归档] 旧版“空格定身技能”的快照：当前未编译、未接入游戏。
//         以下规则与模块边界只代表当时设计，不代表当前玩法。
//  ---------------------------------------------------------------------------
//  SkillSystem.h  ·  全局技能「静」：按空格答题，答对即定身全场 5 秒
//  ---------------------------------------------------------------------------
//  规则（对应需求）：
//      1. 战斗中按一下空格 → 弹出一道十以内加减法；
//      2. 数字键输入、回车提交、退格删除、Esc 放弃；
//      3. 答对 → 场上所有怪物禁止行动 5 秒，地图正中浮出一个「静」字；
//      4. 5 秒后「静」字自动淡出消失。
//
//  模块边界：
//      · 只认识 GameState（写提示语）和 Renderer（画答题框与「静」字）；
//      · 不直接改怪物数据：定身由 Game 在 update 里“跳过 MonsterManager::update”
//        实现，所以 BOSS、失忆怪的净化、眩晕抗性都绕不过去，也不会有漏网的怪；
//      · 键盘状态自己维护，避免和 Game::keyPressed 的抖动逻辑互相污染。
// =============================================================================
#pragma once

#include "../core/Renderer.h"
#include "../core/Types.h"

#include <random>
#include <string>

namespace cwd {

struct GameState;

class SkillSystem {
public:
    SkillSystem();

    // 重开一局时调用：清掉答题框、定身计时和残留输入。
    void reset();

    // 按下空格时调用：没在答题、也没在定身中，就出一道十以内加减法。
    void trigger(GameState& state);

    // 答题期间每帧调用（Game 会在答题时屏蔽其它输入）。
    void handleInput(GameState& state);

    void update(float dt);
    void draw(Renderer& renderer, float time) const;

    bool quizOpen() const { return quizOpen_; }
    bool freezing() const { return freezeTimer_ > 0.0f; }
    float freezeRemain() const { return freezeTimer_; }

private:
    void askQuestion();
    void submit(GameState& state);
    void cast(GameState& state);
    bool pressed(int virtualKey);

    void drawFreeze(Renderer& renderer) const;
    void drawQuiz(Renderer& renderer) const;

    std::mt19937 rng_;

    // ---- 答题 ----
    bool quizOpen_ = false;
    std::wstring question_;
    int answer_ = 0;
    std::wstring input_;
    float blink_ = 0.0f;      // 光标闪烁
    float wrongTimer_ = 0.0f; // 答错时红框提示的剩余时间

    // ---- 定身 ----
    static constexpr float kFreezeSeconds = 5.0f;
    float freezeTimer_ = 0.0f;
    float castPulse_ = 0.0f;  // 刚放出来时的强调动画

    // ---- 键盘 ----
    bool prevKey_[256] = {};
};

} // namespace cwd