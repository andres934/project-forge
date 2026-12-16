// Simulador de ritmo de progresión (GDD 1.4.2, 1.4.3 y 14.8).
// Modelo de valores esperados, sin animaciones ni IA: sirve para comparar perfiles de juego
// y calibrar las tasas de XP contra los objetivos de horas, no para predecir al minuto.
#pragma once

#include "forge/Attributes.h"

#include <string>
#include <vector>

namespace forge {

// Respuesta del jugador a los ataques enemigos: fracciones que suman 1.
struct DefenceMix {
    double dodge = 0.3;
    double perfectDodgeShare = 0.2;  // De las esquivas, cuántas son perfectas
    double block = 0.2;
    double perfectBlock = 0.05;
    double parry = 0.05;
    double taken = 0.4;
};

struct CombatArchetype {
    std::string name;
    Skill affinity = Skill::AffinityGauntlets;
    WeaponProfile weapon;
    double technicalCoef = 1.0;  // Media de la mezcla de acciones (tabla de 1.3.1)
    double powerCoef = 0.7;
    DefenceMix defence;
    double armourWeightBase = 10;  // Peso del equipo T1; sube un 15 % por tier
    double uptime = 0.6;           // Fracción del combate golpeando
};

struct GatheringArchetype {
    std::string name;
    Skill skill = Skill::Woodcutting;
    double secondsPerUnit = 6.0;        // Con herramienta T1
    double toolSpeedPerTier = 0.3;      // +30 % de velocidad por tier de herramienta
    double perfectShare = 0.3;          // Ejecuciones perfectas opcionales
    double overhead = 0.25;             // Caminar entre vetas o árboles
    int maxResourceTier = 5;
};

struct CraftingArchetype {
    std::string name;
    Skill skill = Skill::Smithing;
    double secondsPerProcessing = 3.0;  // Fundir un lingote o serrar un tablón
    double processingPerItem = 4.0;     // Lingotes o tablones por objeto
    double secondsPerItem = 8.0;        // Forjar o fabricar la pieza
    double componentShare = 0.4;        // Parte de piezas que son componentes (hojas, empuñaduras)
    double preciseShare = 0.4, perfectShare = 0.2;
    double overhead = 0.2;
    int maxRecipeTier = 5;
};

struct WorldModel {
    // Enemigos blancos del nivel del jugador. Vida y daño por nivel.
    double enemyHealthBase = 80, enemyHealthPerLevel = 22;
    double enemyDamageBase = 8, enemyDamagePerLevel = 2.2;
    double enemyAttacksPerSecond = 0.5;
    double secondsBetweenFights = 15;  // Buscar, acercarse, recoger botín
    double weaponDamageT1 = 10;
    double armourDefenceT1 = 30;
    double dodgeStaminaCost = 20;
    double sprintStaminaPerSecond = 4;  // Mientras se va de una pelea a otra
};

struct SimulationConfig {
    ProgressionConfig progression = defaultProgressionConfig();
    ExperienceConfig experience;
    AttributeConfig attributes;
    WorldModel world;
    double maxHours = 300;
};

// Horas de práctica efectiva hasta cada hito de nivel; < 0 si no se alcanza.
struct SkillTimeline {
    Skill skill;
    double hoursTo[5] = {-1, -1, -1, -1, -1};  // niveles 20, 40, 60, 80, 99
};

struct SimulationReport {
    std::string archetype;
    std::vector<SkillTimeline> skills;
    double hours = 0;
    FORGECORE_API double hoursFor(Skill s, int milestone = 4) const;
};

constexpr int kMilestones[5] = {20, 40, 60, 80, 99};

FORGECORE_API int tierForLevel(int level);  // 1–19 → T1, 20–39 → T2…

FORGECORE_API SimulationReport simulateCombat(const CombatArchetype& a, const SimulationConfig& cfg = {});
FORGECORE_API SimulationReport simulateGathering(const GatheringArchetype& a, const SimulationConfig& cfg = {});
FORGECORE_API SimulationReport simulateCrafting(const CraftingArchetype& a, const SimulationConfig& cfg = {});

// Perfiles de referencia de MVP1.
FORGECORE_API CombatArchetype balancedGauntlets();
FORGECORE_API CombatArchetype dodgerGauntlets();
FORGECORE_API CombatArchetype tankSword();
FORGECORE_API GatheringArchetype woodcutter();
FORGECORE_API GatheringArchetype miner();
FORGECORE_API CraftingArchetype blacksmith();
FORGECORE_API CraftingArchetype carpenter();

} // namespace forge
