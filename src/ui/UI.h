// =============================================================================
//  UI.h  ·  HUD、塔卡、开始/结算/帮助界面（D 模块）
//  ---------------------------------------------------------------------------
//  D 模块的原则（PPT 第 16-17 页）：
//      · UI 只读 const GameState&，不直接扣血/加分；
//      · 画面上一个 if 都不做胜负判断，只认 phase；
//      · 点击只返回“意图”（UiAction），由 Game 统一执行。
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
