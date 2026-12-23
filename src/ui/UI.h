// =============================================================================
//  UI.h  ·  HUD、塔卡、开始/暂停/结算/帮助界面（D 模块）
//  ---------------------------------------------------------------------------
//  界面层约定：
//      · 绘制接收 const GameState&，不直接扣血/加分/改波次；
//      · 点击处理会修改 buildKind/tool/selectedCell、helpOpen 等交互状态，
//        并返回 UiAction；真正的规则动作由 Game 统一执行；
//      · 胜负层只由 GameState::phase 决定，不在界面里按分数/耐久推断。
// =============================================================================
#pragma once

#include "../core/Map.h"
#include "../core/Renderer.h"
#include "GameState.h"
#include "ProfileStore.h"

namespace cwd {

class TowerManager;
class WaveManager;

enum class UiAction {
    None,
    Start,
    Restart,
    StartEndless,
    TogglePause,
    ToggleHelp,
    SkipPrep,
    ToggleSpeed,
    UpgradeSelected,
    SellSelected
};

class UI {
public:
    void draw(Renderer& renderer, const GameState& state, const Map& map,
              const TowerManager& towers, const WaveManager& waves,
              const Vec2& mouse, float time, const ProfileData& profile,
              const std::wstring& profileNotice);

    UiAction handleClick(const Vec2& point, GameState& state, const Map& map,
                         const TowerManager& towers, const WaveManager& waves);

    // Game 用它判断“这一点是不是点在面板上”，是则不要落到地图。
    bool blocksMap(const Vec2& point) const;

private:
    void drawTopBar(Renderer& renderer, const GameState& state,
                    const WaveManager& waves, const Vec2& mouse, float time);
    void drawBossBar(Renderer& renderer, const GameState& state, float time);
    void drawPanel(Renderer& renderer, const GameState& state, const Map& map,
                   const TowerManager& towers, const WaveManager& waves,
                   const Vec2& mouse, float time);
    void drawTowerCard(Renderer& renderer, const GameState& state,
                       const TowerManager& towers, int index, TowerKind kind,
                       bool hovered, float time);
    void drawSelection(Renderer& renderer, const GameState& state,
                       const Map& map, const TowerManager& towers);
    void drawStatusBar(Renderer& renderer, const GameState& state,
                       const WaveManager& waves, float time);
    void drawMapHover(Renderer& renderer, const GameState& state,
                      const Map& map);
    void drawBanners(Renderer& renderer, const GameState& state, float time);
    void drawEventHUD(Renderer& renderer, const GameState& state, float time);
    void drawStartScreen(Renderer& renderer, const GameState& state,
                         float time, const ProfileData& profile,
                         const std::wstring& profileNotice);
    void drawResultScreen(Renderer& renderer, const GameState& state,
                          float time, const ProfileData& profile,
                          const std::wstring& profileNotice);
    void drawPauseScreen(Renderer& renderer, const GameState& state,
                         float time);
    void drawHelpOverlay(Renderer& renderer, const GameState& state,
                         float time);
    void drawButton(Renderer& renderer, const RectF& rect,
                    const std::wstring& text, bool primary, bool hovered,
                    float time);
    void drawTowerGlyphBadge(Renderer& renderer, TowerKind kind,
                             const RectF& box, float glyphSize);

    float hoverLift_ = 0.0f;
};

} // namespace cwd
