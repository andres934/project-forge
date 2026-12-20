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
    const double t = normalized(c, level);
    const double s = std::clamp(c.linearShare, 0.0, 1.0);
    return c.maxXp * (s * t + (1.0 - s) * std::pow(t, c.exponent));
}

int levelForXp(const CurveConfig& c, double xp) {
    if (xp >= c.maxXp) return c.maxLevel;
    if (xp <= 0) return c.minLevel;
    // Búsqueda binaria sobre los umbrales exactos (la curva es creciente): mayor nivel cuyo umbral no supera la XP.
    int lo = c.minLevel, hi = c.maxLevel;
    while (lo < hi) {
        const int mid = lo + (hi - lo + 1) / 2;
        if (xpForLevel(c, mid) <= xp) lo = mid;
        else hi = mid - 1;
    }
    return lo;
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

void Progression::restoreXp(Skill s, double xp,
                            const std::array<double, static_cast<std::size_t>(XpSource::Count)>& bySource) {
    xp_[index(s)] = std::clamp(xp, 0.0, config_.curves[index(s)].maxXp);
    for (double& v : bySource_[index(s)]) v = 0;
    for (std::size_t i = 0; i < bySource.size(); ++i) bySource_[index(s)][i] = std::max(0.0, bySource[i]);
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
