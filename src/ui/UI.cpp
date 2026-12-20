// =============================================================================
//  UI.cpp  ·  D 模块的“看得见的部分”
//  ---------------------------------------------------------------------------
//  页面结构：
//      顶部：校名 + 波次 + 剩余 + 耐久 + 灵感
//      左侧：10×18 考场地图
//      右侧：六张建造卡 + 选中详情 + 提前开波
//      底部：操作提示 + 下一只怪
//  所有文字都走 Renderer::text，换分辨率不糊。
// =============================================================================
#include "UI.h"

#include "../core/Theme.h"
#include "../monster/Monster.h"
#include "../tower/TowerCatalog.h"
#include "../tower/TowerManager.h"
#include "WaveManager.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace cwd {
namespace {

constexpr float kW = 1440.0f;
constexpr float kH = 810.0f;
constexpr float kPanelX = config::kPanelX;
constexpr float kPanelY = config::kPanelY;
constexpr float kPanelW = config::kPanelW;
constexpr float kPanelH = config::kPanelH;

RectF cardRect(int index) {
    const int col = index % 2;
    const int row = index / 2;
    return {kPanelX + 16.0f + col * 198.0f, 170.0f + row * 108.0f, 186.0f,
            96.0f};
}

RectF sellRect() { return {1234.0f, 584.0f, 124.0f, 28.0f}; }
RectF upgradeRect() { return {1100.0f, 584.0f, 120.0f, 28.0f}; }
RectF skipRect() { return {kPanelX + 16.0f, 640.0f, 386.0f, 42.0f}; }
RectF helpRect() { return {1368.0f, 32.0f, 34.0f, 34.0f}; }
RectF shovelRect() { return {318.0f, 28.0f, 116.0f, 58.0f}; }
RectF scopeRect() { return {442.0f, 28.0f, 116.0f, 58.0f}; }
RectF speedRect() { return {566.0f, 28.0f, 82.0f, 58.0f}; }
RectF startRect() { return {550.0f, 508.0f, 340.0f, 66.0f}; }
RectF restartRect() { return {630.0f, 548.0f, 180.0f, 48.0f}; }
RectF endlessRect() { return {420.0f, 548.0f, 180.0f, 48.0f}; }
RectF resumeRect() { return {630.0f, 424.0f, 180.0f, 46.0f}; }
RectF closeHelpRect() { return {1124.0f, 146.0f, 34.0f, 34.0f}; }
RectF helpCardRect() { return {270.0f, 122.0f, 900.0f, 566.0f}; }

std::wstring percentText(float ratio) {
    return std::to_wstring(static_cast<int>(std::lround(ratio * 100.0f))) + L"%";
}

// 射程保留一位小数（例如 2.5），避免整数除法把 2.5 显示成 2。
std::wstring rangeText(float cells) {
    const int t = static_cast<int>(std::lround(cells * 10.0f));
    return std::to_wstring(t / 10) + L"." + std::to_wstring(t % 10);
}

// DPS 估算：伤害 / 攻击间隔，便于玩家横向比较塔的输出。
int dpsOf(const TowerStats& s) {
    if (s.interval <= 0.0f) return 0;
    const int shots = s.programShots > 1 ? s.programShots : 1;
    return static_cast<int>(std::lround(s.damage * shots / s.interval));
}

std::wstring timeText(float seconds) {
    const int total = static_cast<int>(std::max(0.0f, seconds));
    const int minutes = total / 60;
    const int secs = total % 60;
    std::wstring out = std::to_wstring(minutes) + L":";
    if (secs < 10) out += L"0";
    out += std::to_wstring(secs);
    return out;
}

std::wstring bonusTag(const TowerStats& s) {
    const float values[4] = {s.bonus.vsProcrastinator, s.bonus.vsSleepy,
                             s.bonus.vsForgetful, s.bonus.vsBoss};
    static const wchar_t* names[4] = {L"拖", L"困", L"忘", L"挂"};
    for (int i = 0; i < 4; ++i) {
        if (values[i] > 1.001f) {
            return std::wstring(L"克 ") + names[i] + L" +" +
                   std::to_wstring(
                       static_cast<int>(std::lround((values[i] - 1.0f) * 100))) +
                   L"%";
        }
    }
    return L"";
}

std::uint32_t fgFor(bool active) {
    return active ? theme::kInk : theme::kInkFaint;
}

} // namespace

// =============================================================================
//  总入口
// =============================================================================
void UI::draw(Renderer& renderer, const GameState& state, const Map& map,
              const TowerManager& towers, const WaveManager& waves,
              const Vec2& mouse, float time, const ProfileData& profile,
              const std::wstring& profileNotice) {
    if (state.phase == Phase::Ready) {
        drawStartScreen(renderer, state, time, profile, profileNotice);
        return;
    }

    drawTopBar(renderer, state, waves, mouse, time);
    drawBossBar(renderer, state, time);
    drawMapHover(renderer, state, map);
    drawPanel(renderer, state, map, towers, waves, mouse, time);
    drawStatusBar(renderer, state, waves, time);
    drawBanners(renderer, state, time);
    drawEventHUD(renderer, state, time);

    if (state.phase == Phase::Paused) {
        drawPauseScreen(renderer, state, time);
    }
    if (state.phase == Phase::Won || state.phase == Phase::Lost) {
        drawResultScreen(renderer, state, time, profile, profileNotice);
    }
    if (state.helpOpen) {
        drawHelpOverlay(renderer, state, time);
    }
}

// =============================================================================
//  顶部 HUD
// =============================================================================
void UI::drawTopBar(Renderer& renderer, const GameState& state,
                    const WaveManager& waves, const Vec2& mouse, float time) {
    (void)time;
    // 夜空渐变顶栏 + 金色发丝底线
    renderer.gradientRect({0.0f, 0.0f, kW, 112.0f}, 0xFF182B45, 0xFF0B1526);
    renderer.fillRect({0.0f, 0.0f, kW, 2.0f}, withAlpha(theme::kGoldPale, 0.16f));
    renderer.line({0.0f, 112.0f}, {kW, 112.0f}, withAlpha(theme::kGold, 0.38f),
                  1.4f);
    renderer.line({0.0f, 113.6f}, {kW, 113.6f}, withAlpha(theme::kLine, 0.8f),
                  1.0f);

    // 校徽式印章（带柔光）
    const Vec2 seal{68.0f, 52.0f};
    renderer.glow(seal, 42.0f, theme::kGold, 0.75f);
    renderer.fillCircle(seal, 26.0f, 0xFF2E2413);
    renderer.strokeCircle(seal, 26.0f, withAlpha(theme::kGold, 0.95f), 1.8f);
    renderer.strokeCircle(seal, 21.0f, withAlpha(theme::kGold, 0.45f), 0.9f);
    renderer.text(L"守", {seal.x - 22.0f, seal.y - 22.0f, 44.0f, 44.0f},
                  22.0f, theme::kGoldPale, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSerif, true);

    renderer.text(L"校园文字防线", {107.8f, 26.4f, 340.0f, 34.0f}, 25.0f,
                  withAlpha(0xFF040912, 0.75f), TextAlign::Left,
                  TextVAlign::Middle, theme::kFontSerif, true);
    renderer.text(L"校园文字防线", {106.0f, 24.0f, 340.0f, 34.0f}, 25.0f,
                  theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSerif, true);
    renderer.text(L"文字塔防 · 期末考场", {108.0f, 57.0f, 300.0f, 16.0f}, 9.5f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    renderer.line({108.0f, 82.0f}, {296.0f, 82.0f},
                  withAlpha(theme::kGold, 0.55f), 1.0f);
    renderer.fillCircle({303.0f, 82.0f}, 2.0f, theme::kGold);

    // 工具按钮：铲子 / 瞄准镜（带图标圆徽 + 激活辉光）
    auto drawTool = [&](const RectF& r, bool on, const wchar_t* icon,
                        const wchar_t* title, const wchar_t* sub,
                        std::uint32_t accent, std::uint32_t wash) {
        const bool hov = r.contains(mouse);
        if (on) renderer.glowRoundRect(r, 10.0f, 5.0f, accent, 0.75f);
        renderer.gradientRoundRect(
            r, 10.0f,
            on ? mixColor(theme::kCardLight, accent, 0.22f)
               : (hov ? theme::kCardHover : theme::kCard),
            on ? wash : 0xFF121F33);
        renderer.strokeRoundRect(
            r, 10.0f,
            withAlpha(on ? accent : (hov ? theme::kLineStrong : theme::kLine),
                      on ? 0.95f : 0.85f),
            on ? 2.0f : 1.0f);
        const Vec2 ic{r.x + 22.0f, r.cy()};
        renderer.fillCircle(ic, 13.0f, withAlpha(accent, on ? 0.30f : 0.16f));
        renderer.strokeCircle(ic, 13.0f, withAlpha(accent, on ? 0.95f : 0.55f),
                              1.1f);
        renderer.text(icon, {ic.x - 13.0f, ic.y - 13.0f, 26.0f, 26.0f}, 15.0f,
                      on ? theme::kInk : mixColor(accent, 0xFFFFFFFF, 0.30f),
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSerif,
                      true);
        renderer.text(title, {r.x + 40.0f, r.y + 9.0f, r.w - 44.0f, 20.0f},
                      9.5f, on || hov ? theme::kInk : theme::kInkSoft,
                      TextAlign::Left, TextVAlign::Middle, theme::kFontSans,
                      true);
        renderer.text(sub, {r.x + 40.0f, r.y + 31.0f, r.w - 44.0f, 16.0f}, 7.5f,
                      on ? mixColor(accent, 0xFFFFFFFF, 0.25f) : theme::kInkFaint,
                      TextAlign::Left, TextVAlign::Middle, theme::kFontSans,
                      false);
    };
    drawTool(shovelRect(), state.tool == ToolMode::Shovel, L"铲", L"铲子 · 拆塔",
             L"点击塔拆除", theme::kGold, theme::kGoldWash);
    drawTool(scopeRect(), state.tool == ToolMode::Scope, L"瞄", L"瞄准镜 · 集火",
             state.focusTargetId >= 0 ? L"已锁定目标" : L"点击怪物锁定",
             theme::kRed, theme::kRedWash);

    // 加速按钮：1×/2×/3×/5× 循环
    {
        const RectF spd = speedRect();
        const bool hov = spd.contains(mouse);
        renderer.gradientRoundRect(spd, 10.0f,
                                   hov ? theme::kCardHover : theme::kCard,
                                   0xFF121F33);
        renderer.strokeRoundRect(
            spd, 10.0f,
            withAlpha(hov ? theme::kGoldDeep : theme::kLineStrong, 0.9f), 1.0f);
        renderer.text(L"×" + std::to_wstring(speedMultiplier(state.speedLevel)),
                      {spd.x, spd.y + 8.0f, spd.w, 26.0f}, 17.0f,
                      theme::kGold, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontMono, true);
        renderer.text(L"加速 F", {spd.x, spd.y + 34.0f, spd.w, 16.0f}, 7.5f,
                      theme::kInkFaint, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, false);
    }

    // 竖向分隔
    for (float x : {822.0f, 990.0f, 1246.0f}) {
        renderer.line({x, 28.0f}, {x, 88.0f}, withAlpha(theme::kLineStrong, 0.55f),
                      1.0f);
    }

    // 天数 · 波次（无尽模式一天 10 波）
    renderer.text(L"天数 / DAY", {660.0f, 27.0f, 140.0f, 13.0f}, 8.0f,
                  theme::kInkFaint, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    const std::wstring waveText =
        L"第 " + std::to_wstring(state.day()) + L" 天 · 第 " +
        std::to_wstring(state.waveInDay()) + L" 波";
    renderer.text(waveText, {660.0f, 39.0f, 160.0f, 26.0f}, 16.5f, theme::kInk,
                  TextAlign::Left, TextVAlign::Middle, theme::kFontMono, true);
    // 当天进度：10 格（当前波放大发光）
    for (int i = 0; i < config::kWavesPerDay; ++i) {
        const bool cleared = i + 1 < state.waveInDay();
        const bool current = i + 1 == state.waveInDay();
        const float x = 660.0f + i * 15.5f;
        if (current) {
            renderer.glow({x + 6.0f, 76.0f}, 10.0f, theme::kGold, 0.9f);
            renderer.fillRoundRect({x, 74.0f, 12.0f, 5.0f}, 2.5f, theme::kGoldPale);
        } else {
            renderer.fillRoundRect({x, 75.0f, 12.0f, 4.0f}, 2.0f,
                                   cleared ? theme::kGreen : theme::kLine);
        }
    }

    // 剩余
    renderer.text(L"剩余 / LEFT", {840.0f, 27.0f, 130.0f, 13.0f}, 8.0f,
                  theme::kInkFaint, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    renderer.text(std::to_wstring(state.remain), {840.0f, 38.0f, 60.0f, 30.0f},
                  24.0f, theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontMono, true);
    renderer.text(waves.inPreparation() ? L"准备中" : L"场上 + 未刷",
                  {880.0f, 51.0f, 96.0f, 14.0f}, 8.0f,
                  waves.inPreparation() ? theme::kGoldDeep : theme::kInkSoft,
                  TextAlign::Left, TextVAlign::Middle, theme::kFontSans,
                  false);

    // 耐久
    renderer.text(L"答卷耐久 / HP", {1006.0f, 27.0f, 220.0f, 13.0f}, 8.0f,
                  theme::kInkFaint, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    const float hpRatio = std::clamp(state.hpRatio(), 0.0f, 1.0f);
    const std::uint32_t hpColor = hpRatio < 0.3f ? theme::kRed : theme::kInk;
    renderer.text(std::to_wstring(state.hp) + L" / " +
                      std::to_wstring(state.maxHp),
                  {1006.0f, 39.0f, 220.0f, 26.0f}, 20.0f, hpColor,
                  TextAlign::Left, TextVAlign::Middle, theme::kFontMono, true);
    const RectF hpBar{1006.0f, 72.0f, 220.0f, 8.0f};
    renderer.fillRoundRect(hpBar.expanded(1.0f), 5.0f, withAlpha(theme::kLine, 0.55f));
    renderer.fillRoundRect(hpBar, 4.0f, 0x99060B14);
    if (hpRatio > 0.01f) {
        const std::uint32_t hpFill = hpRatio < 0.3f ? theme::kRed : theme::kGoldDeep;
        renderer.fillRoundRect({hpBar.x, hpBar.y, hpBar.w * hpRatio, hpBar.h},
                               4.0f, hpFill);
        renderer.fillRoundRect({hpBar.x + 1.5f, hpBar.y + 1.2f,
                                std::max(0.0f, hpBar.w * hpRatio - 3.0f), 2.2f},
                               1.1f, 0x50FFFFFF);
    }

    // 灵感
    renderer.text(L"灵感 / POINT", {1254.0f, 27.0f, 100.0f, 13.0f}, 7.6f,
                  theme::kInkFaint, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    {
        const Vec2 coin{1263.0f, 56.0f};
        renderer.glow(coin, 16.0f, theme::kGold, 0.7f);
        renderer.fillCircle(coin, 8.0f, theme::kGoldDeep);
        renderer.fillCircle(coin, 6.2f, theme::kGoldPale);
        renderer.strokeCircle(coin, 8.0f, withAlpha(0xFF8A6420, 0.9f), 1.0f);
    }
    renderer.text(std::to_wstring(state.points),
                  {1278.0f, 39.0f, 96.0f, 28.0f}, 24.0f, theme::kGold,
                  TextAlign::Left, TextVAlign::Middle, theme::kFontMono, true);

    // 帮助按钮
    {
        const bool hov = helpRect().contains(mouse);
        renderer.gradientRoundRect(helpRect(), 9.0f,
                                   hov ? theme::kCardHover : theme::kCard,
                                   0xFF121F33);
        renderer.strokeRoundRect(helpRect(), 9.0f,
                                 withAlpha(hov ? theme::kGold : theme::kLineStrong,
                                           0.9f),
                                 1.0f);
        renderer.text(L"?", helpRect(), 15.0f,
                      hov ? theme::kGoldPale : theme::kGoldDeep,
                      TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, true);
    }

    // 顶部右侧的课程标识，呼应 PPT 的课程设计页脚
    renderer.text(L"C++ COURSE PROJECT · 2026", {1080.0f, 86.0f, 250.0f, 13.0f},
                  7.5f, withAlpha(theme::kInkFaint, 0.8f), TextAlign::Right,
                  TextVAlign::Middle, theme::kFontSans, false);
}

void UI::drawBossBar(Renderer& renderer, const GameState& state, float time) {
    if (!state.bossAlive || state.bossMaxHp <= 0.0f) return;
    const float ratio = std::clamp(state.bossHp / state.bossMaxHp, 0.0f, 1.0f);
    const RectF bar{330.0f, 98.0f, 780.0f, 9.0f};

    renderer.text(L"挂科 BOSS", {228.0f, 91.0f, 96.0f, 20.0f}, 10.0f,
                  theme::kRed, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, true);
    renderer.fillRoundRect(bar.expanded(1.4f), 5.5f, 0x99060B14);
    renderer.fillRoundRect(bar, 4.5f, 0x66000000);
    if (ratio > 0.01f) {
        renderer.fillRoundRect({bar.x, bar.y, bar.w * ratio, bar.h}, 4.5f,
                               theme::kRedDeep);
        renderer.fillRoundRect({bar.x + 1.5f, bar.y + 1.4f,
                                std::max(0.0f, bar.w * ratio - 3.0f), 2.4f},
                               1.2f, 0x45FFFFFF);
    }
    const float pulse = 0.55f + 0.45f * std::sin(time * 5.0f);
    renderer.strokeRoundRect(bar.expanded(1.6f), 6.0f,
                             withAlpha(theme::kRed, 0.35f + 0.30f * pulse), 1.2f);
    renderer.text(std::to_wstring(static_cast<int>(state.bossHp)) + L" / " +
                      std::to_wstring(static_cast<int>(state.bossMaxHp)),
                  {1118.0f, 91.0f, 130.0f, 20.0f}, 8.5f, theme::kRed,
                  TextAlign::Right, TextVAlign::Middle, theme::kFontMono, true);
}

// =============================================================================
//  右侧建造面板
// =============================================================================
void UI::drawPanel(Renderer& renderer, const GameState& state, const Map& map,
                   const TowerManager& towers, const WaveManager& waves,
                   const Vec2& mouse, float time) {
    const RectF panel{kPanelX, kPanelY, kPanelW, kPanelH};
    renderer.shadow(panel, 18.0f, 16.0f, 0x55000000, 5.0f);
    renderer.gradientRoundRect(panel, 18.0f, 0xFF1F314B, 0xFF111D30);
    renderer.strokeRoundRect(panel, 18.0f, withAlpha(theme::kLineStrong, 0.6f),
                             1.2f);
    // 面板顶部内侧的暖金高光发丝线
    renderer.line({panel.x + 20.0f, panel.y + 1.0f},
                  {panel.right() - 20.0f, panel.y + 1.0f},
                  withAlpha(theme::kGoldPale, 0.28f), 1.0f);

    // 标题左侧的金色竖条
    renderer.fillRoundRect({kPanelX + 18.0f, 138.0f, 3.0f, 18.0f}, 1.5f,
                           theme::kGold);
    renderer.text(L"建造台", {kPanelX + 28.0f, 135.0f, 180.0f, 24.0f}, 16.0f,
                  theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSerif, true);
    renderer.text(L"BUILD DECK · 6", {kPanelX + 246.0f, 138.0f, 156.0f, 16.0f},
                  7.6f, theme::kInkFaint, TextAlign::Right,
                  TextVAlign::Middle, theme::kFontSans, false);

    const auto& base = baseTowerKinds();
    int hovered = -1;
    for (int i = 0; i < static_cast<int>(base.size()) && i < 6; ++i) {
        if (cardRect(i).contains(mouse)) hovered = i;
    }

    for (int i = 0; i < static_cast<int>(base.size()) && i < 6; ++i) {
        drawTowerCard(renderer, state, towers, i, base[i], hovered == i, time);
    }

    // 选中详情标题
    renderer.line({kPanelX + 18.0f, 495.0f}, {kPanelX + kPanelW - 18.0f, 495.0f},
                  withAlpha(theme::kLine, 0.85f), 1.0f);
    renderer.text(L"选中 / INSPECT", {kPanelX + 18.0f, 500.0f, 200.0f, 18.0f},
                  8.0f, theme::kInkFaint, TextAlign::Left,
                  TextVAlign::Middle, theme::kFontSans, false);

    drawSelection(renderer, state, map, towers);

    // 提前开波
    const bool canSkip = waves.inPreparation() && state.phase == Phase::Running;
    const RectF skip = skipRect();
    if (canSkip) {
        renderer.glowRoundRect(skip, 10.0f, 5.0f, theme::kGold, 0.55f);
        renderer.gradientRoundRect(skip, 10.0f, theme::kGold, theme::kGoldDeep);
        renderer.fillRoundRect({skip.x + 2.0f, skip.y + 1.6f, skip.w - 4.0f,
                                skip.h * 0.42f},
                               8.0f, 0x26FFFFFF);
    } else {
        renderer.fillRoundRect(skip, 10.0f, 0xAA0E1A2C);
        renderer.strokeRoundRect(skip, 10.0f, withAlpha(theme::kLine, 0.8f),
                                 1.0f);
    }
    renderer.text(canSkip
                      ? L"提前开波　+" + std::to_wstring(waves.skipReward()) +
                            L" 灵感"
                      : L"本波进行中 · 清场后自动结算",
                  skip, 10.5f,
                  canSkip ? 0xFF2A1C08 : theme::kInkFaint,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans, true);

    // 底部小提示：悬停卡片时显示该塔的一句话定位
    std::wstring tip = L"相邻四格可合体 · 右键取消建造";
    if (hovered >= 0 && hovered < static_cast<int>(base.size())) {
        tip = towerStats(base[hovered]).shortHint;
    }
    renderer.text(tip, {kPanelX + 18.0f, 694.0f, kPanelW - 36.0f, 26.0f}, 8.2f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    // 底部一条极细的装饰线
    renderer.line({kPanelX + 18.0f, 748.0f}, {kPanelX + kPanelW - 18.0f, 748.0f},
                  withAlpha(theme::kGold, 0.22f), 1.0f);
}

void UI::drawTowerGlyphBadge(Renderer& renderer, TowerKind kind,
                             const RectF& box, float glyphSize) {
    const std::uint32_t c = towerColor(kind);
    renderer.glowRoundRect(box, 9.0f, 4.0f, c, 0.55f);
    renderer.fillRoundRect(box, 9.0f, mixColor(theme::kPaperDeep, c, 0.22f));
    renderer.fillRoundRect({box.x + 2.0f, box.y + 2.0f, box.w - 4.0f,
                            box.h * 0.40f},
                           6.0f, 0x14FFFFFF);
    renderer.strokeRoundRect(box, 9.0f, withAlpha(c, 0.92f), 1.4f);
    renderer.text(towerGlyph(kind), box, glyphSize,
                  mixColor(c, 0xFFFFFFFF, 0.18f), TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSerif, true);
}

void UI::drawTowerCard(Renderer& renderer, const GameState& state,
                       const TowerManager& towers, int index, TowerKind kind,
                       bool hovered, float time) {
    (void)towers;
    (void)index;
    (void)time;
    RectF card = cardRect(index);
    if (hovered) card.y -= 3.0f;
    const auto& s = towerStats(kind);
    const std::uint32_t iconColor = towerColor(kind);
    const bool selected = state.buildKind == kind;
    const bool affordable = state.points >= s.cost;

    // 悬停 / 选中时轻量辉光，其余保持扁平填充以保证帧率。
    if (selected || hovered) {
        renderer.glowRoundRect(card, 10.0f, 5.0f,
                               selected ? theme::kGold : iconColor,
                               selected ? 0.7f : 0.45f);
    }
    const float tintK = selected ? 0.16f : (hovered ? 0.13f : 0.085f);
    renderer.fillRoundRect(card, 10.0f,
                           mixColor(hovered || selected ? theme::kCardLight
                                                        : theme::kCard,
                                    iconColor, tintK));
    // 顶部玻璃高光
    renderer.fillRoundRect({card.x + 2.5f, card.y + 2.5f, card.w - 5.0f,
                            card.h * 0.36f},
                           7.0f, 0x0DFFFFFF);
    renderer.strokeRoundRect(card, 10.0f,
                             withAlpha(selected ? theme::kGoldPale
                                                : (hovered ? theme::kLineStrong
                                                           : theme::kLine),
                                       selected ? 0.95f : 0.85f),
                             selected ? 2.2f : 1.0f);

    // 左侧学科色条（带一点发光）
    renderer.fillRoundRect({card.x + 5.5f, card.y + 8.0f, 3.6f, card.h - 16.0f},
                           1.8f, withAlpha(iconColor, 0.95f));

    drawTowerGlyphBadge(renderer, kind, {card.x + 14.0f, card.y + 12.0f, 40.0f,
                                         40.0f}, 23.0f);

    renderer.text(s.name, {card.x + 64.0f, card.y + 9.0f, 80.0f, 20.0f}, 13.0f,
                  theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSerif, true);

    // 费用徽章
    renderer.fillRoundRect({card.right() - 54.0f, card.y + 8.0f, 46.0f, 18.0f},
                           9.0f,
                           withAlpha(affordable ? theme::kGoldWash
                                                : theme::kRedWash,
                                     0.95f));
    const std::wstring cost = std::to_wstring(s.cost);
    renderer.text(cost, {card.right() - 46.0f, card.y + 9.0f, 32.0f, 18.0f},
                  10.0f, affordable ? theme::kGold : theme::kRed,
                  TextAlign::Right, TextVAlign::Middle, theme::kFontMono, true);
    renderer.text(L"灵", {card.right() - 13.0f, card.y + 9.0f, 10.0f, 18.0f},
                  7.0f, affordable ? theme::kGoldDeep : theme::kInkFaint,
                  TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    renderer.text(s.role, {card.x + 64.0f, card.y + 28.0f, 110.0f, 16.0f}, 8.0f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    std::wstring statLine;
    if (s.aura) {
        statLine = L"光环 +" + percentText(s.auraBonus) + L" · 范围 " +
                   rangeText(s.rangeCells);
    } else if (s.percentMaxHp > 0.0f) {
        statLine = L"全图 · " + std::to_wstring(static_cast<int>(s.interval)) +
                   L"s · 生命 " + percentText(s.percentMaxHp);
    } else if (s.damage <= 0.0f &&
               (s.slowPercent > 0.0f || s.stunDuration > 0.0f)) {
        // 纯控制塔（翻译）
        statLine = L"减速 " + percentText(s.slowPercent);
        if (s.stunDuration > 0.0f) statLine += L" · 眩晕";
    } else if (s.damage <= 0.0f) {
        // 纯肉盾塔（体 / 体测）
        statLine = L"耐久 " + std::to_wstring(s.maxHp);
    } else if (s.programShots > 1) {
        statLine = L"连发 " + std::to_wstring(s.programShots) +
                   L" · DPS " + std::to_wstring(dpsOf(s));
    } else {
        statLine = L"伤 " + std::to_wstring(static_cast<int>(s.damage)) +
                   L" · DPS " + std::to_wstring(dpsOf(s)) + L" · 射程 " +
                   rangeText(s.rangeCells);
    }
    renderer.text(statLine, {card.x + 64.0f, card.y + 48.0f, 116.0f, 16.0f},
                  8.0f, theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    const std::wstring bonus = bonusTag(s);
    std::wstring special;
    if (s.defenseAura > 0.0f) {
        special = L"减伤 " + percentText(s.defenseAura) + L" · 肉盾";
    } else if (s.healPerSecond > 0.0f) {
        special = L"回血 " +
                  std::to_wstring(static_cast<int>(s.healPerSecond)) + L"/秒";
    }
    renderer.text(bonus.empty() ? special : bonus,
                  {card.x + 64.0f, card.y + 68.0f, 112.0f, 14.0f}, 7.8f,
                  bonus.empty() ? theme::kBlue : 0xFFFF8E82,
                  TextAlign::Left, TextVAlign::Middle, theme::kFontSans, false);

    if (selected) {
        renderer.glow({card.right() - 12.0f, card.bottom() - 12.0f}, 12.0f,
                      theme::kGold, 0.9f);
        renderer.fillCircle({card.right() - 12.0f, card.bottom() - 12.0f}, 4.0f,
                            theme::kGoldPale);
    }
    if (!affordable) {
        renderer.fillRoundRect(card, 10.0f, 0x38060B14);
    }
}

void UI::drawSelection(Renderer& renderer, const GameState& state,
                       const Map& map, const TowerManager& towers) {
    const RectF box{kPanelX + 16.0f, 516.0f, 386.0f, 112.0f};
    renderer.fillRoundRect(box, 10.0f, withAlpha(theme::kPaperDeep, 0.62f));
    renderer.strokeRoundRect(box, 10.0f, withAlpha(theme::kLineStrong, 0.65f),
                             1.0f);
    renderer.fillRoundRect({box.x + 1.0f, box.y + 1.0f, box.w - 2.0f, 18.0f},
                           9.0f, 0x0AFFFFFF);

    const Tower* tower = state.selectedCell.valid()
                             ? towers.find(state.selectedCell)
                             : nullptr;

    if (!tower) {
        renderer.text(L"点击地图上的塔，查看数值与拆除",
                      {box.x + 12.0f, box.y + 10.0f, box.w - 24.0f, 20.0f},
                      8.5f, theme::kInkSoft, TextAlign::Left,
                      TextVAlign::Middle, theme::kFontSans, false);
        renderer.text(L"合体三例", {box.x + 12.0f, box.y + 36.0f, 100.0f, 18.0f},
                      8.0f, theme::kInkFaint, TextAlign::Left,
                      TextVAlign::Middle, theme::kFontSans, false);
        const auto& recipes = mergeRecipes();
        for (int i = 0; i < 3 && i < static_cast<int>(recipes.size()); ++i) {
            renderer.text(recipeFormula(recipes[i]),
                          {box.x + 12.0f, box.y + 54.0f + i * 18.0f, 220.0f,
                           16.0f},
                          8.0f, theme::kGoldDeep, TextAlign::Left,
                          TextVAlign::Middle, theme::kFontSans, true);
            renderer.text(recipes[i].note,
                          {box.x + 238.0f, box.y + 54.0f + i * 18.0f, 136.0f,
                           16.0f},
                          7.0f, theme::kInkFaint, TextAlign::Right,
                          TextVAlign::Middle, theme::kFontSans, false);
        }
        return;
    }

    const auto& s = tower->stats();
    drawTowerGlyphBadge(renderer, tower->kind(),
                        {box.x + 10.0f, box.y + 10.0f, 38.0f, 38.0f}, 22.0f);
    renderer.text(tower->name(), {box.x + 58.0f, box.y + 7.0f, 230.0f, 22.0f},
                  14.0f, theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSerif, true);
    if (tower->isMerged()) {
        renderer.fillRoundRect({box.x + 58.0f, box.y + 30.0f, 48.0f, 14.0f},
                               5.0f, theme::kGoldWash);
        renderer.text(L"合体塔", {box.x + 58.0f, box.y + 30.0f, 48.0f, 14.0f},
                      7.0f, theme::kGoldDeep, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, true);
        // 等级对应的外观形态名（塔身会随等级改变造型）。
        static const wchar_t* const kFormNames[] = {L"初形", L"强化", L"精英",
                                                    L"觉醒"};
        const int formIndex =
            std::clamp(tower->level() - 1, 0, Tower::kMaxLevel - 1);
        renderer.text(L"Lv." + std::to_wstring(tower->level()) + L"/" +
                          std::to_wstring(Tower::kMaxLevel) + L" · " +
                          kFormNames[formIndex],
                      {box.x + 110.0f, box.y + 30.0f, 110.0f, 14.0f}, 7.2f,
                      theme::kGoldDeep, TextAlign::Left, TextVAlign::Middle,
                      theme::kFontSans, true);
    } else {
        renderer.text(s.role, {box.x + 58.0f, box.y + 30.0f, 230.0f, 14.0f},
                      7.5f, theme::kInkSoft, TextAlign::Left,
                      TextVAlign::Middle, theme::kFontSans, false);
    }

    std::wstring detail;
    if (s.aura) {
        detail = L"光环 +" + percentText(s.auraBonus) +
                 (s.globalAura ? L"（全图）" : L"（范围内）");
        if (s.healPerSecond > 0.0f) {
            detail += L"　回血 " +
                      std::to_wstring(static_cast<int>(s.healPerSecond)) +
                      L"/秒";
        }
    } else if (s.percentMaxHp > 0.0f) {
        detail = L"全图 · " + std::to_wstring(static_cast<int>(s.interval)) +
                 L" 秒 · 最大生命 " + percentText(s.percentMaxHp);
    } else if (s.damage <= 0.0f &&
               (s.slowPercent > 0.0f || s.stunDuration > 0.0f)) {
        detail = L"减速 " + percentText(s.slowPercent);
        if (s.stunDuration > 0.0f) detail += L"　眩晕 " + timeText(s.stunDuration);
        if (s.postStunSlowPercent > 0.0f) {
            detail += L"　后减速 " + percentText(s.postStunSlowPercent) +
                      L"/" + timeText(s.postStunSlowDuration);
        }
    } else if (s.damage <= 0.0f) {
        detail = L"耐久 " + std::to_wstring(s.maxHp);
    } else if (s.programShots > 1) {
        detail = L"连发 " + std::to_wstring(s.programShots) +
                 L"　每发 " + std::to_wstring(static_cast<int>(s.damage)) +
                 L"　DPS " + std::to_wstring(dpsOf(s));
    } else {
        detail = L"伤害 " + std::to_wstring(static_cast<int>(s.damage)) +
                 L"　DPS " + std::to_wstring(dpsOf(s)) + L"　射程 " +
                 rangeText(s.rangeCells);
    }
    if (s.defenseAura > 0.0f) {
        detail += L"　减伤 " + percentText(s.defenseAura);
    }
    if (tower->shield() > 0) {
        detail += L"　护盾 " + std::to_wstring(tower->shield());
    }
    renderer.text(detail, {box.x + 58.0f, box.y + 48.0f, 300.0f, 16.0f}, 8.0f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    // 血量
    const RectF hpBar{box.x + 12.0f, box.y + 76.0f, 190.0f, 6.0f};
    renderer.fillRoundRect(hpBar.expanded(1.0f), 4.0f, withAlpha(theme::kLine, 0.4f));
    renderer.fillRoundRect(hpBar, 3.0f, 0x99060B14);
    const float towerHpRatio = std::clamp(tower->hpRatio(), 0.0f, 1.0f);
    if (towerHpRatio > 0.01f) {
        renderer.fillRoundRect({hpBar.x, hpBar.y, hpBar.w * towerHpRatio,
                                hpBar.h},
                               3.0f,
                               towerHpRatio < 0.35f ? theme::kRed
                                                    : theme::kGreen);
        renderer.fillRoundRect({hpBar.x + 1.2f, hpBar.y + 1.0f,
                                std::max(0.0f, hpBar.w * towerHpRatio - 2.4f),
                                1.8f},
                               0.9f, 0x45FFFFFF);
    }
    renderer.text(std::to_wstring(tower->hp()) + L" / " +
                      std::to_wstring(tower->maxHp()),
                  {box.x + 12.0f, box.y + 85.0f, 190.0f, 16.0f}, 7.5f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontMono, false);

    // 升级按钮（仅合成塔）
    if (tower->isMerged()) {
        const RectF upgrade = upgradeRect();
        const bool canUpgrade = tower->canUpgrade();
        if (canUpgrade) {
            renderer.gradientRoundRect(upgrade, 8.0f, theme::kGold,
                                       theme::kGoldDeep);
            renderer.fillRoundRect({upgrade.x + 1.5f, upgrade.y + 1.2f,
                                    upgrade.w - 3.0f, 10.0f},
                                   6.0f, 0x28FFFFFF);
        } else {
            renderer.fillRoundRect(upgrade, 8.0f, 0x22101A28);
            renderer.strokeRoundRect(upgrade, 8.0f,
                                     withAlpha(theme::kLine, 0.6f), 1.0f);
        }
        const std::wstring upgradeText =
            canUpgrade ? (L"升级 " + std::to_wstring(tower->upgradeCost()))
                       : L"已满级";
        renderer.text(upgradeText, upgrade, 8.0f,
                      canUpgrade ? 0xFF2A1C08 : theme::kInkFaint,
                      TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, true);
    }

    // 拆除按钮
    const RectF sell = sellRect();
    renderer.fillRoundRect(sell, 8.0f, theme::kRedWash);
    renderer.strokeRoundRect(sell, 8.0f, withAlpha(theme::kRed, 0.65f), 1.0f);
    renderer.text(L"拆除 +" + std::to_wstring(
                                  static_cast<int>(tower->sellValue() * 0.6f)),
                  sell, 8.0f, 0xFFFF9A8E, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSans, true);

    // 相邻可合体提示
    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            if (std::abs(dr) + std::abs(dc) != 1) continue;
            const Tower* other =
                towers.find({tower->cell().r + dr, tower->cell().c + dc});
            if (!other || !other->alive()) continue;
            TowerKind result = TowerKind::None;
            if (findMerge(tower->kind(), other->kind(), result)) {
                renderer.text(L"与相邻【" + other->glyph() + L"】可合体 → " +
                                  towerName(result),
                              {box.x + 12.0f, box.y + 98.0f, 260.0f, 14.0f},
                              7.4f, theme::kGoldDeep, TextAlign::Left,
                              TextVAlign::Middle, theme::kFontSans, true);
                break;
            }
        }
    }
    (void)map;
}

// =============================================================================
//  底部与地图叠加
// =============================================================================
void UI::drawStatusBar(Renderer& renderer, const GameState& state,
                       const WaveManager& waves, float time) {
    renderer.gradientRect({0.0f, 770.0f, kW, 40.0f}, 0xFF0D1829, 0xFF070E1A);
    renderer.line({0.0f, 770.0f}, {kW, 770.0f}, withAlpha(theme::kGold, 0.28f),
                  1.2f);

    const std::wstring controls =
        L"左键建造 / 选中　右键取消　铲子拆塔　瞄准镜集火　F 加速　F4 静音";
    renderer.text(controls, {48.0f, 770.0f, 660.0f, 40.0f}, 8.6f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    const std::wstring next = waves.nextSpawnHint();
    renderer.text(next, {820.0f, 770.0f, 570.0f, 40.0f}, 8.6f,
                  waves.inPreparation() ? theme::kGoldDeep : theme::kInkSoft,
                  TextAlign::Right, TextVAlign::Middle, theme::kFontSans, true);

    // 提示 toast：比页脚更醒目，但不遮挡地图中心
    if (state.noticeTimer > 0.0f && !state.notice.empty()) {
        const float width = std::min(
            700.0f, std::max(220.0f, renderer.measureText(state.notice, 9.0f) +
                                         42.0f));
        const RectF toast{(kW - width) * 0.5f, 720.0f, width, 32.0f};
        const float alpha = std::clamp(state.noticeTimer / 0.4f, 0.0f, 1.0f);
        renderer.shadow(toast, 16.0f, 8.0f, withAlpha(0x66000000, alpha), 3.0f);
        renderer.gradientRoundRect(toast, 16.0f,
                                   withAlpha(theme::kCardLight, 0.97f * alpha),
                                   withAlpha(theme::kCard, 0.97f * alpha));
        renderer.strokeRoundRect(toast, 16.0f,
                                 withAlpha(theme::kGold, 0.65f * alpha), 1.2f);
        renderer.text(state.notice, toast, 9.5f,
                      withAlpha(theme::kInk, alpha), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, true);
    }
    (void)time;
}

void UI::drawMapHover(Renderer& renderer, const GameState& state,
                      const Map& map) {
    if (state.phase != Phase::Running || !state.pointerOnMap) return;
    if (!state.hoverCell.valid()) return;
    if (state.buildKind != TowerKind::None) return;

    const RectF cell = map.cellRect(state.hoverCell).inset(4.0f);
    renderer.dashedRoundRect(cell, 7.0f, withAlpha(theme::kGold, 0.55f), 1.2f,
                             5.0f);
}

void UI::drawBanners(Renderer& renderer, const GameState& state, float time) {
    if (state.waveBannerTimer > 0.0f && !state.waveBanner.empty()) {
        const float alpha = std::clamp(state.waveBannerTimer / 0.55f, 0.0f, 1.0f);
        const RectF card{246.0f, 308.0f, 500.0f, 88.0f};
        renderer.glowRoundRect(card, 16.0f, 12.0f, theme::kGold,
                               0.55f * alpha);
        renderer.shadow(card, 14.0f, 10.0f, withAlpha(0x55000000, alpha), 4.0f);
        renderer.gradientRoundRect(card, 16.0f,
                                   withAlpha(theme::kCardLight, 0.96f * alpha),
                                   withAlpha(theme::kPaper, 0.96f * alpha));
        renderer.strokeRoundRect(card, 16.0f,
                                 withAlpha(theme::kGold, 0.78f * alpha), 1.4f);
        const float cy = card.cy();
        renderer.line({card.x + 28.0f, cy}, {card.x + 86.0f, cy},
                      withAlpha(theme::kGold, 0.85f * alpha), 1.6f);
        renderer.line({card.right() - 86.0f, cy}, {card.right() - 28.0f, cy},
                      withAlpha(theme::kGold, 0.85f * alpha), 1.6f);
        auto diamond = [&](Vec2 c, std::uint32_t col) {
            renderer.fillPolygon({{c.x, c.y - 4.0f}, {c.x + 4.0f, c.y},
                                  {c.x, c.y + 4.0f}, {c.x - 4.0f, c.y}},
                                 col);
        };
        diamond({card.x + 94.0f, cy}, withAlpha(theme::kGoldPale, alpha));
        diamond({card.right() - 94.0f, cy}, withAlpha(theme::kGoldPale, alpha));
        renderer.text(state.waveBanner, {card.x + 2.0f, card.y + 3.0f, card.w,
                                         card.h},
                      28.0f, withAlpha(0xFF040912, 0.7f * alpha),
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSerif,
                      true);
        renderer.text(state.waveBanner, {card.x, card.y, card.w, card.h},
                      28.0f, withAlpha(theme::kInk, alpha), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);
    }

    if (state.mergeBannerTimer > 0.0f && !state.mergeBanner.empty()) {
        const float alpha = std::clamp(state.mergeBannerTimer / 0.5f, 0.0f, 1.0f);
        const float y = 362.0f;
        const float w = std::min(
            760.0f, renderer.measureText(state.mergeBanner, 22.0f) + 58.0f);
        const RectF pill{config::kMapX + (config::kMapW - w) * 0.5f, y, w,
                         42.0f};
        renderer.glowRoundRect(pill, 21.0f, 8.0f, theme::kGold,
                               0.7f * alpha);
        renderer.gradientRoundRect(pill, 21.0f,
                                   withAlpha(theme::kGold, 0.97f * alpha),
                                   withAlpha(theme::kGoldDeep, 0.97f * alpha));
        renderer.fillRoundRect({pill.x + 8.0f, pill.y + 2.0f, pill.w - 16.0f,
                                pill.h * 0.40f},
                               14.0f, withAlpha(0x33FFFFFF, alpha));
        renderer.text(state.mergeBanner, pill, 20.0f,
                      withAlpha(0xFF2A1C08, alpha), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);
    }
    (void)time;
}

void UI::drawEventHUD(Renderer& renderer, const GameState& state, float time) {
    // 成就徽章（顶栏下方一排）
    static const wchar_t* names[4] = {L"早八全勤", L"图书馆钉子户", L"顺利毕业",
                                      L"延毕战神"};
    for (int i = 0; i < 4; ++i) {
        const RectF badge{720.0f + i * 82.0f, 89.0f, 74.0f, 16.0f};
        const bool unlocked = state.achievement[i];
        if (unlocked) {
            renderer.fillRoundRect(badge, 8.0f, theme::kGoldWash);
            renderer.strokeRoundRect(badge, 8.0f,
                                     withAlpha(theme::kGold, 0.85f), 1.0f);
        } else {
            renderer.fillRoundRect(badge, 8.0f, 0x88162338);
            renderer.strokeRoundRect(badge, 8.0f,
                                     withAlpha(theme::kLine, 0.9f), 1.0f);
        }
        renderer.text(names[i], badge, 7.5f,
                      unlocked ? theme::kGoldPale : theme::kInkFaint,
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSans,
                      unlocked);
    }

    // 当前计时事件 + 倒计时
    if (state.eventType != EventType::None && state.eventTimer > 0.0f) {
        const std::wstring label =
            std::wstring(L"⏳ ") + eventName(state.eventType) + L"  " +
            std::to_wstring(static_cast<int>(std::ceil(state.eventTimer))) +
            L"s";
        const RectF pill{config::kMapX + config::kMapW - 216.0f,
                         config::kMapY - 22.0f, 216.0f, 20.0f};
        renderer.fillRoundRect(pill, 10.0f, 0xE01A1C22);
        renderer.strokeRoundRect(pill, 10.0f, withAlpha(theme::kRed, 0.7f), 1.0f);
        renderer.text(label, pill, 9.0f, theme::kRed, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, true);
    }

    // 论文查重选择弹窗
    if (state.plagiarismOffer) {
        renderer.fillRect({0.0f, 0.0f, kW, kH}, 0x9A040912);
        const RectF card{430.0f, 270.0f, 580.0f, 250.0f};
        renderer.glowRoundRect(card, 18.0f, 14.0f, theme::kGold, 0.5f);
        renderer.shadow(card, 18.0f, 14.0f, 0x55000000, 5.0f);
        renderer.gradientRoundRect(card, 18.0f, 0xFF21344F, 0xFF111D30);
        renderer.strokeRoundRect(card, 18.0f, withAlpha(theme::kGold, 0.85f), 1.5f);
        renderer.text(L"【论文查重】限时挑战",
                      {card.x, card.y + 22.0f, card.w, 36.0f}, 24.0f,
                      theme::kInk, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSerif, true);
        renderer.text(L"下一波怪物总数翻倍，需在 30 秒内清空",
                      {card.x, card.y + 70.0f, card.w, 22.0f}, 11.0f,
                      theme::kInkSoft, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, false);
        renderer.text(L"成功奖励：免死金牌（答卷耐久 +10）",
                      {card.x, card.y + 96.0f, card.w, 22.0f}, 11.0f,
                      theme::kGold, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, true);
        const RectF accept{card.x + 60.0f, card.y + 168.0f, 200.0f, 44.0f};
        const RectF decline{card.right() - 260.0f, card.y + 168.0f, 200.0f,
                            44.0f};
        renderer.gradientRoundRect(accept, 12.0f, theme::kGold,
                                   theme::kGoldDeep);
        renderer.text(L"接受（按 Y）", accept, 13.0f, 0xFF2A1C08,
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSans,
                      true);
        renderer.fillRoundRect(decline, 12.0f, 0xFF0E1A2C);
        renderer.strokeRoundRect(decline, 12.0f,
                                 withAlpha(theme::kLineStrong, 0.9f), 1.0f);
        renderer.text(L"拒绝（按 N）", decline, 13.0f, theme::kInkSoft,
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSans,
                      false);
    }
    (void)time;
}

// =============================================================================
//  开始 / 结算 / 暂停 / 帮助
// =============================================================================
void UI::drawStartScreen(Renderer& renderer, const GameState& state,
                         float time, const ProfileData& profile,
                         const std::wstring& profileNotice) {
    (void)state;
    // 1) 夜空渐变底：深靛蓝 → 墨绿夜蓝
    renderer.gradientRect({0.0f, 0.0f, kW, kH}, 0xFF081120, 0xFF0F2836);

    // 2) 舞台光晕：标题背后暖金，左下沉翡翠，右上冷蓝
    const float breathe = 0.5f + 0.5f * std::sin(time * 0.8f);
    {
        renderer.radialGlow({kW * 0.5f, 176.0f}, 600.0f, 0xFFF2C56D,
                            0.16f + 0.05f * breathe);
        renderer.radialGlow({240.0f, 720.0f}, 560.0f, 0xFF2FA58C, 0.26f);
        renderer.radialGlow({1230.0f, 120.0f}, 540.0f, 0xFF3A6EE0, 0.22f);
    }

    // 3) 粉笔格线：几乎不可见的暗格
    for (int x = 0; x < 37; ++x) {
        renderer.line({x * 40.0f, 0.0f}, {x * 40.0f, kH},
                      withAlpha(0xFF8FB4D8, 0.045f), 0.6f);
    }
    for (int y = 0; y < 21; ++y) {
        renderer.line({0.0f, y * 40.0f}, {kW, y * 40.0f},
                      withAlpha(0xFF8FB4D8, 0.045f), 0.6f);
    }

    // 4) 星尘 / 粉笔灰：冷白细点 + 少量金粉
    for (int i = 0; i < 240; ++i) {
        const float dx = Renderer::noise01(i, 3, 11) * kW;
        const float dy = Renderer::noise01(i, 5, 17) * kH;
        const float dr = 0.5f + Renderer::noise01(i, 7, 23) * 1.0f;
        renderer.fillCircle({dx, dy}, dr, 0x16FFFFFF);
    }
    for (int i = 0; i < 60; ++i) {
        const float dx = Renderer::noise01(i, 13, 37) * kW;
        const float dy = Renderer::noise01(i, 19, 41) * kH;
        const float tw = 0.45f + 0.55f * std::sin(time * 1.6f + i * 1.7f);
        const float dr = 0.9f + Renderer::noise01(i, 23, 43) * 1.4f;
        renderer.fillCircle({dx, dy}, dr * 2.2f,
                            withAlpha(theme::kGold, 0.06f * tw));
        renderer.fillCircle({dx, dy}, dr, withAlpha(theme::kGoldPale, 0.35f * tw));
    }

    // 5) 外围漂浮的学科字牌，像散落在夜空里的手牌
    struct FloatTile {
        const wchar_t* glyph;
        float x, y;
        std::uint32_t color;
        float phase;
    };
    const FloatTile tiles[6] = {
        {L"数", 132.0f, 236.0f, 0xFFF2B24C, 0.0f},
        {L"码", 214.0f, 628.0f, 0xFF3FD2C4, 1.3f},
        {L"英", 1218.0f, 196.0f, 0xFFF07BA8, 2.1f},
        {L"思", 1302.0f, 520.0f, 0xFF74D08C, 0.7f},
        {L"体", 1128.0f, 664.0f, 0xFFE98A4C, 2.8f},
        {L"题", 84.0f, 470.0f, 0xFFF06A5A, 3.6f},
    };
    for (const auto& tile : tiles) {
        const float bob = std::sin(time * 1.1f + tile.phase) * 6.0f;
        const Vec2 c{tile.x, tile.y + bob};
        renderer.radialGlow(c, 96.0f, tile.color, 0.30f);
        const RectF box{c.x - 36.0f, c.y - 36.0f, 72.0f, 72.0f};
        renderer.fillRoundRect(box, 16.0f, withAlpha(tile.color, 0.11f));
        renderer.fillRoundRect({box.x + 4.0f, box.y + 4.0f, box.w - 8.0f,
                                box.h * 0.38f},
                               12.0f, 0x0AFFFFFF);
        renderer.strokeRoundRect(box, 16.0f, withAlpha(tile.color, 0.42f), 1.6f);
        renderer.text(tile.glyph, box, 34.0f,
                      withAlpha(mixColor(tile.color, 0xFFFFFFFF, 0.30f), 0.62f),
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSerif,
                      true);
    }

    // 6) 顶部课程信息（居中 + 两侧短金线）
    renderer.text(L"C++ COURSE PROJECT · 无尽塔防",
                  {0.0f, 58.0f, kW, 22.0f}, 10.0f, theme::kGold,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans, true);
    renderer.line({522.0f, 69.0f}, {590.0f, 69.0f},
                  withAlpha(theme::kGold, 0.6f), 1.2f);
    renderer.line({850.0f, 69.0f}, {918.0f, 69.0f},
                  withAlpha(theme::kGold, 0.6f), 1.2f);
    renderer.fillPolygon({{514.0f, 69.0f}, {518.0f, 65.0f}, {522.0f, 69.0f},
                          {518.0f, 73.0f}},
                         withAlpha(theme::kGold, 0.8f));
    renderer.fillPolygon({{918.0f, 69.0f}, {922.0f, 65.0f}, {926.0f, 69.0f},
                          {922.0f, 73.0f}},
                         withAlpha(theme::kGold, 0.8f));

    // 7) 居中大标题（层次投影 + 粉笔白 + 金色下划线饰带）
    renderer.text(L"校园文字防线", {82.4f, 122.4f, kW - 160.0f, 112.0f}, 78.0f,
                  withAlpha(0xFF02060E, 0.85f), TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSerif, true);
    renderer.text(L"校园文字防线", {80.0f, 116.0f, kW - 160.0f, 112.0f}, 78.0f,
                  theme::kInk, TextAlign::Center, TextVAlign::Middle,
                  theme::kFontSerif, true);

    // 标题右侧的朱砂印章
    {
        const Vec2 s{kW * 0.5f + 318.0f, 158.0f};
        renderer.fillCircle(s, 27.0f, withAlpha(theme::kRedWash, 0.75f));
        renderer.strokeCircle(s, 27.0f, withAlpha(theme::kRed, 0.9f), 1.8f);
        renderer.strokeCircle(s, 21.5f, withAlpha(theme::kRed, 0.45f), 0.9f);
        renderer.text(L"守", {s.x - 24.0f, s.y - 24.0f, 48.0f, 48.0f}, 23.0f,
                      withAlpha(theme::kRed, 0.95f), TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSerif, true);
    }

    // 金色下划线：两端渐隐 + 中心菱形
    renderer.line({kW * 0.5f - 190.0f, 246.0f}, {kW * 0.5f - 22.0f, 246.0f},
                  withAlpha(theme::kGold, 0.85f), 2.2f);
    renderer.line({kW * 0.5f + 22.0f, 246.0f}, {kW * 0.5f + 190.0f, 246.0f},
                  withAlpha(theme::kGold, 0.85f), 2.2f);
    renderer.line({kW * 0.5f - 110.0f, 240.5f}, {kW * 0.5f - 40.0f, 240.5f},
                  withAlpha(theme::kGold, 0.30f), 1.0f);
    renderer.line({kW * 0.5f + 40.0f, 240.5f}, {kW * 0.5f + 110.0f, 240.5f},
                  withAlpha(theme::kGold, 0.30f), 1.0f);
    renderer.fillPolygon({{kW * 0.5f, 240.0f}, {kW * 0.5f + 6.0f, 246.0f},
                          {kW * 0.5f, 252.0f}, {kW * 0.5f - 6.0f, 246.0f}},
                         theme::kGoldPale);
    renderer.fillCircle({kW * 0.5f - 190.0f, 246.0f}, 2.6f, theme::kGold);
    renderer.fillCircle({kW * 0.5f + 190.0f, 246.0f}, 2.6f, theme::kGold);

    // 8) 副标题 + 描述（居中）
    renderer.text(L"文字塔防 · 无尽模式 · 一天十波",
                  {0.0f, 270.0f, kW, 34.0f}, 22.0f, theme::kInkSoft,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSerif,
                  false);
    renderer.text(L"期末考试周，瞌睡怪、拖延怪、失忆怪、挂科怪正冲向你的答卷",
                  {0.0f, 330.0f, kW, 24.0f}, 13.0f, theme::kInkSoft,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans, false);
    renderer.text(L"放置学科汉字塔，相邻合体，撑得越久越强",
                  {0.0f, 359.0f, kW, 24.0f}, 13.0f, theme::kGoldPale,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans, true);

    // 9) 特性 chips（居中一排，各自学科色）
    const std::wstring chips[4] = {L"6 种汉字塔", L"汉字合体", L"随机事件",
                                   L"成就系统"};
    const std::uint32_t chipColors[4] = {theme::kGold, 0xFF3FD2C4,
                                         0xFFF07BA8, theme::kGreen};
    const float chipsW = 4.0f * 146.0f - 8.0f;
    for (int i = 0; i < 4; ++i) {
        const RectF chip{kW * 0.5f - chipsW * 0.5f + i * 146.0f, 404.0f, 138.0f,
                         34.0f};
        renderer.fillRoundRect(chip, 17.0f,
                               withAlpha(chipColors[i], 0.13f));
        renderer.strokeRoundRect(chip, 17.0f,
                                 withAlpha(chipColors[i], 0.60f), 1.2f);
        renderer.fillCircle({chip.x + 16.0f, chip.cy()}, 3.2f, chipColors[i]);
        renderer.text(chips[i], {chip.x + 8.0f, chip.y, chip.w - 16.0f,
                                 chip.h},
                      9.5f, mixColor(chipColors[i], 0xFFFFFFFF, 0.35f),
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSans,
                      true);
    }

    // 9.5) 历史最佳（本地档案；读取失败提示不会打断开始按钮）
    if (profile.runsCompleted > 0) {
        const std::wstring record =
            L"历史最佳  " + std::to_wstring(profile.bestScore) +
            L" 分 · 最远第 " + std::to_wstring(profile.bestWave) +
            L" 波 · 已结算 " + std::to_wstring(profile.runsCompleted) + L" 局";
        renderer.text(record, {0.0f, 454.0f, kW, 22.0f}, 10.5f,
                      theme::kGoldPale, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, true);
    } else {
        renderer.text(L"历史最佳：暂无记录 — 先守住第一份答卷",
                      {0.0f, 454.0f, kW, 22.0f}, 10.0f, theme::kInkFaint,
                      TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, false);
    }
    if (!profileNotice.empty()) {
        renderer.text(profileNotice, {0.0f, 478.0f, kW, 18.0f}, 8.6f,
                      theme::kRed, TextAlign::Center, TextVAlign::Middle,
                      theme::kFontSans, true);
    }

    // 10) 开始按钮（暖金渐变 + 呼吸辉光 + 扩散光环）
    const RectF start = startRect();
    const float pulse = 0.5f + 0.5f * std::sin(time * 2.6f);
    renderer.glowRoundRect(start, 20.0f, 14.0f + 4.0f * pulse, theme::kGold,
                           0.55f + 0.25f * pulse);
    renderer.strokeRoundRect(start.expanded(5.0f + 5.0f * pulse), 23.0f,
                             withAlpha(theme::kGoldPale,
                                       0.40f * (1.0f - pulse)),
                             1.4f);
    renderer.shadow(start, 18.0f, 12.0f, 0x55000000, 5.0f);
    renderer.gradientRoundRect(
        start, 20.0f,
        mixColor(0xFFF7DA92, 0xFFFFFFFF, 0.10f + 0.10f * pulse),
        0xFFDDA23F);
    renderer.fillRoundRect({start.x + 6.0f, start.y + 3.5f, start.w - 12.0f,
                            start.h * 0.34f},
                           14.0f, 0x24FFFFFF);
    renderer.strokeRoundRect(start, 20.0f,
                             withAlpha(0xFFFFF3D0, 0.65f + 0.25f * pulse),
                             1.6f);
    renderer.text(L"开始守卷  →", start, 19.0f, 0xFF2A1C08, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSans, true);

    // 11) 底部操作提示（居中）
    renderer.text(L"鼠标左键建造 · 右键取消 · R 重开 · F 加速",
                  {0.0f, 636.0f, kW, 22.0f}, 9.5f, withAlpha(theme::kInkFaint, 0.95f),
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans, false);

    // 12) 海报告白细线画框
    renderer.strokeRoundRect({16.0f, 16.0f, kW - 32.0f, kH - 32.0f}, 20.0f,
                             withAlpha(theme::kGold, 0.16f), 1.0f);
    renderer.strokeRoundRect({22.0f, 22.0f, kW - 44.0f, kH - 44.0f}, 16.0f,
                             withAlpha(theme::kLineStrong, 0.22f), 0.8f);
}

void UI::drawResultScreen(Renderer& renderer, const GameState& state,
                          float time, const ProfileData& profile,
                          const std::wstring& profileNotice) {
    renderer.fillRect({0.0f, 0.0f, kW, kH}, 0xC2040A16);
    const bool won = state.phase == Phase::Won;
    const RectF card{420.0f, 138.0f, 600.0f, 480.0f};
    renderer.glowRoundRect(card, 20.0f, 14.0f,
                           won ? theme::kGold : theme::kRed, 0.45f);
    renderer.shadow(card, 20.0f, 16.0f, 0x66000000, 5.0f);
    renderer.gradientRoundRect(card, 20.0f, 0xFF223651, 0xFF111D30);
    renderer.fillRoundRect({card.x + 22.0f, card.y + 2.0f, card.w - 44.0f,
                            2.0f},
                           1.0f, withAlpha(won ? theme::kGoldPale : theme::kRed,
                                           0.30f));
    renderer.strokeRoundRect(card, 20.0f,
                             withAlpha(won ? theme::kGold : theme::kRed, 0.85f),
                             1.6f);

    const float pulse = 0.5f + 0.5f * std::sin(time * 2.2f);
    const Vec2 seal{card.cx(), card.y + 86.0f};
    renderer.glow(seal, 86.0f, won ? theme::kGold : theme::kRed,
                  0.55f + 0.25f * pulse);
    renderer.fillCircle(seal, 48.0f,
                        won ? 0xFF2E2413 : 0xFF3A1D1A);
    renderer.strokeCircle(seal, 48.0f,
                          withAlpha(won ? theme::kGold : theme::kRed,
                                    0.75f + 0.2f * pulse),
                          2.2f);
    renderer.strokeCircle(seal, 40.0f,
                          withAlpha(won ? theme::kGold : theme::kRed, 0.45f),
                          1.0f);
    renderer.text(won ? L"胜" : L"败",
                  {seal.x - 40.0f, seal.y - 40.0f, 80.0f, 80.0f}, 40.0f,
                  won ? theme::kGoldPale : theme::kRed, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSerif, true);

    renderer.text(won ? L"守卷成功" : L"答卷失守",
                  {card.x, card.y + 144.0f, card.w, 40.0f}, 30.0f,
                  won ? theme::kInk : theme::kRed, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSerif, true);
    renderer.text(won ? (L"全部 " + std::to_wstring(state.totalWaves) +
                         L" 波考试怪已被击退")
                      : (state.endless
                             ? L"无尽模式 · 坚守 " + std::to_wstring(state.waveNo) +
                                   L" 波后失守"
                             : L"耐久归零，期末答卷被攻破了"),
                  {card.x, card.y + 180.0f, card.w, 22.0f}, 10.0f,
                  theme::kInkSoft, TextAlign::Center, TextVAlign::Middle,
                  theme::kFontSans, false);

    renderer.line({card.x + 70.0f, card.y + 220.0f},
                  {card.x + card.w * 0.5f - 8.0f, card.y + 220.0f},
                  withAlpha(theme::kGold, 0.30f), 1.0f);
    renderer.line({card.x + card.w * 0.5f + 8.0f, card.y + 220.0f},
                  {card.right() - 70.0f, card.y + 220.0f},
                  withAlpha(theme::kGold, 0.30f), 1.0f);
    renderer.fillPolygon({{card.cx(), card.y + 216.0f},
                          {card.cx() + 4.0f, card.y + 220.0f},
                          {card.cx(), card.y + 224.0f},
                          {card.cx() - 4.0f, card.y + 220.0f}},
                         theme::kGold);

    const wchar_t* labels[5] = {L"抵达波次", L"击杀", L"合体", L"建造", L"用时"};
    const std::wstring values[5] = {
        state.endless
            ? L"第 " + std::to_wstring(state.waveNo) + L" 波"
            : std::to_wstring(state.waveNo) + L" / " +
                  std::to_wstring(state.totalWaves),
        std::to_wstring(state.kills),
        std::to_wstring(state.merges),
        std::to_wstring(state.built),
        timeText(state.elapsed)
    };
    for (int i = 0; i < 5; ++i) {
        const float col = static_cast<float>(i % 3);
        const float row = static_cast<float>(i / 3);
        const float x = card.x + 70.0f + col * 160.0f;
        const float y = card.y + 242.0f + row * 58.0f;
        renderer.text(labels[i], {x, y, 120.0f, 16.0f}, 8.0f, theme::kInkFaint,
                      TextAlign::Left, TextVAlign::Middle, theme::kFontSans,
                      false);
        renderer.text(values[i], {x, y + 17.0f, 130.0f, 24.0f}, 15.0f,
                      theme::kInk, TextAlign::Left, TextVAlign::Middle,
                      theme::kFontMono, true);
    }

    renderer.text(L"总分  " + std::to_wstring(state.score),
                  {card.x + 70.0f, card.y + 360.0f, 220.0f, 24.0f}, 12.0f,
                  theme::kGoldDeep, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontMono, true);
    renderer.text(L"历史最佳  " + std::to_wstring(profile.bestScore) +
                      L" 分 · 第 " + std::to_wstring(profile.bestWave) + L" 波",
                  {card.x + 300.0f, card.y + 360.0f, 230.0f, 24.0f}, 9.2f,
                  theme::kInkSoft, TextAlign::Right, TextVAlign::Middle,
                  theme::kFontSans, false);
    renderer.text(L"精英 " + std::to_wstring(state.eliteKills) + L"　·　BOSS " +
                      std::to_wstring(state.bossKills) + L"　·　总伤害 " +
                      std::to_wstring(static_cast<long long>(
                          std::lround(state.damageDealt))),
                  {card.x + 70.0f, card.y + 394.0f, 460.0f, 18.0f}, 8.4f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    if (won) {
        const RectF endless = endlessRect();
        renderer.glowRoundRect(endless, 12.0f, 6.0f, theme::kGreen, 0.45f);
        renderer.gradientRoundRect(endless, 12.0f, 0xFF8BE4A6,
                                   theme::kGreen);
        renderer.fillRoundRect({endless.x + 3.0f, endless.y + 2.5f,
                                endless.w - 6.0f, endless.h * 0.40f},
                               8.0f, 0x35FFFFFF);
        renderer.text(L"无尽模式 →", endless, 12.5f, 0xFF0B2416,
                      TextAlign::Center, TextVAlign::Middle, theme::kFontSans,
                      true);
    }

    const RectF restart = restartRect();
    renderer.glowRoundRect(restart, 12.0f, 6.0f, theme::kGold, 0.45f);
    renderer.gradientRoundRect(restart, 12.0f, 0xFFF7DA92, theme::kGoldDeep);
    renderer.fillRoundRect({restart.x + 3.0f, restart.y + 2.5f,
                            restart.w - 6.0f, restart.h * 0.40f},
                           8.0f, 0x35FFFFFF);
    renderer.text(L"再来一局  R", restart, 12.5f, 0xFF2A1C08,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans, true);
    const bool hasNotice = !profileNotice.empty();
    renderer.text(hasNotice
                      ? profileNotice
                      : (won ? L"按 R 重开一局 · 或点击无尽模式继续挑战"
                             : L"也可以按 R 重新开始"),
                  {card.x, card.y + 462.0f, card.w, 18.0f},
                  hasNotice ? 8.6f : 8.0f,
                  hasNotice ? theme::kRed : theme::kInkFaint,
                  TextAlign::Center, TextVAlign::Middle, theme::kFontSans,
                  hasNotice);
}

void UI::drawPauseScreen(Renderer& renderer, const GameState& state,
                         float time) {
    renderer.fillRect({0.0f, 0.0f, kW, kH}, 0xA8040A16);
    const RectF card{500.0f, 286.0f, 440.0f, 204.0f};
    renderer.glowRoundRect(card, 18.0f, 12.0f, theme::kGold, 0.45f);
    renderer.shadow(card, 18.0f, 14.0f, 0x66000000, 5.0f);
    renderer.gradientRoundRect(card, 18.0f, 0xFF223651, 0xFF111D30);
    renderer.strokeRoundRect(card, 18.0f, withAlpha(theme::kGold, 0.8f), 1.4f);
    renderer.text(L"已暂停", {card.x, card.y + 28.0f, card.w, 36.0f}, 24.0f,
                  theme::kInk, TextAlign::Center, TextVAlign::Middle,
                  theme::kFontSerif, true);
    renderer.text(L"点击按钮继续", {card.x, card.y + 72.0f, card.w, 20.0f},
                  9.0f, theme::kInkSoft, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSans, false);
    const RectF resume = resumeRect();
    renderer.glowRoundRect(resume, 12.0f, 6.0f, theme::kGold,
                           0.45f + 0.15f * std::sin(time * 2.4f));
    renderer.gradientRoundRect(resume, 12.0f, 0xFFF7DA92, theme::kGoldDeep);
    renderer.fillRoundRect({resume.x + 3.0f, resume.y + 2.5f, resume.w - 6.0f,
                            resume.h * 0.40f},
                           8.0f, 0x35FFFFFF);
    renderer.text(L"继续", resume, 12.5f, 0xFF2A1C08, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSans, true);
    (void)state;
}

void UI::drawHelpOverlay(Renderer& renderer, const GameState& state,
                         float time) {
    renderer.fillRect({0.0f, 0.0f, kW, kH}, 0xC2040A16);
    const RectF card = helpCardRect();
    renderer.glowRoundRect(card, 18.0f, 12.0f, theme::kGold, 0.35f);
    renderer.shadow(card, 18.0f, 16.0f, 0x66000000, 5.0f);
    renderer.gradientRoundRect(card, 18.0f, 0xFF223651, 0xFF101C2F);
    renderer.strokeRoundRect(card, 18.0f, withAlpha(theme::kGold, 0.8f), 1.4f);

    renderer.text(L"考场手册", {card.x + 40.0f, card.y + 24.0f, 260.0f, 34.0f},
                  23.0f, theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSerif, true);
    renderer.text(L"RULES · MERGE · COUNTER", {card.x + 42.0f, card.y + 56.0f,
                                               300.0f, 16.0f},
                  7.4f, theme::kGoldDeep, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    renderer.line({card.x + 40.0f, card.y + 78.0f},
                  {card.right() - 40.0f, card.y + 78.0f},
                  withAlpha(theme::kLine, 0.9f), 1.0f);

    // 左栏
    renderer.text(L"01　基本流程", {card.x + 40.0f, card.y + 96.0f, 360.0f,
                                    22.0f},
                  11.0f, theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, true);
    renderer.text(state.endless
                      ? L"选塔卡 → 点草地/舞台放置 → 无尽模式 → 撑得越久分越高"
                      : L"选塔卡 → 点草地/舞台放置 → 自动攻击 → 守完 " +
                            std::to_wstring(state.totalWaves) + L" 波",
                  {card.x + 40.0f, card.y + 122.0f, 400.0f, 20.0f}, 8.6f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    renderer.text(L"02　学科克制", {card.x + 40.0f, card.y + 176.0f, 360.0f,
                                    22.0f},
                  11.0f, theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, true);
    const wchar_t* counters[4] = {
        L"数 → 困：高数专治瞌睡，伤害 +35%",
        L"码 → 忘：代码强制回忆，伤害 +25%",
        L"题 → 拖 / 挂：真题直击拖延与挂科",
        L"英 → 全体：减速是控场，不是输出"
    };
    for (int i = 0; i < 4; ++i) {
        renderer.text(counters[i], {card.x + 40.0f, card.y + 202.0f + i * 24.0f,
                                    420.0f, 20.0f},
                      8.4f, i == 3 ? theme::kBlue : theme::kInkSoft,
                      TextAlign::Left, TextVAlign::Middle, theme::kFontSans,
                      false);
    }

    renderer.text(L"03　操作", {card.x + 40.0f, card.y + 334.0f, 360.0f, 22.0f},
                  11.0f, theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, true);
    renderer.text(L"左键：建造 / 选中　右键：取消建造",
                  {card.x + 40.0f, card.y + 360.0f, 400.0f, 20.0f}, 8.4f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    renderer.text(L"R：重开　F：加速（1/2/3/5 倍）　F4：静音",
                  {card.x + 40.0f, card.y + 382.0f, 400.0f, 20.0f}, 8.4f,
                  theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);
    renderer.text(L"相邻两座塔可以合体；合体不消耗灵感。",
                  {card.x + 40.0f, card.y + 414.0f, 420.0f, 20.0f}, 8.4f,
                  theme::kGoldDeep, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, true);
    const auto& bossCodex = monsterCodex(MonsterKind::Boss);
    renderer.text(std::wstring(L"图鉴 · ") + bossCodex.threat,
                  {card.x + 40.0f, card.y + 446.0f, 430.0f, 32.0f}, 7.8f,
                  theme::kInkFaint, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, false);

    // 右栏：合体表
    renderer.text(L"04　合体表（相邻四格）",
                  {card.x + 520.0f, card.y + 96.0f, 380.0f, 22.0f}, 11.0f,
                  theme::kInk, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, true);
    const auto& recipes = mergeRecipes();
    for (int i = 0; i < static_cast<int>(recipes.size()); ++i) {
        const float y = card.y + 128.0f + i * 58.0f;
        const RectF row{card.x + 520.0f, y, 340.0f, 46.0f};
        renderer.fillRoundRect(row, 8.0f, 0xFF15253B);
        renderer.strokeRoundRect(row, 8.0f, withAlpha(theme::kLineStrong, 0.55f),
                                 1.0f);
        renderer.fillRoundRect({row.x + 1.0f, row.y + 6.0f, 3.0f, row.h - 12.0f},
                               1.5f, withAlpha(theme::kGold, 0.85f));
        renderer.text(recipeFormula(recipes[i]),
                      {row.x + 16.0f, row.y + 4.0f, 200.0f, 20.0f}, 10.5f,
                      theme::kGold, TextAlign::Left, TextVAlign::Middle,
                      theme::kFontSans, true);
        renderer.text(recipes[i].note,
                      {row.x + 12.0f, row.y + 23.0f, 300.0f, 18.0f}, 7.2f,
                      theme::kInkSoft, TextAlign::Left, TextVAlign::Middle,
                      theme::kFontSans, false);
    }

    // 关闭
    const RectF close = closeHelpRect();
    renderer.fillRoundRect(close, 10.0f, 0xFF0E1A2C);
    renderer.strokeRoundRect(close, 10.0f, withAlpha(theme::kLineStrong, 0.9f),
                             1.0f);
    renderer.text(L"×", close, 18.0f, theme::kInkSoft, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSans, false);
    renderer.text(L"点击任意处关闭", {card.x, card.bottom() - 34.0f, card.w,
                                       22.0f},
                  8.0f, theme::kInkFaint, TextAlign::Center,
                  TextVAlign::Middle, theme::kFontSans, false);
    (void)time;
}

// =============================================================================
//  点击意图
// =============================================================================
UiAction UI::handleClick(const Vec2& point, GameState& state, const Map& map,
                         const TowerManager& towers, const WaveManager& waves) {
    (void)map;

    if (state.phase == Phase::Ready) {
        if (startRect().contains(point)) return UiAction::Start;
        return UiAction::None;
    }

    if (state.phase == Phase::Won || state.phase == Phase::Lost) {
        if (state.phase == Phase::Won && endlessRect().contains(point)) {
            return UiAction::StartEndless;
        }
        if (restartRect().contains(point)) return UiAction::Restart;
        return UiAction::None;
    }

    if (state.phase == Phase::Paused) {
        if (resumeRect().contains(point)) return UiAction::TogglePause;
        return UiAction::None;
    }

    if (state.helpOpen) {
        state.helpOpen = false;
        return UiAction::None;
    }

    if (helpRect().contains(point)) {
        return UiAction::ToggleHelp;
    }

    // 加速按钮
    if (speedRect().contains(point)) {
        return UiAction::ToggleSpeed;
    }

    // 工具按钮：铲子 / 瞄准镜（再点一次取消）
    if (shovelRect().contains(point)) {
        state.tool = (state.tool == ToolMode::Shovel) ? ToolMode::None
                                                      : ToolMode::Shovel;
        state.buildKind = TowerKind::None;
        state.selectedCell = {-1, -1};
        return UiAction::None;
    }
    if (scopeRect().contains(point)) {
        state.tool = (state.tool == ToolMode::Scope) ? ToolMode::None
                                                     : ToolMode::Scope;
        state.buildKind = TowerKind::None;
        state.selectedCell = {-1, -1};
        return UiAction::None;
    }

    // 建造卡
    const auto& base = baseTowerKinds();
    for (int i = 0; i < static_cast<int>(base.size()) && i < 6; ++i) {
        if (cardRect(i).contains(point)) {
            state.buildKind = base[i];
            state.tool = ToolMode::None;
            state.selectedCell = {-1, -1};
            return UiAction::None;
        }
    }

    // 提前开波
    if (skipRect().contains(point) && waves.inPreparation() &&
        state.phase == Phase::Running) {
        return UiAction::SkipPrep;
    }

    // 升级
    if (upgradeRect().contains(point) && state.selectedCell.valid()) {
        const Tower* tower = towers.find(state.selectedCell);
        if (tower && tower->isMerged()) return UiAction::UpgradeSelected;
    }

    // 拆除
    if (sellRect().contains(point) && state.selectedCell.valid()) {
        if (towers.find(state.selectedCell)) return UiAction::SellSelected;
    }

    return UiAction::None;
}

bool UI::blocksMap(const Vec2& point) const {
    if (point.y < 124.0f || point.y > 770.0f) return true;
    if (point.x >= kPanelX) return true;
    return false;
}

void UI::drawButton(Renderer& renderer, const RectF& rect,
                    const std::wstring& text, bool primary, bool hovered,
                    float time) {
    const float pulse = 0.5f + 0.5f * std::sin(time * 2.0f);
    renderer.shadow(rect, 6.0f, 4.0f, 0x33000000, 2.0f);
    if (primary) {
        renderer.glowRoundRect(rect, 10.0f, 5.0f, theme::kGold,
                               0.35f + 0.25f * pulse);
        renderer.gradientRoundRect(
            rect, 10.0f,
            mixColor(0xFFF7DA92, 0xFFFFFFFF, hovered ? 0.28f : 0.10f),
            theme::kGoldDeep);
        renderer.fillRoundRect({rect.x + 2.5f, rect.y + 2.0f, rect.w - 5.0f,
                                rect.h * 0.38f},
                               7.0f, 0x30FFFFFF);
        renderer.text(text, rect, 11.0f, 0xFF2A1C08, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, true);
    } else {
        renderer.gradientRoundRect(rect, 10.0f,
                                   hovered ? theme::kCardHover : theme::kCard,
                                   0xFF121F33);
        renderer.strokeRoundRect(rect, 10.0f,
                                 withAlpha(theme::kLineStrong, 0.85f), 1.0f);
        renderer.text(text, rect, 10.5f, theme::kInkSoft, TextAlign::Center,
                      TextVAlign::Middle, theme::kFontSans, false);
    }
}

} // namespace cwd
