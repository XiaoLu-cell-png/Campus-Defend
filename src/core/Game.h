// =============================================================================
//  Game.h  ·  主控与主循环（A 模块）
//  ---------------------------------------------------------------------------
//  Game 只做三件事：
//      1. 把 Map / TowerManager / MonsterManager / WaveManager / UI 串起来；
//      2. 固定 dt 推进（帧率变化不影响难度）；
//      3. 在 update 里判胜负，在 render 里只画。
//  四个模块彼此不直接依赖，全部通过 GameState 和格子坐标通信。
// =============================================================================
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "../core/Map.h"
#include "../core/MapRenderer.h"
#include "../core/Renderer.h"
#include "../monster/Effects.h"
#include "../monster/MonsterManager.h"
#include "../tower/TowerManager.h"
#include "../ui/GameState.h"
#include "../ui/UI.h"
#include "../ui/WaveManager.h"

namespace cwd {

class Game {
public:
    Game();
    ~Game();

    bool init(HWND hwnd);
    int run();
    void requestQuit() { quit_ = true; }

private:
    void resetSession(bool startImmediately);
    void startGame();
    void startEndless();
    void update(float dt);
    void render();
    void handleInput();
    void handleCanvasClick(const Vec2& point, bool rightButton);
    void handleMapClick(const Cell& cell);
    void applyAction(UiAction action);
    void checkEnd();
    void syncHover();
    void drawMinimap(Renderer& renderer);

    // 随机事件 / 成就
    void rollRandomEvent();
    void triggerEvent(EventType type);
    void updateEvents(float dt);
    void checkAchievements();
    void processDropTowers();

    Vec2 cursorToCanvas(const POINT& screenPoint) const;
    bool keyPressed(int virtualKey, bool& previous);

    HWND hwnd_ = nullptr;
    Renderer renderer_;
    Map map_;
    GameState state_;
    TowerManager towers_;
    MonsterManager monsters_;
    Effects effects_;
    WaveManager waves_;
    MapRenderer mapRenderer_;
    UI ui_;

    Vec2 mouse_{-100.0f, -100.0f};
    float time_ = 0.0f;
    bool quit_ = false;
    bool prevInPrep_ = true;   // 检测“新波开始”用于触发随机事件
    bool prevPlagiarismWave_ = false; // 检测论文查重波清场

    bool prevLeft_ = false;
    bool prevRight_ = false;
    bool prevSpace_ = false;
    bool prevH_ = false;
    bool prevR_ = false;
    bool prevEsc_ = false;
    bool prevEnter_ = false;
    bool prevF3_ = false;
    bool prevF4_ = false;
    bool prevF_ = false;
    bool prevY_ = false;
    bool prevN_ = false;

    // 性能观测（F3 开关）：正常游戏不显示，答辩时可现场展示刷新率。
    bool showFps_ = false;
    int fpsFrames_ = 0;
    float fpsTimer_ = 0.0f;
    float fps_ = 0.0f;
};

} // namespace cwd
