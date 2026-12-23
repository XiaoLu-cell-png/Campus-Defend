// =============================================================================
//  TowerCatalog.h  ·  塔的“设定集”（B 模块）
//  ---------------------------------------------------------------------------
//  把数值和文案集中到一张表里：
//      · Tower 只管实例状态（冷却、血量、位置）；
//      · UI 只管取名字、价格、颜色；
//      · 合体表也在这里，方便答辩时一页展示。
// =============================================================================
#pragma once

#include "../core/Types.h"

#include <vector>

namespace cwd {

// 克制倍率表：用具名字段替代原来的 bonus[4]（拖/困/忘/BOSS），
// 调数值时按怪物名赋值，编译器帮忙防“下标填错”。
struct BonusTable {
    float vsProcrastinator = 1.0f; // 拖延怪
    float vsSleepy = 1.0f;         // 瞌睡怪
    float vsForgetful = 1.0f;      // 失忆怪
    float vsBoss = 1.0f;           // 挂科 BOSS

    float forMonster(MonsterKind kind) const {
        switch (kind) {
            case MonsterKind::Procrastinator: return vsProcrastinator;
            case MonsterKind::Sleepy:         return vsSleepy;
            case MonsterKind::Forgetful:      return vsForgetful;
            case MonsterKind::Boss:           return vsBoss;
        }
        return 1.0f;
    }
};

struct TowerStats {
    TowerKind kind = TowerKind::None;
    const wchar_t* glyph = L"?";
    const wchar_t* name = L"未知";
    const wchar_t* role = L"";
    const wchar_t* description = L"";
    const wchar_t* shortHint = L"";

    int cost = 0;
    float damage = 0.0f;
    float interval = 1.0f;
    float rangeCells = 0.0f;
    float splashCells = 0.0f;

    // 题库/真题：按“目标最大生命值”结算，不再使用固定 damage。
    // percentMaxHp = 0 表示普通固定伤害塔。
    float percentMaxHp = 0.0f;
    float splashDamageRatio = 0.5f;
    bool globalRange = false;

    // 算法：基础只打 1 个目标；升级后增加穿透目标数。
    // penetrationRatios[i] 是第 i 个目标的伤害比例（下标 0 为主目标）。
    int penetrationTargets = 1;
    float penetrationRatios[4] = {1.0f, 0.0f, 0.0f, 0.0f};

    // 程序：单次齐射的子弹数（1 表示单发）。
    int programShots = 1;

    // 综测：每升 1 级，额外按目标最大生命值的 2.8% 回血（仅升级后生效）。
    float healMaxHpRatioPerLevel = 0.0f;

    // 翻译：升级后新增的“眩晕结束后减速”。与普通减速分开计算，可和英语塔叠加。
    float postStunSlowPercent = 0.0f;
    float postStunSlowDuration = 0.0f;

    // 合成塔升级费用：Lv.1→2、2→3、3→4。
    // 实际数值由 TowerCatalog.cpp 中各合成塔逐项覆盖，这里只是结构默认初值。
    int upgradeCosts[3] = {50, 100, 200};

    float slowPercent = 0.0f;   // 0.4 = 速度降低 40%
    float slowDuration = 0.0f;
    float stunDuration = 0.0f;

    // 范围光波半径（格）：>0 时减速/眩晕按命中点为中心的范围波施加，0=单体。
    float slowWaveCells = 0.0f;
    float stunWaveCells = 0.0f;

    int maxHp = 140;

    bool aura = false;
    bool globalAura = false;
    bool chain = false;//光束攻击
    bool generatesPoints = false;

    float auraBonus = 0.0f;     // 增伤比例（光环塔）
    float healPerSecond = 0.0f; // 每秒治疗周围塔的生命值（思政/综测）
    float defenseAura = 0.0f;   // 给周围塔的减伤比例 0..1（体测塔）
    float defenseRangeCells = 0.0f;
    float pointsPerSecond = 0.0f;

    // 体/体测塔：周期性给范围内塔套护盾。
    int   shieldPerWave = 0;      // 每次脉冲的护盾值
    float shieldInterval = 0.0f;  // 脉冲间隔（秒）

    std::uint32_t color = 0xFFC6A14A;
    BonusTable bonus;
};

struct MergeRecipe {
    TowerKind a = TowerKind::None;
    TowerKind b = TowerKind::None;
    TowerKind result = TowerKind::None;
    const wchar_t* formula = L"";
    const wchar_t* note = L"";
};

// 所有塔的静态资料
const TowerStats& towerStats(TowerKind kind);

// 合成塔在指定升级次数（0...3）下的实例数值。
// 0 = 刚合体，1/2/3 = 已升级次数。
TowerStats upgradedTowerStats(TowerKind kind, int upgradeCount);

// UI 用：六张基础塔卡，顺序固定
const std::vector<TowerKind>& baseTowerKinds();
const std::vector<TowerKind>& allTowerKinds();

int towerCost(TowerKind kind);
std::wstring towerName(TowerKind kind);
std::wstring towerGlyph(TowerKind kind);
std::uint32_t towerColor(TowerKind kind);
float towerRangePx(TowerKind kind);

// 克制倍率：塔种 × 怪物种
float towerBonus(TowerKind tower, MonsterKind monster);

// 合体表
const std::vector<MergeRecipe>& mergeRecipes();
bool findMerge(TowerKind a, TowerKind b, TowerKind& result,
               const MergeRecipe** recipe = nullptr);
int mergedSellValue(TowerKind kind);

// “数 + 码 = 算法”这类短句，UI 配方列表用
std::wstring recipeFormula(const MergeRecipe& recipe);

} // namespace cwd
