# C 模块 · 怪物系统与战斗伤害

> 负责人：组员 C  
> 定位：让怪物“会走会打”，让伤害“算得清”。  
> 源码：7 个文件，约 1424 行（含注释）。

## 1. 文件清单

| 文件 | 作用 |
|---|---|
| `Monster.h/.cpp` | 怪物状态、血量、速度、路径、护盾、精英、BOSS |
| `MonsterManager.h/.cpp` | 刷怪、行走、攻击塔、扣答卷耐久、清理死亡 |
| `MonsterDraw.cpp` | 怪物、血条、状态图标、BOSS 绘制 |
| `Effects.h/.cpp` | 飘字、粒子、光束、震屏 |

## 2. 四种怪物

| 类型 | 汉字 | 基础 HP | 速度 | 特性 |
|---|---|---:|---:|---|
| Sleepy | 困 | 124 | 44 | 慢速肉盾 |
| Procrastinate | 拖 | 70 | 68 | 数量多、标准速度 |
| Forgetful | 忘 | 92 | 58 | 每 3.2s 清自身减速/易伤 |
| Boss | 挂 | 2200 | 30 | 62% 血召唤、狂暴、范围攻击塔 |

精英规则：每 5 只普通怪晋级一只“补考精英”，HP ×1.45、速度 ×1.06、20% 护盾，名字前缀“补考”。

## 3. 每帧更新顺序

```cpp
void MonsterManager::update(double dt, Map& map, TowerManager& towers,
                            GameState& state, Effects& fx) {
    for (Monster& m : monsters_) {
        if (!m.alive()) continue;
        m.advance(dt, map);                 // 1. 沿路径走
        if (m.reachedEnd()) {               // 2. 到终点扣耐久
            state.hp -= m.leakDamage();
            m.kill();
            continue;
        }
        m.tickStatus(dt);                   // 3. 减速/易伤/清 buff/护盾
        m.tryAttackTower(dt, towers, fx);   // 4. 打塔
        if (m.kind == MonsterKind::Boss)    // 5. BOSS 阶段
            updateBossPhase(m, state, fx);
    }
    removeDead();                           // 6. erase-remove
}
```

先走、再判终点、再打塔：避免怪已经到终点还打塔；死亡统一在帧末清理，避免遍历时迭代器失效。

## 4. 路径行走

```cpp
float remain = m.speed * dt * m.slowFactor();
while (remain > 0.0f && m.pathIndex + 1 < path.size()) {
    const Vec2 target = map.cellCenter(path[m.pathIndex + 1]);
    const float dist = length(target - m.pos);
    if (remain < dist) {
        m.pos += normalize(target - m.pos) * remain;
        remain = 0.0f;
    } else {
        m.pos = target;
        remain -= dist;
        ++m.pathIndex;
    }
}
```

用 `while` 而非 `if`：低帧率时一帧可能跨过多个拐点，`if` 会卡在拐角。

## 5. 伤害结算

```cpp
void Monster::takeDamage(int amount, DamageType type, Effects& fx) {
    if (!alive()) return;
    int dmg = amount;
    if (type == DamageType::Shu && kind == MonsterKind::Sleepy) dmg = int(dmg * 1.35f);
    if (type == DamageType::TiKu && kind == MonsterKind::Boss)   dmg = int(dmg * 1.25f);
    if (shield_ > 0) { int absorbed = std::min(shield_, dmg); shield_ -= absorbed; dmg -= absorbed; }
    if (vulnerableTimer_ > 0) dmg = int(dmg * 1.15f);
    hp_ -= dmg;
    fx.damageText(pos, dmg, ...);
    if (hp_ <= 0) { alive_ = false; fx.burst(...); }
}
```

顺序：克制加成 → 护盾吸收 → 易伤 → 扣血 → 死亡特效。护盾先扣，避免“护盾还在但血没了”。

## 6. BOSS 阶段

- 血量首次 ≤ 62%：`bossPhase_ = true`，召唤 3 只拖延怪，攻速/移速提升，震屏 + 飘字“挂科 BOSS 狂暴了”。
- 只触发一次，用 `bool` 防重复。
- BOSS 攻击塔时，以自身为中心 2.4 格范围，命中多座塔。
- 死亡给大量灵感 + 全屏震屏。

## 7. 状态与克制

| 状态 | 来源 | 效果 |
|---|---|---|
| `slowTimer_` | 英语塔 / 翻译塔 | 速度 ×0.55–0.85 |
| `vulnerableTimer_` | 翻译塔眩晕结束 | 受到伤害 +15% |
| `shield_` | 精英怪 | 先扣护盾 |
| `cleanseTimer_` | 失忆怪自身 | 每 3.2s 清减速/易伤 |
| `enraged_` | BOSS | 攻速/移速提升 |

克制表：数→困 +35%，码→忘 +25%，题→挂 +25%，英→拖 减速更强。

## 8. Effects

```cpp
struct Particle { Vec2 pos, vel; float life, maxLife; Color color; float size; };
struct FloatingText { Vec2 pos; std::wstring text; float life, maxLife; Color color; };
struct Beam { Vec2 from, to; float life, maxLife; Color color; };
```

- `damageText`：伤害数字上浮淡出。
- `burst`：死亡/命中粒子，随机方向 + 重力。
- `beam`：代码塔/算法塔的瞬时射线。
- `shake`：BOSS 死亡/大伤害震屏，绘制时给所有坐标加随机偏移。
- 所有计时乘 `dt`，绘制按 `life/maxLife` 算透明度。

## 9. 验收点

- [x] 四种怪外观/属性/行为可区分。
- [x] 怪沿折线走，不穿墙、不卡拐角。
- [x] 到终点扣答卷耐久并消失。
- [x] 怪会打塔，体测塔嘲讽优先。
- [x] 精英护盾、失忆清 buff、BOSS 召唤/狂暴生效。
- [x] 伤害飘字、粒子、光束、震屏正常。

## 10. 答辩 Q&A

**Q：为什么怪能打塔？**  
A：这是策略点：体测塔高耐久+嘲讽，保护后排；塔无敌的话肉盾没有意义。

**Q：失忆怪清 buff 会不会让英语塔废掉？**  
A：会克制，但英语塔便宜、攻速快，可以多座覆盖；翻译塔的眩晕是命中瞬间，清除的是后续减速，不会完全无效。

**Q：BOSS 范围攻击会不会一次打掉所有塔？**  
A：有冷却和 2.4 格范围限制，且体测塔吸仇恨；玩家需要把肉盾放 BOSS 路径附近。

## 11. 对接说明

- 需要 A 的 `Map::path / cellCenter`。
- 需要 B 的 `TowerManager::all()`、`Tower::takeDamage`、塔的 `taunt`。
- 需要 D 的 `GameState::hp / killed / leaked / points`。
- 绘制函数在 `MonsterDraw.cpp`，特效在 `Effects.cpp`，由 `Game::render` 调用。
