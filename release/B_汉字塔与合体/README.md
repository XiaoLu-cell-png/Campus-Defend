# B 模块 · 汉字防御塔与合体系统

> 负责人：组员 B  
> 定位：让玩家“有塔放”，让汉字“能合体”。  
> 源码：7 个文件，约 1527 行（含注释）。

## 1. 文件清单

| 文件 | 作用 |
|---|---|
| `TowerCatalog.h/.cpp` | 六种塔数值表、六种合体配方、查询函数 |
| `Tower.h/.cpp` | 单塔状态：等级、HP、冷却、减速、光环、受伤 |
| `TowerManager.h/.cpp` | 放置/出售/合体/索敌/开火/伤害结算 |
| `TowerDraw.cpp` | 塔、攻击特效、建造台卡片绘制 |

## 2. 六种塔

| 汉字 | 名称 | 角色 | 造价 | 伤害 | 射程 | 间隔 | 特性 |
|---|---|---|---:|---:|---:|---:|---|
| 数 | 高数塔 | Single | 90 | 32 | 2 | 1.04s | 对瞌睡怪 +35% |
| 码 | 代码塔 | Rapid | 60 | 9 | 1 | 0.27s | 三连击，对失忆怪 +25% |
| 英 | 英语塔 | Slow | 70 | 8 | 2 | 0.85s | 命中减速 15% |
| 思 | 思政塔 | Aura | 80 | 0 | 2 | — | 周围塔 +18% 伤害 |
| 体 | 体测塔 | Tank | 100 | 10 | 1 | 1.35s | 1400 耐久，嘲讽 |
| 题 | 题库塔 | Aoe | 110 | 18 | 2 | 1.25s | 范围爆炸，对 BOSS +25% |

## 3. 合体配方

| 输入（相邻四格） | 输出 | 作用 |
|---|---|---|
| 数 + 码 | 算法 | 超远射程、穿透 |
| 英 + 英 | 翻译 | 减速 + 眩晕 |
| 题 + 题 | 真题 | 大范围爆发 |
| 思 + 思 | 综测 | 全图增伤 |
| 体 + 体 | 体测 | 超高耐久 |
| 码 + 码 | 程序 | 极快攻速 |

规则：

- 只扫描上下左右四格，不扫描斜角。
- 配方顺序无关：`matchMerge` 先按 `TowerKind` 枚举值排序。
- 新塔放在**被点击塔**的格子；等级 = `max(a.level,b.level)+1`；HP 回满并随等级成长。
- 被合并塔从容器移除、释放格子；飘字“数 + 码 = 算法 · 合体成功”。

## 4. 放置流程

```cpp
bool TowerManager::place(const Cell& cell, TowerKind kind, GameState& state) {
    if (!map.canBuild(cell)) { toast("这里不能建造"); return false; }
    if (towerAt(cell))       { toast("格子已被占用"); return false; }
    const TowerStats& s = TowerCatalog::statsOf(kind);
    if (state.points < s.cost) { toast("灵感不足"); return false; }
    state.points -= s.cost;
    towers_.push_back(Tower(kind, cell));
    return true;
}
```

三重校验：地形 → 占用 → 灵感；任何一步失败都不扣灵感。

## 5. 索敌

```cpp
Tower* TowerManager::findTarget(const Tower& t) {
    Tower* best = nullptr;
    float bestProgress = -1.0f;
    for (Monster& m : monsters.all()) {
        if (!m.alive()) continue;
        if (distance(m.pos, map.cellCenter(t.cell)) > t.rangePx()) continue;
        const float p = m.pathProgress();   // pathIndex + segmentT
        if (p > bestProgress) { bestProgress = p; best = &m; }
    }
    return best;
}
```

选“路径进度最靠前”的怪，而不是最近：优先打快漏的，策略更合理。

## 6. 攻击类型

- **单体**：直接 `takeDamage`。
- **连击**：一次 3 发，按 60/30/10 分配；每发独立命中特效。
- **AOE**：以目标为中心，`splashRadius` 内全部受伤。
- **减速**：给怪加 `slowTimer`（英语塔 15%，翻译塔更强）。
- **光环**：不攻击，刷新范围内塔的 `auraBonus`。
- **嘲讽**：体测塔高 HP，怪物优先打它。

## 7. 合体代码骨架

```cpp
void TowerManager::tryMerge(int index, GameState& state) {
    Tower& a = towers_[index];
    for (const Cell& n : map.neighbors4(a.cell)) {
        Tower* b = towerAt(n);
        if (!b || b == &a) continue;
        const MergeKind mk = TowerCatalog::matchMerge(a.kind, b->kind);
        if (mk == MergeKind::None) continue;
        a.kind = TowerCatalog::resultOf(mk);
        a.level = std::max(a.level, b->level) + 1;
        a.hp = a.maxHp();
        eraseTower(b);
        state.toast = ...;
        effects.burst(map.cellCenter(a.cell), theme::kGold, 20);
        return;
    }
}
```

## 8. 验收点

- [x] 六种塔数值不同、定位可区分。
- [x] 草地可放、道路不可放、灵感不足有提示。
- [x] 相邻数+码可合体成算法，等级+1、回血。
- [x] 出售返还 60%，格子释放。
- [x] 光环/减速/嘲讽/AOE 均生效。
- [x] 塔卡显示造价、伤害、射程、克制。

## 9. 答辩 Q&A

**Q：为什么用枚举不用字符串匹配？**  
A：枚举编译期可检查、比较快；显示时才转汉字。配方表是数据，新增配方不改扫描逻辑。

**Q：合体后为什么放在点击格？**  
A：玩家点哪座塔，就以哪座塔为“主塔”，符合直觉；避免两格都消失后玩家不知道新塔在哪。

**Q：光环塔不攻击会不会太弱？**  
A：+18% 在塔密度高时收益超过一座单体塔，而且它便宜、占地少，是铺场核心。

## 10. 对接说明

- 需要 A 的 `Map::neighbors4 / cellCenter / canBuild`。
- 需要 C 的 `MonsterManager::all()`、`Monster::takeDamage / slowTimer / pathProgress`。
- 需要 D 的 `GameState::points / selectedTower / toast`。
- 绘制函数在 `TowerDraw.cpp`，由 `Game::render` 调用。
