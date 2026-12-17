// =============================================================================
//  Game.cpp  ·  主循环、输入、编排（A 模块）
//  ---------------------------------------------------------------------------
//  一帧的顺序（对应 PPT 第 10 页）：
//      handleInput → map/占位 → wave → monsters → towers → checkEnd → render
//  所有连续量乘 dt，离散事件（开波、扣耐久、死亡）只触发一次。
// =============================================================================
#include "Game.h"

#include "../core/Sound.h"
#include "../core/Theme.h"
#include "../tower/TowerCatalog.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>

#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

namespace cwd {
namespace {

double nowSeconds() {
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;
    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);
    if (frequency.QuadPart == 0) return 0.0;
    return static_cast<double>(counter.QuadPart) /
           static_cast<double>(frequency.QuadPart);
}

} // namespace

Game::Game() = default;
Game::~Game() = default;

bool Game::init(HWND hwnd) {
    hwnd_ = hwnd;
    if (!renderer_.ok()) return false;

    resetSession(false);
    time_ = 0.0f;
    quit_ = false;
    return true;
}

void Game::resetSession(bool startImmediately) {
    map_.reset();
    mapRenderer_.invalidate();
    state_.reset();

    towers_.reset(map_);
    monsters_.reset();
    effects_.reset();
    waves_.reset(state_);

    state_.buildKind = TowerKind::None;
    state_.selectedCell = {-1, -1};
    state_.hoverCell = {-1, -1};
    state_.helpOpen = false;
    state_.pointerOnMap = false;

    if (startImmediately) {
        state_.phase = Phase::Running;
        state_.toast(L"守住答卷！先放【数】和【码】", 4.0f);
        state_.showBanner(L"第 1 波 · 准备", 1.8f);
    } else {
        state_.phase = Phase::Ready;
    }
}

void Game::startGame() {
    resetSession(true);
}

void Game::startEndless() {
    state_.phase = Phase::Running;
    state_.buildKind = TowerKind::None;
    state_.tool = ToolMode::None;
    state_.selectedCell = {-1, -1};
    state_.helpOpen = false;
    waves_.startEndless(state_);
}

int Game::run() {
    LARGE_INTEGER frequency;
    LARGE_INTEGER lastCounter;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&lastCounter);

    // 高刷新：目标是 144Hz。绘制本身跑不满时也不强行等待，
    // 让帧率自然落到显卡/CPU 能承受的上限，避免“看起来一卡一卡”。
    constexpr double kTargetFrame = 1.0 / 144.0;
    timeBeginPeriod(1);

    while (!quit_) {
        MSG msg{};
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                quit_ = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (quit_) break;

        if (IsIconic(hwnd_)) {
            Sleep(40);
            continue;
        }

        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        const double now = static_cast<double>(counter.QuadPart) /
                           static_cast<double>(frequency.QuadPart);
        const double elapsed =
            static_cast<double>(counter.QuadPart - lastCounter.QuadPart) /
            static_cast<double>(frequency.QuadPart);
        lastCounter = counter;

        float dt = static_cast<float>(std::clamp(elapsed, 0.0, 0.05));

        handleInput();
        update(dt);
        render();

        ++fpsFrames_;
        fpsTimer_ += dt;
        if (fpsTimer_ >= 0.5f) {
            fps_ = static_cast<float>(fpsFrames_) / fpsTimer_;
            fpsFrames_ = 0;
            fpsTimer_ = 0.0f;
        }

        // 60 FPS 上限：不忙等，余量用 1ms 睡眠补齐。
        double spent = nowSeconds() - now;
        while (spent < kTargetFrame) {
            const double remain = kTargetFrame - spent;
            if (remain > 0.002) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            } else {
                break;
            }
            spent = nowSeconds() - now;
        }
    }
    timeEndPeriod(1);
    return 0;
}

// =============================================================================
//  输入
// =============================================================================
Vec2 Game::cursorToCanvas(const POINT& clientPoint) const {
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const float windowW = static_cast<float>(rc.right - rc.left);
    const float windowH = static_cast<float>(rc.bottom - rc.top);
    if (windowW <= 0.0f || windowH <= 0.0f) return {-100.0f, -100.0f};

    const float scale = std::min(windowW / theme::kCanvasW,
                                 windowH / theme::kCanvasH);
    if (scale <= 0.001f) return {-100.0f, -100.0f};
    const float offsetX = (windowW - theme::kCanvasW * scale) * 0.5f;
    const float offsetY = (windowH - theme::kCanvasH * scale) * 0.5f;

    return {(static_cast<float>(clientPoint.x) - offsetX) / scale,
            (static_cast<float>(clientPoint.y) - offsetY) / scale};
}

bool Game::keyPressed(int virtualKey, bool& previous) {
    const bool down = (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
    const bool pressed = down && !previous;
    previous = down;
    return pressed;
}

void Game::syncHover() {
    if (state_.phase != Phase::Running) {
        state_.pointerOnMap = false;
        state_.hoverCell = {-1, -1};
        return;
    }

    const bool inside = mouse_.x >= config::kMapX &&
                        mouse_.x <= config::kMapX + config::kMapW &&
                        mouse_.y >= config::kMapY &&
                        mouse_.y <= config::kMapY + config::kMapH;
    state_.pointerOnMap = inside;
    state_.hoverCell = inside ? map_.cellFromPoint(mouse_) : Cell{-1, -1};
}

void Game::handleInput() {
    POINT cursor{};
    GetCursorPos(&cursor);
    ScreenToClient(hwnd_, &cursor);
    mouse_ = cursorToCanvas(cursor);

    const bool focused = GetForegroundWindow() == hwnd_;
    const bool left = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    const bool right = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    const bool leftPressed = focused && left && !prevLeft_;
    const bool rightPressed = focused && right && !prevRight_;
    prevLeft_ = left;
    prevRight_ = right;

    syncHover();

    // 键盘：R 重开、Esc 返回上一层。（空格暂停 / H 帮助已取消）
    if (keyPressed('R', prevR_)) {
        resetSession(true);
    }
    if (keyPressed(VK_RETURN, prevEnter_)) {
        if (state_.phase == Phase::Ready || state_.phase == Phase::Won ||
            state_.phase == Phase::Lost) {
            startGame();
        }
    }
    if (keyPressed(VK_F3, prevF3_)) {
        showFps_ = !showFps_;
    }
    if (keyPressed(VK_F4, prevF4_)) {
        const bool muted = !sound::isMuted();
        sound::setMuted(muted);
        state_.toast(muted ? L"音效已关闭（按 F4 开启）" : L"音效已开启", 1.6f);
    }
    if (keyPressed('F', prevF_)) {
        state_.speedLevel = (state_.speedLevel % 4) + 1;
        state_.toast(L"游戏速度 ×" + std::to_wstring(speedMultiplier(state_.speedLevel)), 1.4f);
    }
    // 论文查重：Y 接受 / N 拒绝。
    if (state_.plagiarismOffer) {
        if (keyPressed('Y', prevY_)) {
            state_.plagiarismOffer = false;
            state_.nextWaveDoubled = 1;
            state_.toast(L"接受挑战：下一波怪物翻倍，30 秒内清空 +10 耐久", 3.2f);
        } else if (keyPressed('N', prevN_)) {
            state_.plagiarismOffer = false;
            state_.eventType = EventType::None;
            state_.toast(L"拒绝了论文查重挑战", 2.0f);
        }
    }
    if (keyPressed(VK_ESCAPE, prevEsc_)) {
        if (state_.helpOpen) {
            state_.helpOpen = false;
        } else if (state_.phase == Phase::Running) {
            state_.phase = Phase::Paused;
        } else if (state_.phase == Phase::Paused) {
            state_.phase = Phase::Running;
        } else if (state_.phase == Phase::Won || state_.phase == Phase::Lost) {
            resetSession(false);
        }
    }

    if (leftPressed) {
        handleCanvasClick(mouse_, false);
    }
    if (rightPressed) {
        if (state_.helpOpen) {
            state_.helpOpen = false;
        } else if (state_.phase == Phase::Running) {
            state_.buildKind = TowerKind::None;
            state_.tool = ToolMode::None;
            state_.selectedCell = {-1, -1};
        }
    }
}

void Game::handleCanvasClick(const Vec2& point, bool rightButton) {
    if (state_.helpOpen) {
        state_.helpOpen = false;
        return;
    }

    const UiAction action = ui_.handleClick(point, state_, map_, towers_, waves_);
    if (action != UiAction::None) {
        applyAction(action);
        return;
    }

    if (rightButton) return;
    if (state_.phase != Phase::Running) return;
    if (ui_.blocksMap(point)) return;
    if (!state_.pointerOnMap) return;
    if (!state_.hoverCell.valid()) return;

    // 瞄准镜工具：点击路上的怪物，指挥全场塔集火。
    if (state_.tool == ToolMode::Scope) {
        const Monster* target = monsters_.monsterAt(point);
        if (target) {
            state_.focusTargetId = target->id();
            state_.toast(L"集火目标已标记：" + target->name(), 1.8f);
            effects_.ring(target->position(), 10.0f, 44.0f,
                          withAlpha(theme::kRed, 0.8f), 0.4f, 2.0f);
        } else {
            state_.toast(L"瞄准镜：点击路上的怪物来集火", 1.6f);
        }
        return;
    }

    handleMapClick(state_.hoverCell);
}

void Game::handleMapClick(const Cell& cell) {
    Tower* existing = towers_.find(cell);

    // 铲子工具：点击塔直接拆除并返还灵感。
    if (state_.tool == ToolMode::Shovel) {
        if (existing) {
            towers_.sell(map_, cell, state_, effects_);
        } else {
            state_.toast(L"铲子：点击地图上的塔来拆除", 1.6f);
        }
        return;
    }

    if (state_.buildKind != TowerKind::None) {
        if (existing) {
            // 建造模式下点已有塔：把它与任一相邻可合体塔合并。
            bool merged = false;
            const int dr[4] = {-1, 1, 0, 0};
            const int dc[4] = {0, 0, -1, 1};
            for (int i = 0; i < 4 && !merged; ++i) {
                const Cell neighbor{cell.r + dr[i], cell.c + dc[i]};
                if (towers_.find(neighbor) &&
                    towers_.canMerge(cell, neighbor)) {
                    merged = towers_.tryMerge(map_, cell, neighbor, state_,
                                              effects_);
                }
            }
            if (!merged) {
                state_.toast(L"这座塔没有可合体的相邻塔", 1.6f);
            }
            return;
        }

        if (!towers_.place(map_, cell, state_.buildKind, state_, effects_)) {
            return;
        }
        return;
    }

    if (existing) {
        if (state_.selectedCell.valid() &&
            adjacent(state_.selectedCell, cell) &&
            towers_.canMerge(state_.selectedCell, cell)) {
            towers_.tryMerge(map_, state_.selectedCell, cell, state_, effects_);
            state_.selectedCell = {-1, -1};
            return;
        }
        state_.selectedCell = cell;
        state_.buildKind = TowerKind::None;
    } else {
        state_.selectedCell = {-1, -1};
    }
}

void Game::applyAction(UiAction action) {
    switch (action) {
        case UiAction::None:
            break;
        case UiAction::Start:
            startGame();
            break;
        case UiAction::Restart:
            resetSession(true);
            break;
        case UiAction::StartEndless:
            startEndless();
            break;
        case UiAction::TogglePause:
            if (state_.phase == Phase::Running) {
                state_.phase = Phase::Paused;
            } else if (state_.phase == Phase::Paused) {
                state_.phase = Phase::Running;
            }
            break;
        case UiAction::ToggleHelp:
            if (state_.phase == Phase::Running ||
                state_.phase == Phase::Paused) {
                state_.helpOpen = !state_.helpOpen;
            }
            break;
        case UiAction::SkipPrep:
            waves_.skipPreparation(state_, monsters_, effects_, map_);
            break;
        case UiAction::ToggleSpeed:
            state_.speedLevel = (state_.speedLevel % 4) + 1;
            state_.toast(L"游戏速度 ×" + std::to_wstring(speedMultiplier(state_.speedLevel)), 1.4f);
            break;
        case UiAction::UpgradeSelected:
            if (state_.selectedCell.valid()) {
                towers_.upgrade(map_, state_.selectedCell, state_, effects_);
            }
            break;
        case UiAction::SellSelected:
            if (state_.selectedCell.valid()) {
                towers_.sell(map_, state_.selectedCell, state_, effects_);
                state_.selectedCell = {-1, -1};
            }
            break;
    }
}

// =============================================================================
//  更新
// =============================================================================
void Game::update(float dt) {
    time_ += dt;

    if (state_.noticeTimer > 0.0f) state_.noticeTimer -= dt;
    if (state_.waveBannerTimer > 0.0f) state_.waveBannerTimer -= dt;
    if (state_.mergeBannerTimer > 0.0f) state_.mergeBannerTimer -= dt;

    if (state_.phase == Phase::Paused) return;
    if (state_.helpOpen) return;
    if (state_.phase != Phase::Running) {
        effects_.update(dt * 0.55f);
        return;
    }

    state_.elapsed += dt;

    // 加速只作用于模拟，不影响 HUD 计时与视觉动画。
    const float sdt = dt * static_cast<float>(speedMultiplier(state_.speedLevel));
    waves_.update(sdt, state_, monsters_, effects_, map_);
    monsters_.update(sdt, map_, state_, effects_, towers_);
    towers_.update(sdt, map_, monsters_, state_, effects_);
    effects_.update(sdt);

    // 检测准备 → 战斗（新波开始）触发随机事件 + 成就。
    if (prevInPrep_ && !state_.inPrep) {
        if (state_.nextWaveDoubled == 2) state_.eventTimer = 30.0f;  // 挑战波开始计时
        if (state_.waveNo >= 2) rollRandomEvent();
        checkAchievements();
    } else if (!prevInPrep_ && state_.inPrep &&
               state_.nextWaveDoubled == 2) {
        // 论文查重挑战波清场：30 秒内清空则获得免死金牌。
        if (state_.eventTimer > 0.0f) {
            state_.maxHp += 10;
            state_.hp = std::min(state_.maxHp, state_.hp + 10);
            state_.showBanner(L"免死金牌！答卷耐久 +10", 3.0f);
            state_.toast(L"限时清空成功，获得免死金牌", 3.0f);
        } else {
            state_.toast(L"论文查重超时，挑战失败", 2.5f);
        }
        state_.nextWaveDoubled = 0;
        state_.eventType = EventType::None;
    }
    prevInPrep_ = state_.inPrep;

    updateEvents(dt);
    processDropTowers();
    checkEnd();
}

void Game::checkEnd() {
    if (state_.phase != Phase::Running) return;

    if (state_.hp <= 0) {
        state_.hp = 0;
        state_.phase = Phase::Lost;
        state_.buildKind = TowerKind::None;
        state_.selectedCell = {-1, -1};
        state_.helpOpen = false;
        effects_.screenShake(14.0f, 0.6f);
        state_.toast(L"答卷耐久归零……", 3.0f);
        sound::defeat();
        return;
    }

    if (waves_.allCleared() && monsters_.aliveCount() == 0) {
        state_.phase = Phase::Won;
        state_.score += state_.hp * 2;
        state_.buildKind = TowerKind::None;
        state_.selectedCell = {-1, -1};
        state_.helpOpen = false;
        state_.toast(L"全部波次完成，答卷守住！", 3.0f);
        sound::victory();
    }
}

// =============================================================================
//  随机事件 / 成就
// =============================================================================
void Game::rollRandomEvent() {
    // 有事件等待选择 / 挑战进行中时不重复触发。
    if (state_.plagiarismOffer) return;
    if (state_.nextWaveDoubled == 2) return;

    const float roll = Renderer::noise01(state_.waveNo,
                                         static_cast<int>(time_ * 1000.0f), 1);
    if (roll >= config::kEventChance) return;

    const EventType types[6] = {
        EventType::Quiz,        EventType::NetworkDown,
        EventType::Substitute,  EventType::Cheat,
        EventType::Plagiarism,  EventType::Cleanup};
    int idx = static_cast<int>(
        Renderer::noise01(state_.waveNo, 2, 5) * 6.0f);
    // 替考风波（变异 BOSS）前期太致命，第 6 波起才会出现；早期改触发突击测验。
    if (types[idx] == EventType::Substitute && state_.waveNo < 6) {
        idx = 0;
    }
    triggerEvent(types[idx]);
}

void Game::triggerEvent(EventType type) {
    switch (type) {
        case EventType::Quiz: {
            state_.eventType = type;
            state_.eventTimer = 15.0f;
            state_.speedMult = 1.30f;
            state_.goldMult = 2.0f;
            state_.showBanner(L"【突击测验】", 2.2f);
            state_.toast(L"15 秒内怪物移速 +30%，但击杀金币翻倍！", 3.2f);
            break;
        }
        case EventType::NetworkDown: {
            state_.eventType = type;
            const int route =
                (Renderer::noise01(3, state_.waveNo, 9) < 0.5f) ? 0 : 1;
            state_.eventRoute = route;
            waves_.blockRoute(route, state_);
            state_.showBanner(L"【宿舍断网】", 2.2f);
            state_.toast(route == 0 ? L"主路断网，本波怪物只走侧门"
                                    : L"侧门断网，本波怪物只走主路",
                         3.2f);
            break;
        }
        case EventType::Substitute: {
            state_.eventType = type;
            const int count =
                1 + ((Renderer::noise01(4, state_.waveNo, 13) < 0.5f) ? 1 : 0);
            for (int i = 0; i < count; ++i) {
                monsters_.spawnSubstituteBoss(i % 2);
            }
            state_.showBanner(L"【替考风波】", 2.2f);
            state_.toast(L"变异 BOSS 混入考场！击杀后掉落高级塔", 3.2f);
            break;
        }
        case EventType::Cheat: {
            state_.eventType = type;
            monsters_.markInvisibleRandom(0.35f);
            state_.showBanner(L"【抄袭作弊】", 2.2f);
            state_.toast(L"部分怪隐身了！用英语塔减速或题库塔 AOE 显形", 3.2f);
            break;
        }
        case EventType::Plagiarism: {
            state_.eventType = type;
            state_.plagiarismOffer = true;
            state_.showBanner(L"【论文查重】", 2.2f);
            state_.toast(L"是否接受限时挑战？（Y 接受 / N 拒绝）", 3.2f);
            break;
        }
        case EventType::Cleanup: {
            state_.eventType = type;
            towers_.shuffleAllTowers(map_, state_, effects_);
            state_.showBanner(L"【大扫除】", 2.2f);
            break;
        }
        default:
            break;
    }
}

void Game::updateEvents(float dt) {
    if (state_.eventTimer <= 0.0f) return;
    state_.eventTimer -= dt;
    if (state_.eventTimer > 0.0f) return;
    state_.eventTimer = 0.0f;
    if (state_.eventType == EventType::Quiz) {
        state_.speedMult = 1.0f;
        state_.goldMult = 1.0f;
        state_.eventType = EventType::None;
        state_.toast(L"突击测验结束，怪物恢复正常", 2.0f);
    }
}

void Game::checkAchievements() {
    static const int milestones[4] = {10, 30, 50, 100};
    static const wchar_t* names[4] = {L"早八全勤", L"图书馆钉子户", L"顺利毕业",
                                      L"延毕战神"};
    for (int i = 0; i < 4; ++i) {
        if (state_.waveNo >= milestones[i] && !state_.achievement[i]) {
            state_.achievement[i] = true;
            state_.score += 500;
            state_.showBanner(std::wstring(L"成就解锁 · ") + names[i], 3.5f);
            state_.toast(L"坚持到第 " + std::to_wstring(milestones[i]) +
                             L" 波！",
                         3.0f);
        }
    }
}

void Game::processDropTowers() {
    while (state_.dropTowerPending > 0) {
        --state_.dropTowerPending;
        towers_.placeRandomMergedTower(map_, state_, effects_);
    }
}

// =============================================================================
//  绘制
// =============================================================================
void Game::render() {
    if (!renderer_.ok()) return;

    renderer_.beginFrame(theme::kPaperDeep);
    // 试卷命中时整屏轻微震颤；无震动时 offset 为 0，不影响正常画面。
    renderer_.setCameraOffset(effects_.shakeOffset(time_));

    MapPreview preview;
    if (state_.phase == Phase::Running && state_.buildKind != TowerKind::None &&
        state_.hoverCell.valid() && !towers_.find(state_.hoverCell)) {
        const auto& stats = towerStats(state_.buildKind);
        preview.active = true;
        preview.cell = state_.hoverCell;
        preview.rangePx = stats.rangeCells * config::kCell;
        preview.valid = map_.canBuild(state_.hoverCell) &&
                        state_.points >= stats.cost;
        preview.color = towerColor(state_.buildKind);

        const int dr[4] = {-1, 1, 0, 0};
        const int dc[4] = {0, 0, -1, 1};
        for (int i = 0; i < 4 && !preview.mergeMode; ++i) {
            const Cell neighbor{state_.hoverCell.r + dr[i],
                                state_.hoverCell.c + dc[i]};
            if (towers_.find(neighbor)) {
                TowerKind result = TowerKind::None;
                if (findMerge(state_.buildKind, towers_.find(neighbor)->kind(),
                              result)) {
                    preview.mergeMode = true;
                }
            }
        }
    }

    mapRenderer_.draw(renderer_, map_, time_,
                      preview.active ? &preview : nullptr, state_.waveNo,
                      waves_.usedRouteMask(), state_.inPrep);
    towers_.draw(renderer_, map_, state_, monsters_, time_);
    monsters_.draw(renderer_, map_, state_.focusTargetId, time_);
    effects_.draw(renderer_, time_);
    ui_.draw(renderer_, state_, map_, towers_, waves_, mouse_, time_);
    drawMinimap(renderer_);

    if (showFps_) {
        const std::wstring label =
            L"FPS " + std::to_wstring(static_cast<int>(fps_ + 0.5f));
        const RectF box{1196.0f, 778.0f, 118.0f, 20.0f};
        renderer_.fillRoundRect(box, 10.0f, 0xE60E1A2C);
        renderer_.strokeRoundRect(box, 10.0f, withAlpha(theme::kGold, 0.4f),
                                  0.9f);
        renderer_.text(label, box, 9.0f, theme::kGoldPale, TextAlign::Center,
                       TextVAlign::Middle, theme::kFontMono);
    }

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width > 0 && height > 0) {
        HDC dc = GetDC(hwnd_);
        renderer_.endFrame(dc, width, height);
        ReleaseDC(hwnd_, dc);
        ValidateRect(hwnd_, nullptr);
    }
}

void Game::drawMinimap(Renderer& renderer) {
    // 小地图：左下角一屏看清全局（道路 / 入口 / 答卷 / 塔 / 怪）。
    if (state_.phase != Phase::Running && state_.phase != Phase::Paused) {
        return;
    }

    const RectF box{48.0f, 632.0f, 216.0f, 120.0f};
    renderer.shadow(box, 9.0f, 12.0f, 0x66000000, 4.0f);
    renderer.gradientRoundRect(box, 9.0f, 0xF41A2A42, 0xF40B1526);
    renderer.strokeRoundRect(box, 9.0f, withAlpha(theme::kGold, 0.65f), 1.2f);
    renderer.fillRoundRect({box.x + 8.0f, box.y + 7.0f, 3.0f, 12.0f}, 1.5f,
                           theme::kGold);
    renderer.text(L"战场", {box.x + 16.0f, box.y + 3.0f, 56.0f, 18.0f}, 9.0f,
                  theme::kGoldPale, TextAlign::Left, TextVAlign::Middle,
                  theme::kFontSans, true);
    renderer.text(L"MINIMAP", {box.x + 70.0f, box.y + 3.0f, 80.0f, 18.0f}, 6.6f,
                  withAlpha(theme::kInkFaint, 0.75f), TextAlign::Left,
                  TextVAlign::Middle, theme::kFontSans, false);

    // 小地图内区（避开标题栏）
    const RectF inner{box.x + 8.0f, box.y + 24.0f, box.w - 16.0f,
                      box.h - 32.0f};
    renderer.fillRoundRect(inner, 5.0f, 0xFF122E2C);
    renderer.strokeRoundRect(inner, 5.0f, withAlpha(theme::kLineStrong, 0.55f),
                             0.8f);

    const float sx = inner.w / config::kMapW;
    const float sy = inner.h / config::kMapH;
    const auto toMini = [&](const Vec2& p) {
        return Vec2{inner.x + (p.x - config::kMapX) * sx,
                    inner.y + (p.y - config::kMapY) * sy};
    };

    // 道路
    renderer.pushClip(inner);
    for (int route = 0; route < map_.routeCount(); ++route) {
        const auto& pts = map_.pathPoints(route);
        std::vector<Vec2> mini;
        mini.reserve(pts.size());
        for (const auto& p : pts) mini.push_back(toMini(p));
        renderer.polyline(mini, withAlpha(theme::kRoadLight, 0.85f), 4.0f,
                          false, false);
        renderer.polyline(mini, withAlpha(theme::kGold, 0.55f), 1.0f, false,
                          false);
    }

    // 入口
    for (int route = 0; route < map_.routeCount(); ++route) {
        const Vec2 entry = toMini(map_.pointAtDistance(route, 0.0f));
        renderer.fillCircle(entry, 2.6f,
                            route == 0 ? theme::kRed : theme::kBlue);
    }

    // 两份答卷终点
    for (int route = 0; route < map_.endCount(); ++route) {
        const Vec2 end = toMini(map_.cellCenter(map_.endCell(route)));
        renderer.glow(end, 7.0f, theme::kGold, 0.7f);
        renderer.fillCircle(end, 2.8f, theme::kGoldPale);
        renderer.strokeCircle(end, 4.6f, withAlpha(theme::kGold, 0.8f), 0.9f);
    }

    // 塔（按学科色的小点 + 一字柔光）
    for (const auto& tower : towers_.towers()) {
        if (!tower || !tower->alive()) continue;
        const Vec2 m = toMini(map_.cellCenter(tower->cell()));
        renderer.fillCircle(m, 3.2f, withAlpha(tower->color(), 0.28f));
        renderer.fillCircle(m, 1.8f, tower->color());
    }

    // 怪（BOSS 稍大）
    for (const auto& monster : monsters_.monsters()) {
        if (!monster.alive()) continue;
        const Vec2 m = toMini(monster.position());
        renderer.fillCircle(m, monster.isBoss() ? 2.8f : 1.7f,
                            mixColor(monster.stats().color, 0xFFFFFFFF, 0.2f));
    }
    renderer.popClip();
}

} // namespace cwd
