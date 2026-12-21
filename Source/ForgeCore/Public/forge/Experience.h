// Cálculo de XP por acción (GDD 1.2.1–1.2.4 y 1.3) y nivel de combate (1.2.2, modelo C).
// Cada función devuelve la XP que gana cada disciplina por un evento; no toca el estado.
// Progression::grant aplica después el perfil de balance. Cifras PROVISIONALES.
#pragma once

#include "forge/Progression.h"

#include <vector>

namespace forge {

// ---- Nivel de combate y dificultad relativa ----

FORGECORE_API double combatLevel(const Progression& p);  // NC = 0.75 * O + 0.25 * Defensa

enum class Difficulty { Gray, Green, White, Orange, Red };
FORGECORE_API const char* difficultyName(Difficulty d);

struct DifficultyConfig {
    // Diferencia (nivel enemigo - nivel de combate) a partir de la cual empieza cada color.
    int greenFrom = -14;
    int whiteFrom = -5;
    int orangeFrom = 6;
    int redFrom = 15;
    // Multiplicadores de XP de defensa, vitalidad y agilidad (1.3.2).
    double gray = 0.0, green = 0.5, white = 1.0, orange = 1.25, red = 1.5;
};

FORGECORE_API Difficulty relativeDifficulty(double playerCombatLevel, int enemyLevel, const DifficultyConfig& cfg = {});
FORGECORE_API double difficultyMultiplier(Difficulty d, const DifficultyConfig& cfg = {});

// ---- Configuración de las tasas base ----

enum class DefenceAction { Armour, Block, PerfectBlock, Parry };
enum class WeightClass { Light, Medium, Heavy };

struct ExperienceConfig {
    DifficultyConfig difficulty;
    // Ataque y fuerza: XP por punto de daño efectivo (1.3.1).
    double attackBase = 0.25;
    double strengthBase = 0.25;
    // Afinidad: tasa sobre el daño efectivo (1.2.1, ejemplo 10 %).
    double affinityRate = 0.10;
    // Defensa: XP por punto de daño neutralizado, con coeficiente por acción (1.3.2).
    double defenceBase = 0.25;
    double coefArmour = 0.5, coefBlock = 1.0, coefPerfectBlock = 1.5, coefParry = 2.0;
    // Vitalidad: daño soportado más una parte del mitigado (1.2.2).
    double vitalityBase = 0.35;
    double vitalityMitigatedShare = 0.25;
    // Agilidad: XP por punto de daño evitado con una esquiva válida ante un ataque real (1.2.2).
    // Se usa el daño evitado, como en Defensa, para que la XP crezca con el nivel del enemigo.
    double agilityBase = 0.3;
    double agilityPerfectBonus = 0.5;  // +50 % si es perfecta
    double weightLight = 1.0, weightMedium = 0.85, weightHeavy = 0.6;
    // Resistencia: XP por punto de estamina gastada y bonus por ciclo completo (1.2.2).
    double endurancePerStamina = 0.30;
    double enduranceCycleBonus = 0.10;
    // Recolección: XP base por unidad del tier 1 y factor por tier (1.2.3).
    double gatheringBasePerUnit = 30.0;
    double gatheringTierFactor = 1.6;
    double gatheringPreciseBonus = 0.25;  // +25 % si todos los golpes son precisos
    // Fabricación: XP base por operación (1.2.4.4).
    double craftProcessing = 12.0, craftComponent = 45.0, craftEquipment = 110.0;
    double craftTierFactor = 1.6;
    double rarityMultipliers[6] = {1.0, 1.1, 1.25, 1.5, 2.0, 5.0};  // común … único
    double executionNormal = 1.0, executionPrecise = 1.25, executionPerfect = 1.5;
    // Ajuste fino por disciplina, calibrado con el simulador para cumplir los tiempos de 1.4.2.
    PerSkill<double> rateScale = defaultRateScale();
    FORGECORE_API static PerSkill<double> defaultRateScale();
};

struct XpAward {
    Skill skill;
    double amount;
    XpSource source = XpSource::Base;
};
using XpAwards = std::vector<XpAward>;

// ---- Eventos ----

struct MeleeHitEvent {
    Skill affinity = Skill::AffinityGauntlets;
    double effectiveDamage = 0;  // Daño real a HP, sin el sobrante por encima de la vida restante
    double technicalCoef = 1.0;  // C_tecnico de la acción (tabla de 1.3.1)
    double powerCoef = 0.5;      // C_potencia de la acción
};

struct DefenceEvent {
    DefenceAction action = DefenceAction::Armour;
    double neutralizedDamage = 0;  // Daño que la acción evitó
    int enemyLevel = 1;
};

struct DamageTakenEvent {
    double damageTaken = 0;
    double damageMitigated = 0;
    int enemyLevel = 1;
};

struct DodgeEvent {
    bool avoidedRealAttack = true;  // Esquivar al aire no da XP
    double avoidedDamage = 0;       // Daño que habría hecho el golpe esquivado
    bool perfect = false;
    WeightClass weight = WeightClass::Light;
    int enemyLevel = 1;
};

struct StaminaEvent {
    double staminaSpent = 0;
    bool completedExhaustionCycle = false;  // Agotarse y recuperar entera la estamina
};

struct GatherEvent {
    Skill skill = Skill::Woodcutting;
    int resourceTier = 1;
    int units = 1;
    bool perfectExecution = false;  // Precisión opcional, nunca penaliza
    double preciseShare = 0;        // Parte de los golpes con precisión (0–1); perfectExecution equivale a 1
};

enum class CraftKind { Processing, Component, Equipment };
enum class Execution { Normal, Precise, Perfect };

struct CraftUnit {
    int rarity = 1;  // 0 común … 5 único (lo fabricado sale como mínimo poco común)
    Execution execution = Execution::Normal;
};

struct CraftEvent {
    Skill skill = Skill::Smithing;
    CraftKind kind = CraftKind::Equipment;
    int recipeTier = 1;
    std::vector<CraftUnit> units;  // Lotes: cada unidad con su propia tirada
};

// ---- Cálculo ----

FORGECORE_API XpAwards xpForMeleeHit(const Progression& p, const MeleeHitEvent& e, const ExperienceConfig& cfg = {});
FORGECORE_API XpAwards xpForDefence(const Progression& p, const DefenceEvent& e, const ExperienceConfig& cfg = {});
FORGECORE_API XpAwards xpForDamageTaken(const Progression& p, const DamageTakenEvent& e, const ExperienceConfig& cfg = {});
FORGECORE_API XpAwards xpForDodge(const Progression& p, const DodgeEvent& e, const ExperienceConfig& cfg = {});
FORGECORE_API XpAwards xpForStamina(const Progression& p, const StaminaEvent& e, const ExperienceConfig& cfg = {});
FORGECORE_API XpAwards xpForGather(const Progression& p, const GatherEvent& e, const ExperienceConfig& cfg = {});
FORGECORE_API XpAwards xpForCraft(const Progression& p, const CraftEvent& e, const ExperienceConfig& cfg = {});

// Curvas por disciplina recomendadas (PROVISIONAL). Resistencia gana XP por estamina gastada,
// que apenas crece con el nivel, así que usa una curva más suave y sin multiplicador decreciente.
FORGECORE_API ProgressionConfig defaultProgressionConfig();

// Aplica una lista de premios y devuelve cuántas subidas de nivel hubo.
FORGECORE_API int applyAwards(Progression& p, const XpAwards& awards);

} // namespace forge
