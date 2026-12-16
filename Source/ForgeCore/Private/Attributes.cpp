#include "forge/Attributes.h"

#include <algorithm>

namespace forge {

double StatValue::flatSum() const {
    double sum = 0;
    for (const Contribution& c : parts) sum += c.flat;
    return sum;
}

double StatValue::percentSum() const {
    double sum = 0;
    for (const Contribution& c : parts) sum += c.percent;
    return sum;
}

double StatValue::uncapped() const { return (base + flatSum()) * (1.0 + percentSum()); }

double StatValue::value() const { return std::min(cap, uncapped()); }

StatValue maxHealth(const Progression& p, const AttributeConfig& cfg) {
    StatValue v;
    v.base = cfg.healthBase;
    v.addFlat("Vitalidad", cfg.healthPerVitality * (p.level(Skill::Vitality) - 1));
    return v;
}

StatValue maxStamina(const Progression& p, const AttributeConfig& cfg) {
    StatValue v;
    v.base = cfg.staminaBase;
    v.addFlat("Resistencia", cfg.staminaPerEndurance * (p.level(Skill::Endurance) - 1));
    return v;
}

StatValue staminaRegen(const Progression& p, const AttributeConfig& cfg) {
    StatValue v;
    v.base = cfg.staminaRegenBase;
    v.addFlat("Resistencia", cfg.staminaRegenPerEndurance * (p.level(Skill::Endurance) - 1));
    return v;
}

StatValue meleeDamage(const Progression& p, const WeaponProfile& w, const AttributeConfig& cfg) {
    // El escalado se reparte (modelo B): Ataque aporta su parte y Fuerza/Agilidad el resto.
    const double a = cfg.attackShare;
    const double wF = std::clamp(w.strengthWeight, 0.0, 1.0);
    const double wA = 1.0 - wF;
    StatValue v;
    v.base = 0;
    v.addFlat("Ataque", 2.0 * a * p.level(Skill::Attack));
    if (wF > 0) v.addFlat("Fuerza", 2.0 * (1.0 - a) * wF * p.level(Skill::Strength));
    if (wA > 0) v.addFlat("Agilidad", 2.0 * (1.0 - a) * wA * p.level(Skill::Agility));
    v.addFlat("Arma", w.damage);
    return v;
}

double mitigationK(int attackerTier, const AttributeConfig& cfg) {
    return cfg.kBase * cfg.tierMultipliers[std::clamp(attackerTier, 1, 5) - 1];
}

double mitigation(double defence, double penetration, int attackerTier, const AttributeConfig& cfg) {
    const double effective = std::max(0.0, defence - penetration);
    return effective / (effective + mitigationK(attackerTier, cfg));
}

StatValue defenceValue(const Progression& p, double equipmentDefence, const AttributeConfig& cfg) {
    StatValue v;
    v.addFlat("Defensa natural", cfg.naturalDefencePerLevel * p.level(Skill::Defence));
    v.addFlat("Equipo", equipmentDefence);
    return v;
}

HitResult resolveIncomingHit(double damage, double defence, double penetration, int attackerTier,
                             DefenceAction action, const WeaponProfile& guard, const AttributeConfig& cfg) {
    HitResult r;
    r.incoming = std::max(0.0, damage);
    r.afterArmour = r.incoming * (1.0 - mitigation(defence, penetration, attackerTier, cfg));
    r.byArmour = r.incoming - r.afterArmour;
    double blockedFraction = 0;
    switch (action) {
        case DefenceAction::Armour: blockedFraction = 0; break;
        case DefenceAction::Block: blockedFraction = std::clamp(guard.stability, 0.0, 1.0); break;
        case DefenceAction::PerfectBlock:
        case DefenceAction::Parry: blockedFraction = 1.0; break;
    }
    r.byBlock = r.afterArmour * blockedFraction;
    r.taken = r.afterArmour - r.byBlock;
    if (action == DefenceAction::Block) {
        // Más estabilidad, menos estamina por punto bloqueado.
        r.staminaCost = r.byBlock * cfg.blockStaminaPerDamage * (1.5 - std::clamp(guard.stability, 0.0, 1.0));
    } else if (action == DefenceAction::PerfectBlock) {
        r.staminaCost = r.byBlock * cfg.blockStaminaPerDamage * 0.25;
    }
    return r;
}

CritResult resolveCrit(double damage, double critChance, bool executionCrit, Random& rng, const AttributeConfig& cfg) {
    CritResult r;
    r.damage = damage;
    if (executionCrit) {
        r.critical = true;
        r.fromExecution = true;
    } else if (critChance > 0 && rng.chance(critChance)) {
        r.critical = true;
    }
    if (r.critical) r.damage = damage * cfg.critMultiplier;  // Un solo multiplicador, nunca dos
    return r;
}

WeightClass weightClass(double weight, const AttributeConfig& cfg) {
    if (weight >= cfg.heavyFrom) return WeightClass::Heavy;
    if (weight >= cfg.mediumFrom) return WeightClass::Medium;
    return WeightClass::Light;
}

} // namespace forge
