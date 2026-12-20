#include "forge/Simulation.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {

XpAwards scaled(XpAwards awards, double factor) {
    for (XpAward& a : awards) a.amount *= factor;
    return awards;
}

void append(XpAwards& into, const XpAwards& more) { into.insert(into.end(), more.begin(), more.end()); }

class Tracker {
public:
    Tracker(std::string name, std::vector<Skill> skills) {
        report_.archetype = std::move(name);
        for (Skill s : skills) report_.skills.push_back(SkillTimeline{s});
    }

    // Devuelve true cuando todas las disciplinas seguidas llegan a 99.
    bool record(const Progression& p, double seconds) {
        bool allDone = true;
        for (SkillTimeline& t : report_.skills) {
            const int level = p.level(t.skill);
            for (int m = 0; m < kMilestoneCount; ++m) {
                if (t.hoursTo[m] < 0 && level >= kMilestones[m]) t.hoursTo[m] = seconds / 3600.0;
            }
            if (t.hoursTo[kMilestone99] < 0) allDone = false;
        }
        report_.hours = seconds / 3600.0;
        return allDone;
    }

    SimulationReport take() { return std::move(report_); }

private:
    SimulationReport report_;
};

double tierMult(const AttributeConfig& cfg, int tier) { return cfg.tierMultipliers[std::clamp(tier, 1, 5) - 1]; }

} // namespace

double SimulationReport::hoursFor(Skill s, int milestone) const {
    for (const SkillTimeline& t : skills) {
        if (t.skill == s) return t.hoursTo[milestone];
    }
    return -1;
}

int tierForLevel(int level) { return std::clamp(1 + level / 20, 1, 5); }

SimulationReport simulateCombat(const CombatArchetype& a, const SimulationConfig& cfg, Progression* out) {
    Progression p(cfg.progression);
    const ExperienceConfig& xp = cfg.experience;
    const AttributeConfig& attr = cfg.attributes;
    const WorldModel& w = cfg.world;
    Tracker tracker(a.name, {Skill::Attack, Skill::Strength, Skill::Defence, Skill::Agility, Skill::Endurance,
                             Skill::Vitality, a.affinity});

    double seconds = 0;
    while (seconds < cfg.maxHours * 3600.0) {
        const int enemyLevel = std::max(1, static_cast<int>(std::floor(combatLevel(p))));
        const int enemyTier = tierForLevel(enemyLevel);
        const double enemyHealth = w.enemyHealthBase + w.enemyHealthPerLevel * enemyLevel;
        const double enemyHit = w.enemyDamageBase + w.enemyDamagePerLevel * enemyLevel;

        WeaponProfile weapon = a.weapon;
        weapon.damage = w.weaponDamageT1 * tierMult(attr, tierForLevel(p.level(Skill::Attack)));
        const double perHit = meleeDamage(p, weapon, attr).value();
        const double fightSeconds = enemyHealth / (perHit * weapon.attackSpeed * a.uptime);

        const int armourTier = tierForLevel(p.level(Skill::Defence));
        const double defence = defenceValue(p, w.armourDefenceT1 * tierMult(attr, armourTier), attr).value();
        const WeightClass weight = weightClass(a.armourWeightBase * std::pow(1.15, armourTier - 1), attr);

        XpAwards awards = xpForMeleeHit(p, {a.affinity, enemyHealth, a.technicalCoef, a.powerCoef}, xp);

        const double attacks = w.enemyAttacksPerSecond * fightSeconds;
        const DefenceMix& mix = a.defence;
        double stamina = w.sprintStaminaPerSecond * w.secondsBetweenFights;

        // Esquivas: solo cuentan las que evitan un ataque real.
        const double dodges = attacks * mix.dodge;
        stamina += dodges * w.dodgeStaminaCost;
        append(awards, scaled(xpForDodge(p, {true, enemyHit, false, weight, enemyLevel}, xp), dodges * (1 - mix.perfectDodgeShare)));
        append(awards, scaled(xpForDodge(p, {true, enemyHit, true, weight, enemyLevel}, xp), dodges * mix.perfectDodgeShare));

        // Golpes recibidos de lleno, bloqueados, bloqueos perfectos y parries.
        struct Case {
            DefenceAction action;
            double share;
        };
        const Case cases[] = {{DefenceAction::Armour, mix.taken},
                              {DefenceAction::Block, mix.block},
                              {DefenceAction::PerfectBlock, mix.perfectBlock},
                              {DefenceAction::Parry, mix.parry}};
        for (const Case& c : cases) {
            const double count = attacks * c.share;
            if (count <= 0) continue;
            const HitResult hit = resolveIncomingHit(enemyHit, defence, 0, enemyTier, c.action, weapon, attr);
            stamina += hit.staminaCost * count;
            append(awards, scaled(xpForDefence(p, {DefenceAction::Armour, hit.byArmour, enemyLevel}, xp), count));
            if (hit.byBlock > 0) append(awards, scaled(xpForDefence(p, {c.action, hit.byBlock, enemyLevel}, xp), count));
            if (hit.taken > 0) {
                append(awards, scaled(xpForDamageTaken(p, {hit.taken, hit.byArmour + hit.byBlock, enemyLevel}, xp), count));
            }
        }
        append(awards, xpForStamina(p, {stamina, false}, xp));

        applyAwards(p, awards);
        seconds += fightSeconds + w.secondsBetweenFights;
        if (tracker.record(p, seconds)) break;
    }
    if (out) *out = p;
    return tracker.take();
}

Progression progressionAfterCombat(const CombatArchetype& a, double hours, SimulationConfig cfg) {
    cfg.maxHours = std::max(0.0, hours);
    Progression p(cfg.progression);
    if (hours > 0) simulateCombat(a, cfg, &p);
    return p;
}

bool combatArchetypeByName(const std::string& name, CombatArchetype& out) {
    if (name == "equilibrado") out = balancedGauntlets();
    else if (name == "esquiva") out = dodgerGauntlets();
    else if (name == "tanque") out = tankSword();
    else return false;
    return true;
}

SimulationReport simulateGathering(const GatheringArchetype& a, const SimulationConfig& cfg) {
    Progression p(cfg.progression);
    Tracker tracker(a.name, {a.skill});
    constexpr int kBatch = 10;
    double seconds = 0;
    while (seconds < cfg.maxHours * 3600.0) {
        const int tier = std::min(a.maxResourceTier, tierForLevel(p.level(a.skill)));
        const double perUnit = a.secondsPerUnit / (1.0 + a.toolSpeedPerTier * (tier - 1)) * (1.0 + a.overhead);
        XpAwards awards = scaled(xpForGather(p, {a.skill, tier, 1, false}, cfg.experience), kBatch * (1 - a.perfectShare));
        append(awards, scaled(xpForGather(p, {a.skill, tier, 1, true}, cfg.experience), kBatch * a.perfectShare));
        applyAwards(p, awards);
        seconds += perUnit * kBatch;
        if (tracker.record(p, seconds)) break;
    }
    return tracker.take();
}

SimulationReport simulateCrafting(const CraftingArchetype& a, const SimulationConfig& cfg) {
    Progression p(cfg.progression);
    Tracker tracker(a.name, {a.skill});
    const double normalShare = std::max(0.0, 1.0 - a.preciseShare - a.perfectShare);
    double seconds = 0;
    while (seconds < cfg.maxHours * 3600.0) {
        const int tier = std::min(a.maxRecipeTier, tierForLevel(p.level(a.skill)));
        CraftEvent processing{a.skill, CraftKind::Processing, tier, {}};
        processing.units.assign(static_cast<std::size_t>(a.processingPerItem), CraftUnit{0, Execution::Normal});
        XpAwards awards = xpForCraft(p, processing, cfg.experience);

        const struct {
            Execution execution;
            double share;
        } mixes[] = {{Execution::Normal, normalShare}, {Execution::Precise, a.preciseShare}, {Execution::Perfect, a.perfectShare}};
        for (const auto& m : mixes) {
            CraftEvent component{a.skill, CraftKind::Component, tier, {CraftUnit{1, m.execution}}};
            CraftEvent equipment{a.skill, CraftKind::Equipment, tier, {CraftUnit{1, m.execution}}};
            append(awards, scaled(xpForCraft(p, component, cfg.experience), m.share * a.componentShare));
            append(awards, scaled(xpForCraft(p, equipment, cfg.experience), m.share * (1 - a.componentShare)));
        }
        applyAwards(p, awards);
        seconds += (a.processingPerItem * a.secondsPerProcessing + a.secondsPerItem) * (1.0 + a.overhead);
        if (tracker.record(p, seconds)) break;
    }
    return tracker.take();
}

CombatArchetype balancedGauntlets() {
    CombatArchetype a;
    a.name = "Equilibrado con guanteletes";
    a.affinity = Skill::AffinityGauntlets;
    a.weapon = {10, 0.5, 2.5, 35, 0.6};
    a.technicalCoef = 0.95;  // Mezcla de combos, puñetazos rápidos y algún cargado
    a.powerCoef = 0.65;
    a.defence = {0.35, 0.2, 0.2, 0.05, 0.05, 0.35};
    a.armourWeightBase = 9;
    return a;
}

CombatArchetype dodgerGauntlets() {
    CombatArchetype a = balancedGauntlets();
    a.name = "Esquiva con guanteletes";
    a.weapon.strengthWeight = 0.3;
    a.technicalCoef = 1.1;
    a.powerCoef = 0.5;
    a.defence = {0.6, 0.35, 0.05, 0.05, 0.1, 0.2};
    a.armourWeightBase = 4;
    return a;
}

CombatArchetype tankSword() {
    CombatArchetype a;
    a.name = "Tanque con espada";
    a.affinity = Skill::AffinitySword;
    a.weapon = {10, 1.0, 2.0, 50, 0.8};
    a.technicalCoef = 0.8;
    a.powerCoef = 0.95;
    a.defence = {0.1, 0.1, 0.4, 0.1, 0.05, 0.35};
    a.armourWeightBase = 14;
    return a;
}

GatheringArchetype woodcutter() {
    GatheringArchetype a;
    a.name = "Tala";
    a.skill = Skill::Woodcutting;
    return a;
}

GatheringArchetype miner() {
    GatheringArchetype a;
    a.name = "Mineria";
    a.skill = Skill::Mining;
    a.secondsPerUnit = 7.0;
    return a;
}

CraftingArchetype blacksmith() {
    CraftingArchetype a;
    a.name = "Herreria";
    a.skill = Skill::Smithing;
    return a;
}

CraftingArchetype carpenter() {
    CraftingArchetype a;
    a.name = "Carpinteria";
    a.skill = Skill::Carpentry;
    a.processingPerItem = 3.0;
    a.secondsPerProcessing = 2.5;
    a.componentShare = 0.7;  // Sobre todo empuñaduras
    return a;
}

} // namespace forge
