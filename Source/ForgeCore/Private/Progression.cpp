#include "forge/Progression.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {

double normalized(const CurveConfig& c, int level) {
    const int span = std::max(1, c.maxLevel - c.minLevel);
    const int clamped = std::clamp(level, c.minLevel, c.maxLevel);
    return static_cast<double>(clamped - c.minLevel) / span;
}

} // namespace

double profileMultiplier(BalanceProfile profile) {
    switch (profile) {
        case BalanceProfile::Development: return 5.0;
        case BalanceProfile::Testing: return 2.0;
        case BalanceProfile::Normal: return 1.0;
        case BalanceProfile::Extended: return 0.75;
    }
    return 1.0;
}

const char* profileName(BalanceProfile profile) {
    switch (profile) {
        case BalanceProfile::Development: return "x5 desarrollo";
        case BalanceProfile::Testing: return "x2 pruebas";
        case BalanceProfile::Normal: return "x1 normal";
        case BalanceProfile::Extended: return "x0,75 prolongado";
    }
    return "?";
}

double xpForLevel(const CurveConfig& c, int level) {
    return c.maxXp * std::pow(normalized(c, level), c.exponent);
}

int levelForXp(const CurveConfig& c, double xp) {
    if (xp >= c.maxXp) return c.maxLevel;
    if (xp <= 0) return c.minLevel;
    // Inversa de la curva; se corrige el redondeo comparando con los umbrales exactos.
    const double t = std::pow(xp / c.maxXp, 1.0 / c.exponent);
    int level = c.minLevel + static_cast<int>(std::floor(t * (c.maxLevel - c.minLevel)));
    while (level < c.maxLevel && xpForLevel(c, level + 1) <= xp) ++level;
    while (level > c.minLevel && xpForLevel(c, level) > xp) --level;
    return level;
}

double levelMultiplier(const CurveConfig& c, int level) {
    const double t = normalized(c, level);
    return 1.0 - (1.0 - c.multiplierMin) * std::pow(t, c.multiplierShape);
}

Progression::Progression(const ProgressionConfig& config) : config_(config) {}

int Progression::level(Skill s) const { return levelForXp(config_.curves[index(s)], xp_[index(s)]); }

double Progression::levelMultiplierFor(Skill s) const {
    return levelMultiplier(config_.curves[index(s)], level(s));
}

GrantResult Progression::grant(Skill s, double amount, XpSource source) {
    GrantResult result;
    result.levelBefore = level(s);
    const double scaled = std::max(0.0, amount) * profileMultiplier(config_.profile);
    const double cap = config_.curves[index(s)].maxXp;
    const double before = xp_[index(s)];
    xp_[index(s)] = std::min(cap, before + scaled);
    result.xpGranted = xp_[index(s)] - before;
    bySource_[index(s)][static_cast<std::size_t>(source)] += result.xpGranted;
    result.levelAfter = level(s);
    return result;
}

void Progression::setLevel(Skill s, int level) { xp_[index(s)] = xpForLevel(config_.curves[index(s)], level); }

int Progression::totalLevel() const {
    int total = 0;
    for (std::size_t i = 0; i < kDisciplineCount; ++i) total += level(static_cast<Skill>(i));
    return total;
}

double Progression::xpBySource(Skill s, XpSource source) const {
    return bySource_[index(s)][static_cast<std::size_t>(source)];
}

} // namespace forge
