#include "forge/Experience.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {

double diffMult(const Progression& p, int enemyLevel, const ExperienceConfig& cfg) {
    return difficultyMultiplier(relativeDifficulty(combatLevel(p), enemyLevel, cfg.difficulty), cfg.difficulty);
}

double tierFactor(double factor, int tier) { return std::pow(factor, std::max(0, tier - 1)); }

void add(XpAwards& out, const ExperienceConfig& cfg, Skill s, double amount, XpSource source = XpSource::Base) {
    const double scaled = amount * cfg.rateScale[index(s)];
    if (scaled > 0) out.push_back({s, scaled, source});
}

} // namespace

double combatLevel(const Progression& p) {
    const double melee = (p.level(Skill::Attack) + std::max(p.level(Skill::Strength), p.level(Skill::Agility))) / 2.0;
    const double offence = std::max({melee, static_cast<double>(p.level(Skill::Archery)),
                                     static_cast<double>(p.level(Skill::Magic))});
    return 0.75 * offence + 0.25 * p.level(Skill::Defence);
}

const char* difficultyName(Difficulty d) {
    switch (d) {
        case Difficulty::Gray: return "gris";
        case Difficulty::Green: return "verde";
        case Difficulty::White: return "blanco";
        case Difficulty::Orange: return "naranja";
        case Difficulty::Red: return "rojo";
    }
    return "?";
}

Difficulty relativeDifficulty(double playerCombatLevel, int enemyLevel, const DifficultyConfig& cfg) {
    const double diff = enemyLevel - std::floor(playerCombatLevel);
    if (diff >= cfg.redFrom) return Difficulty::Red;
    if (diff >= cfg.orangeFrom) return Difficulty::Orange;
    if (diff >= cfg.whiteFrom) return Difficulty::White;
    if (diff >= cfg.greenFrom) return Difficulty::Green;
    return Difficulty::Gray;
}

double difficultyMultiplier(Difficulty d, const DifficultyConfig& cfg) {
    switch (d) {
        case Difficulty::Gray: return cfg.gray;
        case Difficulty::Green: return cfg.green;
        case Difficulty::White: return cfg.white;
        case Difficulty::Orange: return cfg.orange;
        case Difficulty::Red: return cfg.red;
    }
    return 1.0;
}

XpAwards xpForMeleeHit(const Progression& p, const MeleeHitEvent& e, const ExperienceConfig& cfg) {
    // Modelo E: ataque y fuerza por separado según la naturaleza de la acción (1.3.1).
    // Contra enemigos grises sigue dando XP ofensiva y de afinidad (1.2.2).
    XpAwards out;
    const double dmg = std::max(0.0, e.effectiveDamage);
    add(out, cfg, Skill::Attack, dmg * cfg.attackBase * e.technicalCoef * p.levelMultiplierFor(Skill::Attack));
    add(out, cfg, Skill::Strength, dmg * cfg.strengthBase * e.powerCoef * p.levelMultiplierFor(Skill::Strength));
    add(out, cfg, e.affinity, dmg * cfg.affinityRate * p.levelMultiplierFor(e.affinity));
    return out;
}

XpAwards xpForDefence(const Progression& p, const DefenceEvent& e, const ExperienceConfig& cfg) {
    double coef = cfg.coefArmour;
    switch (e.action) {
        case DefenceAction::Armour: coef = cfg.coefArmour; break;
        case DefenceAction::Block: coef = cfg.coefBlock; break;
        case DefenceAction::PerfectBlock: coef = cfg.coefPerfectBlock; break;
        case DefenceAction::Parry: coef = cfg.coefParry; break;
    }
    XpAwards out;
    add(out, cfg, Skill::Defence,
        std::max(0.0, e.neutralizedDamage) * cfg.defenceBase * coef * diffMult(p, e.enemyLevel, cfg) *
            p.levelMultiplierFor(Skill::Defence));
    return out;
}

XpAwards xpForDamageTaken(const Progression& p, const DamageTakenEvent& e, const ExperienceConfig& cfg) {
    XpAwards out;
    const double weighted = std::max(0.0, e.damageTaken) + cfg.vitalityMitigatedShare * std::max(0.0, e.damageMitigated);
    add(out, cfg, Skill::Vitality,
        weighted * cfg.vitalityBase * diffMult(p, e.enemyLevel, cfg) * p.levelMultiplierFor(Skill::Vitality));
    return out;
}

XpAwards xpForDodge(const Progression& p, const DodgeEvent& e, const ExperienceConfig& cfg) {
    XpAwards out;
    if (!e.avoidedRealAttack) return out;
    double weight = cfg.weightLight;
    if (e.weight == WeightClass::Medium) weight = cfg.weightMedium;
    if (e.weight == WeightClass::Heavy) weight = cfg.weightHeavy;
    const double base = std::max(0.0, e.avoidedDamage) * cfg.agilityBase * weight * diffMult(p, e.enemyLevel, cfg) * p.levelMultiplierFor(Skill::Agility);
    add(out, cfg, Skill::Agility, base);
    if (e.perfect) add(out, cfg, Skill::Agility, base * cfg.agilityPerfectBonus, XpSource::Execution);
    return out;
}

XpAwards xpForStamina(const Progression& p, const StaminaEvent& e, const ExperienceConfig& cfg) {
    XpAwards out;
    const double base = std::max(0.0, e.staminaSpent) * cfg.endurancePerStamina * p.levelMultiplierFor(Skill::Endurance);
    add(out, cfg, Skill::Endurance, base);
    if (e.completedExhaustionCycle) add(out, cfg, Skill::Endurance, base * cfg.enduranceCycleBonus, XpSource::Execution);
    return out;
}

XpAwards xpForGather(const Progression& p, const GatherEvent& e, const ExperienceConfig& cfg) {
    XpAwards out;
    const double base = cfg.gatheringBasePerUnit * tierFactor(cfg.gatheringTierFactor, e.resourceTier) *
                        std::max(0, e.units) * p.levelMultiplierFor(e.skill);
    add(out, cfg, e.skill, base);
    const double precise = e.perfectExecution ? 1.0 : std::clamp(e.preciseShare, 0.0, 1.0);
    add(out, cfg, e.skill, base * cfg.gatheringPreciseBonus * precise, XpSource::Execution);
    return out;
}

XpAwards xpForCraft(const Progression& p, const CraftEvent& e, const ExperienceConfig& cfg) {
    // XP = XP_base * M_nivel * M_rareza * M_ejecucion, por unidad y sumado en lotes (1.2.4.4).
    XpAwards out;
    double base = cfg.craftEquipment;
    if (e.kind == CraftKind::Processing) base = cfg.craftProcessing;
    if (e.kind == CraftKind::Component) base = cfg.craftComponent;
    base *= tierFactor(cfg.craftTierFactor, e.recipeTier) * p.levelMultiplierFor(e.skill);
    double baseTotal = 0;
    double bonusTotal = 0;
    for (const CraftUnit& unit : e.units) {
        const double rarity = cfg.rarityMultipliers[std::clamp(unit.rarity, 0, 5)];
        double execution = cfg.executionNormal;
        if (unit.execution == Execution::Precise) execution = cfg.executionPrecise;
        if (unit.execution == Execution::Perfect) execution = cfg.executionPerfect;
        baseTotal += base * rarity;
        bonusTotal += base * rarity * (execution - 1.0);
    }
    add(out, cfg, e.skill, baseTotal);
    add(out, cfg, e.skill, bonusTotal, XpSource::Execution);
    return out;
}

int applyAwards(Progression& p, const XpAwards& awards) {
    int levelUps = 0;
    for (const XpAward& a : awards) {
        const GrantResult r = p.grant(a.skill, a.amount, a.source);
        levelUps += r.levelAfter - r.levelBefore;
    }
    return levelUps;
}

} // namespace forge

namespace forge {

ProgressionConfig defaultProgressionConfig() {
    ProgressionConfig cfg;
    // Hito 7 (20 dic 2026, PROVISIONAL): un 1,5 % lineal en la curva para que los primeros niveles no caigan de
    // golpe (en la prueba del hito 5 se subía Vitalidad 1 → 4 en un combate). Los tiempos hasta 99 no cambian.
    for (CurveConfig& curve : cfg.curves) curve.linearShare = 0.015;
    CurveConfig& endurance = cfg.curves[index(Skill::Endurance)];
    endurance.exponent = 1.6;
    endurance.multiplierMin = 1.0;
    return cfg;
}

PerSkill<double> ExperienceConfig::defaultRateScale() {
    // Calibrado con «forge_sim --calibrar» (16 dic 2026; recalibrado el 20 dic con la parte lineal de la curva) para los puntos medios de 1.4.2:
    // combate 70 h, físicas 80 h, afinidad 50 h, recolección 27,5 h y fabricación 20 h hasta 99.
    PerSkill<double> scale{};
    scale.fill(1.0);
    scale[index(Skill::Attack)] = 0.345;
    scale[index(Skill::Strength)] = 0.505;
    scale[index(Skill::Defence)] = 3.493;
    scale[index(Skill::Agility)] = 2.222;
    scale[index(Skill::Endurance)] = 2.430;
    scale[index(Skill::Vitality)] = 1.757;
    scale[index(Skill::AffinityGauntlets)] = 1.397;
    scale[index(Skill::AffinitySword)] = 1.346;
    scale[index(Skill::Woodcutting)] = 0.535;
    scale[index(Skill::Mining)] = 0.625;
    scale[index(Skill::Smithing)] = 0.793;
    scale[index(Skill::Carpentry)] = 0.806;
    return scale;
}

} // namespace forge
