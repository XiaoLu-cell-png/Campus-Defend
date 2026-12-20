// =============================================================================
//  Game.h  ·  主控与主循环（A 模块）
//  ---------------------------------------------------------------------------
//  Game 的职责：
//      1. 把 Map / TowerManager / MonsterManager / WaveManager / UI 串起来并处理输入；
//      2. 固定 dt 推进、驱动随机事件，并在 update 里判胜负；
//      3. 加载/保存本地档案，在 render 里只画。
//  模块之间通过 GameState 共享局面，由 Game 统一调度；确有跨模块调用
//  （WaveManager 刷怪、TowerManager 查询 MonsterManager 等），
//  真实依赖关系见 docs/分工说明.md，答辩时按实际调用链讲。
// =============================================================================
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "../core/EventSystem.h"
#include "../core/Map.h"
#include "../core/MapRenderer.h"
#include "../core/Renderer.h"
#include "../monster/Effects.h"
#include "../monster/MonsterManager.h"
#include "../tower/TowerManager.h"
#include "../ui/GameState.h"
#include "../ui/ProfileStore.h"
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

    // 成就 / 档案
    void checkAchievements();
    void processDropTowers();
    void finishRun();
    bool saveProfile();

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
    ProfileStore profile_;
    EventSystem events_;
    std::wstring profileNotice_;

    Vec2 mouse_{-100.0f, -100.0f};
    float time_ = 0.0f;
    bool quit_ = false;
    bool prevInPrep_ = true;   // 检测“新波开始/结束”用于驱动随机事件

    bool prevLeft_ = false;
    bool prevRight_ = false;
    bool prevR_ = false;
    bool prevEsc_ = false;
    bool prevEnter_ = false;
    bool prevF3_ = false;
    bool prevF4_ = false;
    bool prevF_ = false;
    bool prevF6_ = false;
    bool prevY_ = false;
    bool prevN_ = false;

    // 性能观测（F3 开关）：正常游戏不显示，答辩时可现场展示刷新率。
    bool showFps_ = false;
    int fpsFrames_ = 0;
    float fpsTimer_ = 0.0f;
    float fps_ = 0.0f;
};

} // namespace cwd
