// =============================================================================
//  TowerCatalog.cpp  ·  数值表与合体表
//  ---------------------------------------------------------------------------
//  想调平衡，只改这张表；TowerManager 不写死任何数值。
//  bonus 数组顺序固定为：拖延 / 瞌睡 / 失忆 / BOSS。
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
        s.bonus[0] = 1.0f;
        s.bonus[1] = 1.35f;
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
        s.bonus[2] = 1.25f;
    }

    // ---- 英 · 英语塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::English)];
        s.kind = TowerKind::English;
        s.glyph = L"英";
        s.name = L"英语塔";
        s.role = L"减速 · 控场";
        s.shortHint = L"减速 42%，给后排争取时间";
        s.description = L"伤害不高，但命中后让怪物减速 42%，持续 1.8 秒。";
        s.cost = 70;
        s.damage = 8.0f;
        s.interval = 0.85f;
        s.rangeCells = 2.2f;
        s.slowPercent = 0.42f;
        s.slowDuration = 1.8f;
        s.maxHp = 120;
        s.color = 0xFF96647A;
        s.bonus[1] = 1.15f;
    }

    // ---- 思 · 思政塔 -------------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Ideology)];
        s.kind = TowerKind::Ideology;
        s.glyph = L"思";
        s.name = L"思政塔";
        s.role = L"光环 · 增伤";
        s.shortHint = L"周围塔伤害 +18%";
        s.description = L"不攻击，为周围 2.7 格内的塔提供 18% 伤害加成。";
        s.cost = 80;
        s.damage = 0.0f;
        s.interval = 1.0f;
        s.rangeCells = 2.7f;
        s.maxHp = 160;
        s.aura = true;
        s.auraBonus = 0.18f;
        s.color = 0xFF6F7B52;
    }

    // ---- 体 · 体测塔（用户文本中的“图”） ----------------------------------
    {
        auto& s = table[indexOf(TowerKind::Physique)];
        s.kind = TowerKind::Physique;
        s.glyph = L"体";
        s.name = L"体测塔";
        s.role = L"肉盾 · 拦截";
        s.shortHint = L"620 血，替队友吃 BOSS 冲击";
        s.description = L"高血量肉盾，减速周围怪物，并吸引 BOSS 的挂科冲击。";
        s.cost = 100;
        s.damage = 10.0f;
        s.interval = 1.35f;
        s.rangeCells = 1.35f;
        s.slowPercent = 0.22f;
        s.slowDuration = 1.2f;
        s.maxHp = 620;
        s.taunt = true;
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
        s.bonus[0] = 1.25f;
        s.bonus[3] = 1.20f;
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
        s.bonus[2] = 1.20f;
        s.bonus[3] = 1.25f;
    }

    // ---- 翻译 · 英 + 英 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Translation)];
        s.kind = TowerKind::Translation;
        s.glyph = L"翻译";
        s.name = L"翻译塔";
        s.role = L"眩晕 · 强控";
        s.shortHint = L"减速 55% + 短暂眩晕";
        s.description = L"命中后减速 55%，并让目标眩晕 0.35 秒，对瞌睡怪 +20%。";
        s.damage = 22.0f;
        s.interval = 0.80f;
        s.rangeCells = 3.0f;
        s.slowPercent = 0.55f;
        s.slowDuration = 2.6f;
        s.stunDuration = 0.35f;
        s.maxHp = 260;
        s.color = 0xFF7D5870;
        s.bonus[1] = 1.20f;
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
        s.bonus[0] = 1.35f;
        s.bonus[3] = 1.55f;
    }

    // ---- 综测 · 思 + 思 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Comprehensive)];
        s.kind = TowerKind::Comprehensive;
        s.glyph = L"综测";
        s.name = L"综测塔";
        s.role = L"全图 · 增益";
        s.shortHint = L"全图伤害 +32%，持续产灵感";
        s.description = L"全图塔伤害 +32%，并且每 4.5 秒产出 2 点灵感。";
        s.damage = 0.0f;
        s.rangeCells = 0.0f;
        s.maxHp = 320;
        s.aura = true;
        s.globalAura = true;
        s.auraBonus = 0.32f;
        s.generatesPoints = true;
        s.pointsPerSecond = 2.0f / 4.5f;
        s.color = 0xFF5F7449;
    }

    // ---- 体测 · 体 + 体 ----------------------------------------------------
    {
        auto& s = table[indexOf(TowerKind::Fitness)];
        s.kind = TowerKind::Fitness;
        s.glyph = L"体测";
        s.name = L"体测塔";
        s.role = L"超肉 · 定身";
        s.shortHint = L"1500 血，大范围控场";
        s.description = L"1500 血量，大范围减速 38%，每 5 秒定身周围怪物 0.6 秒。";
        s.damage = 18.0f;
        s.interval = 1.55f;
        s.rangeCells = 1.9f;
        s.slowPercent = 0.38f;
        s.slowDuration = 1.6f;
        s.maxHp = 1500;
        s.taunt = true;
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
        s.bonus[2] = 1.20f;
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
    int index = 0;
    switch (monster) {
        case MonsterKind::Procrastinator: index = 0; break;
        case MonsterKind::Sleepy:         index = 1; break;
        case MonsterKind::Forgetful:      index = 2; break;
        case MonsterKind::Boss:           index = 3; break;
    }
    return towerStats(tower).bonus[index];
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
    switch (kind) {
        case TowerKind::Algorithm:     return 210;
        case TowerKind::Translation:   return 180;
        case TowerKind::RealQuestion:  return 230;
        case TowerKind::Comprehensive: return 200;
        case TowerKind::Fitness:       return 220;
        case TowerKind::Program:       return 160;
        default:                       return towerCost(kind);
    }
}

std::wstring recipeFormula(const MergeRecipe& recipe) {
    return std::wstring(towerGlyph(recipe.a)) + L" + " +
           std::wstring(towerGlyph(recipe.b)) + L" = " +
           std::wstring(towerGlyph(recipe.result));
}

} // namespace cwd
