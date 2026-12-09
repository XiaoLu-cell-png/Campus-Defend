# D 模块 · UI、波次与胜负闭环

> 负责人：组员 D  
> 定位：让玩家“看得懂”，让关卡“有始有终”。  
> 源码：5 个文件，约 1575 行（含注释）。

## 1. 文件清单

| 文件 | 作用 |
|---|---|
| `GameState.h` | 四人共享的唯一数据源、Phase 枚举、BuildSelection |
| `WaveManager.h/.cpp` | 五波配额、准备倒计时、刷怪、精英、提前开波 |
| `UI.h/.cpp` | HUD、塔卡、开始/暂停/帮助/结算、点击意图 |

## 2. GameState：唯一数据源

```cpp
enum class Phase { Ready, Running, Paused, Won, Lost };

struct GameState {
    Phase phase = Phase::Ready;
    int waveNo = 0, totalWaves = 5;
    int hp = 100, maxHp = 100;
    int points = 280;
    int killed = 0, leaked = 0;
    int selectedTower = -1;
    Cell hover{-1,-1};
    BuildSelection buildKind;
    std::wstring toast;
    float toastTimer = 0.0f;
    float prepTimer = 8.0f;
};
```

字段归属：

| 字段 | 谁写 | 谁读 |
|---|---|---|
| `phase` | D（`Game::checkEnd`） | 所有人 |
| `waveNo` | D | UI |
| `hp` | C（漏怪） | UI |
| `points` | B（放塔/出售/击杀奖励） | UI |
| `killed/leaked` | C | UI / 结算 |
| `selectedTower` | D（UI） | B / UI |
| `buildKind` | D（UI） | B / UI |
| `toast` | 所有人 | UI |

原则：**UI 只读 `const GameState&`**；B/C 改数据通过非 const 引用；D 负责显示。

## 3. Phase 状态机

```
Ready --Enter/开始--> Running
Running --空格--> Paused --空格--> Running
Running --hp<=0--> Lost
Running --最后一波清场--> Won
Won/Lost --R--> Ready
```

- 同一时刻只有一个状态，不存在“既赢又输”。
- `Game::update` 开头 `if (phase != Running) return;`，暂停时所有计时冻结。
- 胜负只在 `Game::checkEnd()` 判一次；`UI::draw` 只认 `phase`，不写 `if (hp<=0)`。

## 4. WaveManager

```cpp
void WaveManager::update(double dt, MonsterManager& monsters, GameState& state) {
    if (state.phase != Phase::Running) return;

    if (prepTimer_ > 0) {
        prepTimer_ -= dt;
        if (prepTimer_ <= 0) beginWave();
        return;
    }

    if (spawned_ < quota_) {
        spawnTimer_ -= dt;
        while (spawnTimer_ <= 0 && spawned_ < quota_) {
            spawnOne(monsters);
            spawnTimer_ += interval_;
        }
    }

    if (spawned_ >= quota_ && monsters.empty())
        advanceWave(state);
}
```

要点：

- 倒计时 `-= dt`；刷怪 `while` 补刷，卡帧时一次刷多只。
- `spawnTimer_ += interval_` 而非 `= interval_`，保留余量，长期平均间隔准确。
- 准备阶段 `prepTimer_` 8 秒；点“提前开波”立即结束并奖励 30 灵感。

五波配额：

```
W1  10 拖
W2  12 拖 + 2 困
W3  12 忘 + 4 拖 + 1 困
W4  16 拖 + 3 困 + 3 忘
W5  18 拖 + 3 困 + 3 忘 + 1 挂
```

每 5 只普通怪晋级一只“补考精英”。

## 5. UI 布局

- 顶栏：校徽、标题、波次 `1/5`、剩余、耐久条、灵感、帮助 `?`。
- 中部：地图 1024×576；左/右留白。
- 右栏：建造台 2×3 卡片 → 选中详情（伤害/射程/耐久/升级/出售）→ 合体提示 → 提前开波。
- 底栏：操作提示、准备倒计时、FPS。
- 覆盖层：开始页、暂停页、考场手册、胜利/失败结算。

## 6. 点击意图

```cpp
enum class UiAction { None, Start, Restart, TogglePause, ToggleHelp, SkipPrep, SellSelected };

UiAction UI::handleClick(const Vec2& p, GameState& s, const Map& map,
                         const TowerManager& towers, const WaveManager& waves);
```

UI 不直接改游戏数据，只返回意图；`Game` 统一执行。这样换界面/加暂停不会把规则弄丢。

## 7. 胜负结算

```cpp
void Game::checkEnd() {
    if (state_.phase != Phase::Running) return;
    if (state_.hp <= 0) { state_.phase = Phase::Lost; return; }
    if (waves_.allWavesDone() && monsters_.empty()) state_.phase = Phase::Won;
}
```

结算页显示：坚守波次、击败数、漏怪数、剩余耐久、评分 S/A/B/C。

## 8. 验收点

- [x] 开始/暂停/帮助/结算/重开完整闭环。
- [x] 五波逐波刷新、清场自动进下一波。
- [x] 提前开波奖励 30 灵感。
- [x] HUD 数值实时、耐久条颜色随比例变化。
- [x] 塔卡可选中、可放置、可出售。
- [x] 胜负只在 update 判，draw 只显示。

## 9. 答辩 Q&A

**Q：为什么 UI 不直接扣血/加分？**  
A：UI 每帧都调用，在这里改数据会重复结算；换界面/加暂停会把规则弄丢。规则属于 update。

**Q：为什么 `remain` 不存？**  
A：`remain = 未刷出 + 场上存活` 是派生量，每帧重算不会错；手工维护容易漏减。

**Q：五波太短？**  
A：课程演示 5 波约 8–10 分钟，足够展示全部机制；配额表是数据，加波次只加一行。

## 10. 对接说明

- 需要 A 的 `Map / GameState 重置 / 渲染`。
- 需要 B 的 `TowerManager::all / selected / sellAt` 用于详情面板。
- 需要 C 的 `MonsterManager::empty / aliveCount` 用于剩余与清场判断。
- `UI::draw` 由 `Game::render` 最后调用，保证覆盖在地图与单位之上。
