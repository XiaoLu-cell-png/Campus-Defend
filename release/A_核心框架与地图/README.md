# A 模块 · 核心框架与地图系统

> 负责人：组员 A  
> 定位：让游戏“跑起来”，让怪物“有路走”。  
> 源码：12 个文件，约 2500 行（含 1042 行公共底层；A 个人核心 1458 行）。

## 1. 文件清单

| 文件 | 行数 | 作用 |
|---|---:|---|
| `main.cpp` | 137 | Win32 窗口、DPI、GDI+ 生命周期、消息循环 |
| `core/Game.h` | 68 | Game 类声明：模块成员、状态、输入/更新/渲染接口 |
| `core/Game.cpp` | 400 | 主循环、输入分发、模块调度、重置、胜负入口、FPS |
| `core/Map.h` | 60 | Cell / Tile / Map 接口 |
| `core/Map.cpp` | 168 | 网格初始化、路径生成、可建造判定、坐标转换 |
| `core/MapRenderer.h` | 34 | 地图绘制接口 + 静态缓存成员 |
| `core/MapRenderer.cpp` | 344 | 纸纹、网格、装饰、道路、入口、答卷绘制 |
| `core/Types.h` | 162 | Vec2 / Cell / RectF / 颜色工具 / 数学工具 |

## 2. 核心数据结构

```cpp
struct Cell {
    int row = -1, col = -1;
    bool valid() const;
    bool operator==(const Cell&) const;
};

enum class Tile { Grass, Road, Entry, Answer, Decoration };

class Map {
public:
    void init();
    const std::vector<Cell>& path() const;
    bool canBuild(const Cell&) const;
    Cell cellAt(const Vec2& pixel) const;
    Vec2 cellCenter(const Cell&) const;
    RectF cellRect(const Cell&) const;
    Tile tileAt(const Cell&) const;
    std::vector<Cell> neighbors4(const Cell&) const;
};
```

地图参数（`Config.h`）：

```cpp
kCols = 16; kRows = 9; kCell = 64;
kMapX = 64; kMapY = 128;      // 地图左上角
kCanvasW = 1440; kCanvasH = 810;
```

## 3. 主循环

```cpp
int Game::run() {
    timeBeginPeriod(1);
    while (running_) {
        pollMessages();
        const double dt = std::clamp(clock_.delta(), 0.0, 0.05);
        handleInput();
        if (state_.phase == Phase::Running) {
            waves_.update(dt, monsters_, state_, map_);
            monsters_.update(dt, map_, towers_, state_, effects_);
            towers_.update(dt, map_, monsters_, state_, effects_);
            checkEnd();
        }
        render();
        limitFrame();
    }
    timeEndPeriod(1);
}
```

为什么 `dt` 要 clamp：窗口拖动/断点会让单帧 `dt` 很大，不 clamp 怪物瞬移、计时器一次跳很多；0.05 是 20 FPS 的下限保护。

## 4. 地图与路径

路径是固定拐点数组：

```
(0,2) → (2,2) → (2,7) → (5,7) → (5,12) → (8,12) → (8,15)
```

- 道路格不可建造；入口/答卷/装饰不可建造。
- `cellAt`：`(pixel - origin) / cellSize` 向下取整，负坐标返回 `{-1,-1}`。
- 怪物在相邻拐点间线性插值，`pathIndex + segmentT` 表示进度。

## 5. 静态地图缓存

地图每帧重画数百个图元太慢（实测约 91 ms）。`MapRenderer` 内部有一个 `Renderer cache_`：

```cpp
if (dirty_) {
    cache_.beginFrame(theme::kPaperWarm);
    drawPaper(cache_);
    drawGrid(cache_);
    drawDecor(cache_);
    drawRoad(cache_);
    drawEntry(cache_);
    drawAnswer(cache_);
    dirty_ = false;
}
renderer.drawFrom(cache_, RectF{0, 0, kCanvasW, kCanvasH});
```

缓存后地图绘制降到 5–7 ms；`invalidate()` 在 `Game::resetSession` 调用。

## 6. 输入分发

```cpp
void Game::handleInput() {
    const bool clicked = mouse_.leftPressed;
    if (clicked && !ui_.blocksMap(mouse_.pos)) {
        const UiAction action = ui_.handleClick(mouse_.pos, state_, map_, towers_, waves_);
        if (action == UiAction::None) handleMapClick(mouse_.pos);
    }
    if (keyPressed(VK_SPACE)) togglePause();
    if (keyPressed('H')) ui_.toggleHelp();
    if (keyPressed('R')) resetSession();
}
```

## 7. 验收点

- [x] 9×16 网格、64 px 格子、地图居中。
- [x] 道路/入口/答卷/装饰不可建造。
- [x] 鼠标悬停显示格子与可建造状态。
- [x] 怪物沿固定路径从入口走到答卷。
- [x] 窗口缩放保持 16:9，黑边不闪。
- [x] F3 可显示 78–85 FPS。

## 8. 答辩 Q&A

**Q：为什么不用 A*？**  
A：塔防路线是关卡设计的一部分，固定路径可复现、好调数值；接口 `path()` 不变，未来可替换。

**Q：为什么地图要缓存？**  
A：地图是静态的，每帧重画纸纹/网格/装饰/道路约 91 ms；缓存后只贴一张图，5–7 ms。

**Q：`Game` 会不会太臃肿？**  
A：`Game` 只做调度和输入分发，具体规则在四个 Manager；它不直接改塔/怪内部状态，只通过接口调用。

## 9. 如何与其他模块对接

- B/C/D 都通过 `Map::cellCenter / cellRect / canBuild / neighbors4` 使用地图。
- `Game` 按 `waves → monsters → towers` 顺序调用，保证本帧刷出的怪能立刻被索敌。
- `GameState` 由 D 定义，A 只负责在 `resetSession` 重置它。
- `MapRenderer::invalidate()` 是 A 提供给 `Game` 的唯一缓存失效入口。
