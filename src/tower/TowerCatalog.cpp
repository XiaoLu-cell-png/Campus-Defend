// =============================================================================
//  TowerCatalog.cpp  ·  数值表与合体表
//  ---------------------------------------------------------------------------
//  想调平衡，只改这张表；TowerManager 不写死任何数值。
//  bonus 是具名字段（vsProcrastinator / vsSleepy / vsForgetful / vsBoss），
//  按怪物名赋值，避免下标错位。
// =============================================================================
#include "TowerCatalog.h"

#include "../core/Config.h"

#include <array>
#include <string>

namespace cwd {
namespace {

constexpr int kKindCount = 13;

int indexOf(TowerKind kind) {
    return static_cast<int>(kind);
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
        s.damage = 32.0f;
        s.interval = 1.05f;
        s.rangeCells = 2.5f;
        s.maxHp = 140;
        s.color = 0xFFB1842D;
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
        s.description = L"0.27 秒一发，弹道密集，对失忆怪有 25% 加成。";
        s.cost = 60;
        s.damage = 9.0f;
        s.interval = 0.27f;
        s.rangeCells = 1.9f;
        s.maxHp = 120;
        s.color = 0xFF4F7D7B;
        s.bonus.vsForgetful = 1.25f;
    }

    // ---- 英 · 英语塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::English)];
        s.kind = TowerKind::English;
        s.glyph = L"英";
        s.name = L"英语塔";
        s.role = L"减速 · 控场";
        s.shortHint = L"减速光波 42%，给后排争取时间";
        s.description = L"伤害不高，命中后放出范围减速光波，让怪物减速 42%，持续 1.8 秒。";
        s.cost = 70;
        s.damage = 8.0f;
        s.interval = 0.85f;
        s.rangeCells = 2.2f;
        s.slowPercent = 0.42f;
        s.slowDuration = 1.8f;
        s.slowWaveCells = 1.6f;
        s.maxHp = 120;
        s.color = 0xFF96647A;
        s.bonus.vsSleepy = 1.15f;
    }

    // ---- 思 · 思政塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Ideology)];
        s.kind = TowerKind::Ideology;
        s.glyph = L"思";
        s.name = L"思政塔";
        s.role = L"光环 · 增伤加血";
        s.shortHint = L"周围塔 +24% 伤害并回血";
        s.description = L"不攻击，为周围 3.0 格内的塔 +24% 伤害，并每秒回复 3 点耐久。";
        s.cost = 55;
        s.damage = 0.0f;
        s.interval = 1.0f;
        s.rangeCells = 3.0f;
        s.maxHp = 160;
        s.aura = true;
        s.auraBonus = 0.24f;
        s.healPerSecond = 3.0f;
        s.color = 0xFF6F7B52;
    }

    // ---- 体 · 体测塔（肉盾 + 减伤光环） ------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Physique)];
        s.kind = TowerKind::Physique;
        s.glyph = L"体";
        s.name = L"体测塔";
        s.role = L"肉盾 · 减伤光环";
        s.shortHint = L"620 血，减伤 25% + 套护盾";
        s.description = L"高血量肉盾，不攻击，给周围 1.6 格内的塔 25% 减伤，并每 4 秒套一层护盾。";
        s.cost = 100;
        s.damage = 0.0f;
        s.interval = 1.35f;
        s.rangeCells = 1.35f;
        s.slowPercent = 0.0f;
        s.slowDuration = 0.0f;
        s.maxHp = 620;
        s.defenseAura = 0.25f;
        s.defenseRangeCells = 1.6f;
        s.shieldPerWave = 50;
        s.shieldInterval = 4.0f;
        s.color = 0xFF8B6B4A;
    }

    // ---- 题 · 题库塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Question)];
        s.kind = TowerKind::Question;
        s.glyph = L"题";
        s.name = L"题库塔";
        s.role = L"范围 · 克 BOSS";
        s.shortHint = L"范围爆炸，克拖延与 BOSS";
        s.description = L"范围爆炸伤害，对拖延怪 +25%，对 BOSS +20%。";
        s.cost = 110;
        s.damage = 18.0f;
        s.interval = 1.25f;
        s.rangeCells = 2.5f;
        s.splashCells = 1.0f;
        s.maxHp = 140;
        s.color = 0xFFA65A44;
        s.bonus.vsProcrastinator = 1.25f;
        s.bonus.vsBoss = 1.20f;
    }

    // ---- 算法 · 数 + 码 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Algorithm)];
        s.kind = TowerKind::Algorithm;
        s.glyph = L"算法";
        s.name = L"算法塔";
        s.role = L"超远 · 连锁";
        s.shortHint = L"4.3 格超远，连锁 3 个目标";
        s.description = L"超远射程光束，最多连锁 3 个目标，对 BOSS +25%。";
        s.damage = 76.0f;
        s.interval = 0.72f;
        s.rangeCells = 4.3f;
        s.maxHp = 220;
        s.chain = true;
        s.color = 0xFF8E6A2D;
        s.bonus.vsForgetful = 1.20f;
        s.bonus.vsBoss = 1.25f;
    }

    // ---- 翻译 · 英 + 英 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Translation)];
        s.kind = TowerKind::Translation;
        s.glyph = L"翻译";
        s.name = L"翻译塔";
        s.role = L"眩晕 · 强控";
        s.shortHint = L"不攻击，范围减速 55% + 眩晕";
        s.description = L"功能塔，不造成伤害，命中后放出范围光波，减速 55% 并眩晕 0.35 秒。";
        s.damage = 0.0f;
        s.interval = 0.80f;
        s.rangeCells = 3.0f;
        s.slowPercent = 0.55f;
        s.slowDuration = 2.6f;
        s.stunDuration = 0.35f;
        s.slowWaveCells = 2.0f;
        s.stunWaveCells = 2.0f;
        s.maxHp = 260;
        s.color = 0xFF7D5870;
    }

    // ---- 真题 · 题 + 题 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::RealQuestion)];
        s.kind = TowerKind::RealQuestion;
        s.glyph = L"真题";
        s.name = L"真题塔";
        s.role = L"大范围 · 爆发";
        s.shortHint = L"大范围爆发，对 BOSS +55%";
        s.description = L"大范围爆炸，对 BOSS 造成 55% 额外伤害，是斩杀核心。";
        s.damage = 55.0f;
        s.interval = 1.55f;
        s.rangeCells = 3.3f;
        s.splashCells = 1.8f;
        s.maxHp = 280;
        s.color = 0xFF9E4D3B;
        s.bonus.vsProcrastinator = 1.35f;
        s.bonus.vsBoss = 1.55f;
    }

    // ---- 综测 · 思 + 思 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Comprehensive)];
        s.kind = TowerKind::Comprehensive;
        s.glyph = L"综测";
        s.name = L"综测塔";
        s.role = L"大范围 · 增益";
        s.shortHint = L"范围更大：+32% 伤害并回血";
        s.description = L"范围内塔伤害 +32%，每秒回复 6 点耐久，并且每 4.5 秒产出 2 点灵感。";
        s.damage = 0.0f;
        s.rangeCells = 4.5f;
        s.maxHp = 320;
        s.aura = true;
        s.auraBonus = 0.32f;
        s.healPerSecond = 6.0f;
        s.generatesPoints = true;
        s.pointsPerSecond = 1.0f / 5.0f;
        s.color = 0xFF5F7449;
    }

    // ---- 体测 · 体 + 体 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Fitness)];
        s.kind = TowerKind::Fitness;
        s.glyph = L"体测";
        s.name = L"体测塔";
        s.role = L"超肉 · 减伤光环";
        s.shortHint = L"1500 血，减伤 40% + 套护盾";
        s.description = L"1500 血量，不攻击，给周围 2.4 格内的塔 40% 减伤，并每 4 秒套一层护盾。";
        s.damage = 0.0f;
        s.interval = 1.55f;
        s.rangeCells = 1.9f;
        s.slowPercent = 0.0f;
        s.slowDuration = 0.0f;
        s.maxHp = 1500;
        s.defenseAura = 0.40f;
        s.defenseRangeCells = 2.4f;
        s.shieldPerWave = 90;
        s.shieldInterval = 4.0f;
        s.color = 0xFF765638;
    }

    // ---- 程序 · 码 + 码 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Program)];
        s.kind = TowerKind::Program;
        s.glyph = L"程序";
        s.name = L"程序塔";
        s.role = L"极速 · 弹幕";
        s.shortHint = L"0.15 秒一发，清群利器";
        s.description = L"0.15 秒一发的高速弹幕，对失忆怪 +20%。";
        s.damage = 13.0f;
        s.interval = 0.15f;
        s.rangeCells = 2.2f;
        s.maxHp = 240;
        s.color = 0xFF3E6A6A;
        s.bonus.vsForgetful = 1.20f;
    }

    return table;
}

const std::array<TowerStats, kKindCount>& catalog() {
    static const std::array<TowerStats, kKindCount> table = buildCatalog();
    return table;
}

} // namespace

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

std::uint32_t towerColor(TowerKind kind) { return towerStats(kind).color; }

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
