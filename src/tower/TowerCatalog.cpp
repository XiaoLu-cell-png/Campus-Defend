// =============================================================================
//  TowerCatalog.cpp  ·  数值表与合体表
//  ---------------------------------------------------------------------------
//  想调平衡，只改这张表；TowerManager 不写死任何数值。
//  bonus 是具名字段（vsProcrastinator / vsSleepy / vsForgetful / vsBoss），
//  按怪物名赋值，避免下标错位。
// =============================================================================
#include "TowerCatalog.h"

#include "../core/Config.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace cwd {
namespace {

constexpr int kKindCount = 13;

int indexOf(TowerKind kind) {
    return static_cast<int>(kind);
}

// 同基础塔合体：保持色相不变，把明度压低，形成“更厚、更深”的学科色。
std::uint32_t deepenColor(std::uint32_t color, float factor) {
    const std::uint32_t a = color & 0xFF000000u;
    const std::uint32_t r = static_cast<std::uint32_t>(
        ((color >> 16) & 0xFFu) * factor);
    const std::uint32_t g = static_cast<std::uint32_t>(
        ((color >> 8) & 0xFFu) * factor);
    const std::uint32_t b = static_cast<std::uint32_t>((color & 0xFFu) * factor);
    return a | (r << 16) | (g << 8) | b;
}

std::array<TowerStats, kKindCount> buildCatalog() {
    std::array<TowerStats, kKindCount> table{};

    // ---- 数 · 高数塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Math)];
        s.kind = TowerKind::Math;
        s.glyph = L"数";
        s.name = L"高数塔";
        s.role = L"单体 · 高伤";
        s.shortHint = L"高伤单体，先点掉血厚的困";
        s.description = L"单发伤害最高，对瞌睡怪额外造成 35% 伤害。";
        s.cost = 90;
        s.damage = 35.0f;
        s.interval = 1.00f;
        s.rangeCells = 2.5f;
        s.maxHp = 140;
        s.color = 0xFFF2B24C;
        s.bonus.vsSleepy = 1.35f;
    }

    // ---- 码 · 代码塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Code)];
        s.kind = TowerKind::Code;
        s.glyph = L"码";
        s.name = L"代码塔";
        s.role = L"攻速 · 连击";
        s.shortHint = L"攻速极快，适合补刀";
        s.description = L"0.25 秒一发，弹道密集，对失忆怪有 25% 加成。";
        s.cost = 60;
        s.damage = 7.0f;
        s.interval = 0.25f;
        s.rangeCells = 1.9f;
        s.maxHp = 115;
        s.color = 0xFF3FD2C4;
        s.bonus.vsForgetful = 1.25f;
    }

    // ---- 英 · 英语塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::English)];
        s.kind = TowerKind::English;
        s.glyph = L"英";
        s.name = L"英语塔";
        s.role = L"减速 · 控场";
        s.shortHint = L"减速光波 40%，给后排争取时间";
        s.description = L"伤害不高，命中后放出范围减速光波，让怪物减速 40%，持续 1.7 秒。";
        s.cost = 70;
        s.damage = 8.0f;
        s.interval = 0.85f;
        s.rangeCells = 2.2f;
        s.slowPercent = 0.40f;
        s.slowDuration = 1.7f;
        s.slowWaveCells = 1.6f;
        s.maxHp = 120;
        s.color = 0xFFF07BA8;
        s.bonus.vsSleepy = 1.10f;
    }

    // ---- 思 · 思政塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Ideology)];
        s.kind = TowerKind::Ideology;
        s.glyph = L"思";
        s.name = L"思政塔";
        s.role = L"光环 · 增伤加血";
        s.shortHint = L"周围塔 +22% 伤害并回血";
        s.description = L"不攻击，为周围 3.0 格内的塔 +22% 伤害，并每秒回复 2.5 点耐久。";
        s.cost = 55;
        s.damage = 0.0f;
        s.interval = 1.0f;
        s.rangeCells = 3.0f;
        s.maxHp = 150;
        s.aura = true;
        s.auraBonus = 0.22f;
        s.healPerSecond = 2.5f;
        s.color = 0xFF74D08C;
    }

    // ---- 体 · 体测塔（肉盾 + 减伤光环） ------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Physique)];
        s.kind = TowerKind::Physique;
        s.glyph = L"体";
        s.name = L"体测塔";
        s.role = L"肉盾 · 减伤光环";
        s.shortHint = L"600 血，减伤 25% + 套护盾";
        s.description = L"高血量肉盾，不攻击，给周围 1.6 格内的塔 25% 减伤，并每 4 秒套一层 50 点护盾。";
        s.cost = 100;
        s.damage = 0.0f;
        s.interval = 1.35f;
        s.rangeCells = 1.35f;
        s.slowPercent = 0.0f;
        s.slowDuration = 0.0f;
        s.maxHp = 600;
        s.defenseAura = 0.25f;
        s.defenseRangeCells = 1.6f;
        s.shieldPerWave = 50;
        s.shieldInterval = 4.0f;
        s.color = 0xFFE98A4C;
    }

    // ---- 题 · 题库塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Question)];
        s.kind = TowerKind::Question;
        s.glyph = L"题";
        s.name = L"题库塔";
        s.role = L"全图 · 百分比";
        s.shortHint = L"30 秒一发，全图最近目标，10% 最大生命";
        s.description = L"全图索敌，自动打最近的敌人；每 30 秒造成目标最大生命 10% 的伤害，并以 50% 比例溅射。";
        s.cost = 110;
        s.damage = 0.0f;
        s.interval = 30.0f;
        s.rangeCells = 99.0f;
        s.splashCells = 1.0f;
        s.maxHp = 135;
        s.percentMaxHp = 0.10f;
        s.splashDamageRatio = 0.50f;
        s.globalRange = true;
        s.color = 0xFFF06A5A;
    }

    // ---- 算法 · 数 + 码 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Algorithm)];
        s.kind = TowerKind::Algorithm;
        s.glyph = L"算法";
        s.name = L"算法塔";
        s.role = L"超远 · 穿透";
        s.shortHint = L"基础穿透 1 个目标，升级增加穿透数量与伤害";
        s.description = L"超远光束，基础只命中 1 个目标；升级后增加穿透目标，并提高前一目标的穿透伤害。";
        s.damage = 62.0f;
        s.interval = 0.78f;
        s.rangeCells = 3.8f;
        s.maxHp = 200;
        s.chain = true;
        s.penetrationTargets = 1;
        s.penetrationRatios[0] = 1.0f;
        s.upgradeCosts[0] = 60;
        s.upgradeCosts[1] = 120;
        s.upgradeCosts[2] = 240;
        s.color = 0xFFF6C76B;
        s.bonus.vsForgetful = 1.20f;
        s.bonus.vsBoss = 1.25f;
    }

    // ---- 翻译 · 英 + 英 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Translation)];
        s.kind = TowerKind::Translation;
        s.glyph = L"翻译";
        s.name = L"翻译塔";
        s.role = L"眩晕 · 后减速";
        s.shortHint = L"范围减速 52% + 眩晕 0.30 秒；升级新增眩晕后减速";
        s.description = L"功能塔，不造成伤害，命中后放出范围光波，减速 52% 并眩晕 0.30 秒。升级不延长眩晕；Lv.2/3/4 在眩晕结束后追加 8%/16%/24% 的独立减速，可与英语塔减速叠加。";
        s.damage = 0.0f;
        s.interval = 0.80f;
        s.rangeCells = 3.0f;
        s.slowPercent = 0.52f;
        s.slowDuration = 2.5f;
        s.stunDuration = 0.30f;
        s.slowWaveCells = 2.0f;
        s.stunWaveCells = 2.0f;
        s.maxHp = 240;
        s.upgradeCosts[0] = 60;
        s.upgradeCosts[1] = 120;
        s.upgradeCosts[2] = 240;
        s.color = 0xFFF58FB6;
    }

    // ---- 真题 · 题 + 题 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::RealQuestion)];
        s.kind = TowerKind::RealQuestion;
        s.glyph = L"真题";
        s.name = L"真题塔";
        s.role = L"全图 · 大题";
        s.shortHint = L"30 秒一发，14% 最大生命，升级提速";
        s.description = L"全图索敌，30 秒造成目标最大生命 14% 的伤害，并以 45% 比例溅射；每升一级 +2% 伤害且攻速变快（满级 12 秒一发），费用 100/200/400。";
        s.damage = 0.0f;
        s.interval = 30.0f;
        s.rangeCells = 99.0f;
        s.splashCells = 1.7f;
        s.maxHp = 260;
        s.percentMaxHp = 0.14f;
        s.splashDamageRatio = 0.45f;
        s.globalRange = true;
        s.upgradeCosts[0] = 100;
        s.upgradeCosts[1] = 200;
        s.upgradeCosts[2] = 400;
        s.color = 0xFFF77D6D;
    }

    // ---- 综测 · 思 + 思 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Comprehensive)];
        s.kind = TowerKind::Comprehensive;
        s.glyph = L"综测";
        s.name = L"综测塔";
        s.role = L"大范围 · 增益";
        s.shortHint = L"范围更大：+30% 伤害并回血";
        s.description = L"范围内塔伤害 +30%，每秒回复 5 点耐久，并且每 6 秒产出 1 点灵感；每升一级光环 +4%，额外按目标最大生命 2.8% 回血。";
        s.damage = 0.0f;
        s.rangeCells = 4.5f;
        s.maxHp = 300;
        s.aura = true;
        s.auraBonus = 0.30f;
        s.healPerSecond = 5.0f;
        s.healMaxHpRatioPerLevel = 0.028f;
        s.generatesPoints = true;
        s.pointsPerSecond = 1.0f / 6.0f;
        s.upgradeCosts[0] = 70;
        s.upgradeCosts[1] = 140;
        s.upgradeCosts[2] = 280;
        s.color = 0xFF86DE9C;
    }

    // ---- 体测 · 体 + 体 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Fitness)];
        s.kind = TowerKind::Fitness;
        s.glyph = L"体测";
        s.name = L"体测塔";
        s.role = L"超肉 · 减伤光环";
        s.shortHint = L"1350 血，减伤 38% + 套护盾";
        s.description = L"1350 血量，不攻击，给周围 2.4 格内的塔 38% 减伤，并每 4 秒套一层 80 点护盾；每升一级减伤 +4%。";
        s.damage = 0.0f;
        s.interval = 1.55f;
        s.rangeCells = 1.9f;
        s.slowPercent = 0.0f;
        s.slowDuration = 0.0f;
        s.maxHp = 1350;
        s.defenseAura = 0.38f;
        s.defenseRangeCells = 2.4f;
        s.shieldPerWave = 80;
        s.shieldInterval = 4.0f;
        s.upgradeCosts[0] = 60;
        s.upgradeCosts[1] = 120;
        s.upgradeCosts[2] = 240;
        s.color = 0xFFF69D63;
    }

    // ---- 程序 · 码 + 码 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Program)];
        s.kind = TowerKind::Program;
        s.glyph = L"程序";
        s.name = L"程序塔";
        s.role = L"极速 · 三连发";
        s.shortHint = L"0.22 秒一轮，基础三连发；升级 +1 发、每发 +2 伤害";
        s.description = L"0.22 秒一轮的高速弹幕，基础一次三连发；每次升级额外 +1 发，并让每发基础伤害 +2。连续攻击同一目标时，每层 +5 伤害，最多叠 5 层，换目标重置。";
        s.damage = 8.0f;
        s.interval = 0.22f;
        s.rangeCells = 2.7f;
        s.programShots = 3;
        s.maxHp = 210;
        s.upgradeCosts[0] = 80;
        s.upgradeCosts[1] = 160;
        s.upgradeCosts[2] = 320;
        s.color = 0xFF55E0D2;
        s.bonus.vsForgetful = 1.20f;
    }

    return table;
}

const std::array<TowerStats, kKindCount>& catalog() {
    static const std::array<TowerStats, kKindCount> table = buildCatalog();
    return table;
}

} // namespace

TowerStats upgradedTowerStats(TowerKind kind, int upgradeCount) {
    upgradeCount = std::clamp(upgradeCount, 0, 3);
    TowerStats s = towerStats(kind);
    if (upgradeCount <= 0 || !isMergedTower(kind)) {
        return s;
    }

    // 所有合成塔共有的成长：每级 +10% 最大耐久，避免升级后反而更脆。（近似函数）
    s.maxHp = static_cast<int>(std::lround(s.maxHp * (1.0f + 0.10f * upgradeCount)));

    switch (kind) {
    case TowerKind::Algorithm:
        // 基础 1 个目标；+1/+2/+3 次升级 -> 2/3/4 个目标。
        s.penetrationTargets = 1 + upgradeCount;
        if (upgradeCount == 1) {
            s.damage *= 1.10f;
            s.penetrationRatios[0] = 1.0f;
            s.penetrationRatios[1] = 0.70f;
        } else if (upgradeCount == 2) {
            s.damage *= 1.20f;
            s.penetrationRatios[0] = 1.0f;
            s.penetrationRatios[1] = 0.70f;
            s.penetrationRatios[2] = 0.50f;
        } else {
            s.damage *= 1.35f;
            s.penetrationRatios[0] = 1.0f;
            s.penetrationRatios[1] = 0.75f;
            s.penetrationRatios[2] = 0.58f;
            s.penetrationRatios[3] = 0.45f;
        }
        s.rangeCells += 0.10f * upgradeCount;
        break;

    case TowerKind::Program:
        // 基础三连发；每级 +1 发，每发基础伤害 +2。
        s.programShots = 3 + upgradeCount;
        s.damage += 2.0f * upgradeCount;
        s.rangeCells += 0.10f * upgradeCount;
        break;

    case TowerKind::Translation:
        // 眩晕时长保持 0.30 秒不变；升级新增“眩晕结束后”的独立减速，
        // 不影响原有 52% 减速，也不与英语塔共用同一个减速槽位。
        s.slowPercent = std::min(0.82f, s.slowPercent + 0.08f * upgradeCount);
        s.slowDuration += 1.0f * upgradeCount;
        s.postStunSlowPercent = 0.08f * upgradeCount;
        s.postStunSlowDuration = 1.0f + 1.0f * upgradeCount;
        s.rangeCells += 0.10f * upgradeCount;
        break;

    case TowerKind::Fitness:
        // 每级：减伤 +4%，护盾 +8。
        s.defenseAura = std::min(0.62f, s.defenseAura + 0.04f * upgradeCount);
        s.shieldPerWave += 8 * upgradeCount;
        s.defenseRangeCells += 0.05f * upgradeCount;
        break;

    case TowerKind::Comprehensive:
        // 每级：光环 +4%，回血 +1.5/秒，另按目标最大生命 2.8%/级回血。
        s.auraBonus += 0.04f * upgradeCount;
        s.healPerSecond += 1.5f * upgradeCount;
        s.rangeCells += 0.10f * upgradeCount;
        break;

    case TowerKind::RealQuestion:
        // 每级：14% -> 16/18/20% 目标最大生命；溅射范围略增；
        // 攻速从 30 秒 -> 满级 12 秒（每级 -6 秒）。
        s.percentMaxHp = 0.14f + 0.02f * upgradeCount;
        s.splashCells += 0.10f * upgradeCount;
        s.interval = 30.0f - 6.0f * upgradeCount;
        break;

    default:
        break;
    }

    return s;
}

const TowerStats& towerStats(TowerKind kind) {
    const int index = indexOf(kind);
    if (index < 0 || index >= kKindCount) {
        return catalog()[0];
    }
    return catalog()[index];
}

const std::vector<TowerKind>& baseTowerKinds() {
    static const std::vector<TowerKind> kinds = {
        TowerKind::Math,     TowerKind::Code,    TowerKind::English,
        TowerKind::Ideology, TowerKind::Physique, TowerKind::Question
    };
    return kinds;
}

const std::vector<TowerKind>& allTowerKinds() {
    static const std::vector<TowerKind> kinds = {
        TowerKind::Math,          TowerKind::Code,
        TowerKind::English,       TowerKind::Ideology,
        TowerKind::Physique,      TowerKind::Question,
        TowerKind::Algorithm,     TowerKind::Translation,
        TowerKind::RealQuestion,  TowerKind::Comprehensive,
        TowerKind::Fitness,       TowerKind::Program
    };
    return kinds;
}

int towerCost(TowerKind kind) { return towerStats(kind).cost; }

std::wstring towerName(TowerKind kind) { return towerStats(kind).name; }

std::wstring towerGlyph(TowerKind kind) { return towerStats(kind).glyph; }

std::uint32_t towerColor(TowerKind kind) {
    if (!isMergedTower(kind)) return towerStats(kind).color;

    // 合成塔颜色不是另写死的一组色，而是由配方推导：
    // 两种不同基础塔 -> 取两者中间色；同种基础塔 -> 原色加深。
    for (const auto& recipe : mergeRecipes()) {
        if (recipe.result != kind) continue;
        const std::uint32_t a = towerColor(recipe.a);
        const std::uint32_t b = towerColor(recipe.b);
        // 深色主题：合体塔比基础塔更亮、更“发光”，便于一眼识别。
        if (recipe.a == recipe.b) return mixColor(a, 0xFFFFF3D0, 0.26f);
        return mixColor(mixColor(a, b, 0.5f), 0xFFFFF3D0, 0.14f);
    }
    return towerStats(kind).color;
}

float towerRangePx(TowerKind kind) {
    return towerStats(kind).rangeCells * config::kCell;
}

float towerBonus(TowerKind tower, MonsterKind monster) {
    return towerStats(tower).bonus.forMonster(monster);
}

const std::vector<MergeRecipe>& mergeRecipes() {
    static const std::vector<MergeRecipe> recipes = {
        {TowerKind::Math, TowerKind::Code, TowerKind::Algorithm,
         L"数 + 码 = 算法", L"超远连锁，后期主力"},
        {TowerKind::English, TowerKind::English, TowerKind::Translation,
         L"英 + 英 = 翻译", L"强减速 + 眩晕"},
        {TowerKind::Question, TowerKind::Question, TowerKind::RealQuestion,
         L"题 + 题 = 真题", L"大范围，克 BOSS"},
        {TowerKind::Ideology, TowerKind::Ideology, TowerKind::Comprehensive,
         L"思 + 思 = 综测", L"全图增伤 + 产灵感"},
        {TowerKind::Physique, TowerKind::Physique, TowerKind::Fitness,
         L"体 + 体 = 体测", L"1500 血超级肉盾"},
        {TowerKind::Code, TowerKind::Code, TowerKind::Program,
         L"码 + 码 = 程序", L"极速弹幕清群"}
    };
    return recipes;
}

bool findMerge(TowerKind a, TowerKind b, TowerKind& result,
               const MergeRecipe** recipe) {
    for (const auto& item : mergeRecipes()) {
        const bool direct = (item.a == a && item.b == b);
        const bool reverse = (item.a == b && item.b == a);
        if (direct || reverse) {
            result = item.result;
            if (recipe) *recipe = &item;
            return true;
        }
    }
    return false;
}

int mergedSellValue(TowerKind kind) {
    // 合体塔的价值 = 两个素材塔造价之和（合体不花钱，卖出时再按 60% 返还）。
    // 不再手写固定值：改基础塔造价后，这里会自动跟着变。
    for (const auto& recipe : mergeRecipes()) {
        if (recipe.result == kind) {
            return towerCost(recipe.a) + towerCost(recipe.b);
        }
    }
    return towerCost(kind);
}

std::wstring recipeFormula(const MergeRecipe& recipe) {
    return std::wstring(towerGlyph(recipe.a)) + L" + " +
           std::wstring(towerGlyph(recipe.b)) + L" = " +
           std::wstring(towerGlyph(recipe.result));
}

} // namespace cwd
