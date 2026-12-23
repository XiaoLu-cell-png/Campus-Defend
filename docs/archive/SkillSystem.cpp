// =============================================================================
//  [归档] 旧版“空格定身技能”的实现：当前未编译、未接入游戏。
//         以下流程只代表当时设计，不代表当前玩法。
//  ---------------------------------------------------------------------------
//  SkillSystem.cpp  ·  全局技能「静」的实现
//  ---------------------------------------------------------------------------
//  一次完整的技能流程：
//      空格 → askQuestion() 出题（十以内加减法，结果 0..10）
//           → 答题框打开，Game 会把模拟停住（state.phase 仍是 Running）
//           → submit() 判分
//                对：freezeTimer_ = 5，全场定身，「静」字浮现在地图正中
//                错：换一道题，红框提示，可以继续答
//           → update() 把 5 秒倒计时扣完，drawFreeze() 自动淡出
// =============================================================================
#include "SkillSystem.h"

#include "../core/Config.h"
#include "../core/Theme.h"
#include "../ui/GameState.h"

#include <algorithm>
#include <cmath>

namespace cwd {

SkillSystem::SkillSystem() : rng_(20251211u) { reset(); }

void SkillSystem::reset() {
    quizOpen_ = false;
    question_.clear();
    input_.clear();
    answer_ = 0;
    blink_ = 0.0f;
    wrongTimer_ = 0.0f;
    freezeTimer_ = 0.0f;
    castPulse_ = 0.0f;
    for (int i = 0; i < 256; ++i) prevKey_[i] = false;
}

// =============================================================================
//  出题 / 判分
// =============================================================================
void SkillSystem::askQuestion() {
    std::uniform_int_distribution<int> coin(0, 1);

    if (coin(rng_) == 0) {
        // 加法：两个加数都 ≥1，和不超过 10。
        std::uniform_int_distribution<int> first(1, 9);
        const int a = first(rng_);
        std::uniform_int_distribution<int> second(1, 10 - a);
        const int b = second(rng_);
        answer_ = a + b;
        question_ = std::to_wstring(a) + L" + " + std::to_wstring(b);
    } else {
        // 减法：被减数 2..10，差不会小于 0。
        std::uniform_int_distribution<int> first(2, 10);
        const int a = first(rng_);
        std::uniform_int_distribution<int> second(0, a);
        const int b = second(rng_);
        answer_ = a - b;
        question_ = std::to_wstring(a) + L" - " + std::to_wstring(b);
    }
}

void SkillSystem::trigger(GameState& state) {
    if (quizOpen_) return;
    if (freezeTimer_ > 0.0f) {
        state.toast(L"「静」还在生效，等它散场", 1.2f);
        return;
    }

    askQuestion();
    input_.clear();
    blink_ = 0.0f;
    wrongTimer_ = 0.0f;
    quizOpen_ = true;
    state.toast(L"答对这道题，就能让时间静止", 1.8f);
}

void SkillSystem::submit(GameState& state) {
    if (input_.empty()) return;

    int value = 0;
    for (const wchar_t ch : input_) value = value * 10 + (ch - L'0');

    if (value == answer_) {
        quizOpen_ = false;
        input_.clear();
        cast(state);
        return;
    }

    // 答错不关闭答题框：换一道题，红色提示 1 秒，可以继续答。
    askQuestion();
    input_.clear();
    wrongTimer_ = 1.0f;
    state.toast(L"答错了，换一道题再试", 1.4f);
}

void SkillSystem::cast(GameState& state) {
    freezeTimer_ = kFreezeSeconds;
    castPulse_ = 0.9f;
    state.toast(L"「静」· 全场怪物静止 5 秒", 2.3f);
}

// =============================================================================
//  输入
// =============================================================================
bool SkillSystem::pressed(int virtualKey) {
    if (virtualKey <= 0 || virtualKey >= 256) return false;
    const bool down = (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
    const bool hit = down && !prevKey_[virtualKey];
    prevKey_[virtualKey] = down;
    return hit;
}

void SkillSystem::handleInput(GameState& state) {
    if (!quizOpen_) return;

    for (int d = 0; d <= 9; ++d) {
        if (pressed('0' + d) || pressed(VK_NUMPAD0 + d)) {
            if (input_.size() < 3) {
                input_.push_back(static_cast<wchar_t>(L'0' + d));
            }
        }
    }

    if (pressed(VK_BACK) && !input_.empty()) input_.pop_back();

    if (pressed(VK_RETURN)) {
        submit(state);
        return;
    }

    if (pressed(VK_ESCAPE)) {
        quizOpen_ = false;
        input_.clear();
        state.toast(L"放弃了这次「静」", 1.2f);
    }
}

// =============================================================================
//  推进
// =============================================================================
void SkillSystem::update(float dt) {
    blink_ += dt;
    if (wrongTimer_ > 0.0f) wrongTimer_ = std::max(0.0f, wrongTimer_ - dt);
    if (castPulse_ > 0.0f) castPulse_ = std::max(0.0f, castPulse_ - dt);

    // 定身按真实时间走：游戏开 3× 加速也不会变成 1.6 秒。
    if (freezeTimer_ > 0.0f) {
        freezeTimer_ = std::max(0.0f, freezeTimer_ - dt);
    }
}

// =============================================================================
//  绘制
// =============================================================================
void SkillSystem::draw(Renderer& renderer, float time) const {
    (void)time;
    drawFreeze(renderer);
    drawQuiz(renderer);
}

void SkillSystem::drawFreeze(Renderer& renderer) const {
    if (freezeTimer_ <= 0.0f) return;

    const float elapsed = kFreezeSeconds - freezeTimer_;
    const float fadeIn = std::min(1.0f, elapsed / 0.28f);
    const float fadeOut = std::min(1.0f, freezeTimer_ / 0.8f);
    const float alpha = std::clamp(std::min(fadeIn, fadeOut), 0.0f, 1.0f);

    const Vec2 center{config::kMapX + config::kMapW * 0.5f,
                      config::kMapY + config::kMapH * 0.5f};

    // 地图铺一层冷色，直观表示“时间被冻住了”。
    renderer.fillRoundRect({config::kMapX, config::kMapY, config::kMapW,
                            config::kMapH},
                           10.0f, withAlpha(0xFFDCE9F2, 0.34f * alpha));

    // 两圈慢慢扩散的涟漪。
    for (int i = 0; i < 2; ++i) {
        const float phase = std::fmod(elapsed * 0.55f + static_cast<float>(i) * 0.5f,
                                      1.0f);
        const float radius = 70.0f + phase * 300.0f;
        renderer.strokeCircle(center, radius,
                              withAlpha(theme::kBlue, (1.0f - phase) * 0.45f * alpha),
                              2.0f);
    }

    // 正中的「静」字：放大一档做“印章砸下”的感觉。
    const float pop = 1.0f + 0.10f * (1.0f - fadeIn) + 0.05f * (castPulse_ / 0.9f);
    const float side = 430.0f * pop;
    const RectF box{center.x - side * 0.5f, center.y - side * 0.5f, side, side};
    renderer.text(L"静", box, 190.0f, withAlpha(theme::kInk, 0.88f * alpha),
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSerif, true);
    renderer.text(L"静", box, 190.0f, withAlpha(theme::kBlue, 0.28f * alpha),
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSerif, true);

    // 剩余秒数。
    const int seconds = static_cast<int>(std::ceil(freezeTimer_));
    const std::wstring label = L"全场定身 " + std::to_wstring(seconds) + L" 秒";
    const RectF labelBox{center.x - 150.0f, center.y + 128.0f, 300.0f, 26.0f};
    renderer.text(label, labelBox, 12.0f, withAlpha(theme::kBlue, 0.95f * alpha),
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans, true);
}

void SkillSystem::drawQuiz(Renderer& renderer) const {
    if (!quizOpen_) return;

    // 全屏压暗，答题时只留这张卡。
    renderer.fillRect({0.0f, 0.0f, static_cast<float>(theme::kCanvasW),
                       static_cast<float>(theme::kCanvasH)},
                      withAlpha(theme::kInk, 0.42f));

    const float w = 620.0f;
    const float h = 300.0f;
    const RectF panel{(static_cast<float>(theme::kCanvasW) - w) * 0.5f,
                      (static_cast<float>(theme::kCanvasH) - h) * 0.5f, w, h};

    renderer.shadow(panel, 18.0f, 26.0f, 0x33000000, 10.0f);
    renderer.fillRoundRect(panel, 18.0f, theme::kCard);
    renderer.strokeRoundRect(panel, 18.0f,
                             withAlpha(theme::kLineStrong, 0.95f), 1.6f);

    // 卡片头
    renderer.fillRoundRect({panel.x, panel.y, panel.w, 60.0f}, 18.0f,
                           theme::kPaperDeep);
    renderer.line({panel.x + 24.0f, panel.y + 60.0f},
                  {panel.right() - 24.0f, panel.y + 60.0f},
                  withAlpha(theme::kLine, 0.9f), 1.0f);
    renderer.text(L"静 · 时间静止", {panel.x + 28.0f, panel.y, 320.0f, 60.0f},
                  16.0f, theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSerif, true);
    renderer.text(L"答对即定身全场 5 秒",
                  {panel.right() - 268.0f, panel.y, 240.0f, 60.0f}, 8.8f,
                  theme::kInkSoft, TextAlign::Right, TextVAlign::Middle,
                  theme::kFontSans, false);

    // 提示行
    renderer.text(wrongTimer_ > 0.0f ? L"答错了，换了一道题，再算一次"
                                     : L"十以内加减法，算一算等于多少",
                  {panel.x, panel.y + 68.0f, panel.w, 20.0f}, 9.0f,
                  wrongTimer_ > 0.0f ? theme::kRedDeep : theme::kInkSoft,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans,
                  false);

    // 题目
    const std::wstring title = question_ + L" = ?";
    renderer.text(title, {panel.x, panel.y + 96.0f, panel.w, 64.0f}, 42.0f,
                  theme::kInk, TextAlign::Center, TextVAlign::Middle,
                  theme::kFontMono, true);

    // 输入框
    const RectF field{panel.cx() - 110.0f, panel.y + 172.0f, 220.0f, 58.0f};
    renderer.fillRoundRect(field, 12.0f, 0xFFFFFDF7);
    renderer.strokeRoundRect(field, 12.0f,
                             wrongTimer_ > 0.0f
                                 ? withAlpha(theme::kRed, 0.95f)
                                 : withAlpha(theme::kGold, 0.95f),
                             wrongTimer_ > 0.0f ? 2.0f : 1.6f);

    const bool caretOn = std::fmod(blink_, 1.0f) < 0.55f;
    std::wstring shown = input_;
    if (caretOn) shown += L"|";
    renderer.text(shown, field, 24.0f, theme::kInk, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontMono, true);

    // 操作提示
    renderer.text(L"数字键输入　回车提交　退格删除　Esc 放弃",
                  {panel.x, panel.y + 242.0f, panel.w, 20.0f}, 8.6f,
                  theme::kInkFaint, TextAlign::Center, TextVAlign::Middle,
                  theme::kFontSans, false);
}

} // namespace cwd