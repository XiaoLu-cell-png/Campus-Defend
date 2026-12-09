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

    float slowPercent = 0.0f;   // 0.4 = 速度降低 40%
    float slowDuration = 0.0f;
    float stunDuration = 0.0f;

    int maxHp = 140;

    bool aura = false;
    bool globalAura = false;
    bool taunt = false;
    bool chain = false;
    bool generatesPoints = false;

    float auraBonus = 0.0f;     // 增伤比例
    float pointsPerSecond = 0.0f;

    std::uint32_t color = 0xFFC6A14A;
    float bonus[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // 拖/困/忘/BOSS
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
