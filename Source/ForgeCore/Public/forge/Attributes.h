// Atributos del personaje (GDD 1.5): orden de operaciones con desglose,
// daño melee, mitigación, bloqueo, críticos (modelo C), vida, estamina y clase de peso.
// Todas las cifras son PROVISIONALES y configurables.
#pragma once

#include "forge/Experience.h"
#include "forge/Random.h"

#include <limits>
#include <string>
#include <vector>

namespace forge {

// ---- Orden de operaciones (1.5.4) ----
// Valor = (Base + Σ planos) * (1 + Σ porcentajes) → tope. Sin redondear por dentro.

struct Contribution {
    std::string source;  // «Vitalidad 30», «Coraza de bronce», «Poción»…
    double flat = 0;
    double percent = 0;  // 0,10 = +10 %
};

struct StatValue {
    double base = 0;
    std::vector<Contribution> parts;
    double cap = std::numeric_limits<double>::infinity();

    void addFlat(const std::string& source, double v) { parts.push_back({source, v, 0}); }
    void addPercent(const std::string& source, double p) { parts.push_back({source, 0, p}); }
    FORGECORE_API double flatSum() const;
    FORGECORE_API double percentSum() const;
    FORGECORE_API double uncapped() const;
    FORGECORE_API double value() const;
};

// ---- Configuración ----

struct AttributeConfig {
    // Vida y estamina por disciplina (1.2.2, 1.5.4).
    double healthBase = 100, healthPerVitality = 10;
    double staminaBase = 100, staminaPerEndurance = 1.5;
    double staminaRegenBase = 25, staminaRegenPerEndurance = 0.25;  // por segundo
    double staminaRegenDelay = 0.5;                                 // s tras el último gasto
    double staminaRegenWhileBlocking = 0.4;                         // fracción del ritmo normal
    double healthRegenOutOfCombat = 0.02;                           // fracción de la vida máx. por s
    double outOfCombatDelay = 5.0;                                  // s sin combate
    // Daño melee: D = 2 * (a * Ataque + (1 - a) * (Fuerza * wF + Agilidad * wA)) + D_arma (1.5.1).
    double attackShare = 0.2;
    // Defensa natural por nivel de Defensa (1.5.3).
    double naturalDefencePerLevel = 1.0;
    // K de mitigación según el tier del atacante: kBase * multiplicador del tier (catálogo de materiales).
    double kBase = 100;
    double tierMultipliers[5] = {1.0, 1.6, 2.5, 3.8, 5.5};
    // Bloqueo (1.5.3).
    double blockStaminaPerDamage = 0.5;  // estamina por punto de daño bloqueado, antes de la estabilidad
    // Críticos (1.5.2, modelo C).
    double critMultiplier = 1.5;
    // Clase de peso: umbrales de peso total del equipo de combate activo (1.5.4).
    double mediumFrom = 8, heavyFrom = 16;
};

// ---- Cálculos ----

FORGECORE_API StatValue maxHealth(const Progression& p, const AttributeConfig& cfg = {});
FORGECORE_API StatValue maxStamina(const Progression& p, const AttributeConfig& cfg = {});
FORGECORE_API StatValue staminaRegen(const Progression& p, const AttributeConfig& cfg = {});

struct WeaponProfile {
    double damage = 10;        // D_arma
    double strengthWeight = 1;  // wF; wA = 1 - wF (espada 1/0; guanteletes por ejemplo 0,5/0,5)
    double attackSpeed = 1.0;   // ataques por segundo
    double impact = 35;         // impacto para la ruptura (2.2)
    double stability = 0.6;     // fracción bloqueada con bloqueo normal (0,6–0,9)
};

FORGECORE_API StatValue meleeDamage(const Progression& p, const WeaponProfile& w, const AttributeConfig& cfg = {});

FORGECORE_API double mitigationK(int attackerTier, const AttributeConfig& cfg = {});
// Mitigación = DEF_ef / (DEF_ef + K), con DEF_ef = max(0, DEF - penetración).
FORGECORE_API double mitigation(double defence, double penetration, int attackerTier, const AttributeConfig& cfg = {});
FORGECORE_API StatValue defenceValue(const Progression& p, double equipmentDefence, const AttributeConfig& cfg = {});

struct HitResult {
    double incoming = 0;    // Daño bruto del golpe
    double afterArmour = 0;
    double taken = 0;       // Lo que llega a la vida
    double byArmour = 0;    // Neutralizado por la armadura
    double byBlock = 0;     // Neutralizado por bloqueo
    double staminaCost = 0;
};

// Golpe recibido: armadura primero y bloqueo sobre el resto, sin duplicar (1.3.2, 1.5.3).
FORGECORE_API HitResult resolveIncomingHit(double damage, double defence, double penetration, int attackerTier,
                             DefenceAction defenceAction, const WeaponProfile& guard,
                             const AttributeConfig& cfg = {});

// Crítico estadístico o garantizado por ejecución; nunca se acumulan (modelo C).
struct CritResult {
    double damage = 0;
    bool critical = false;
    bool fromExecution = false;
};
FORGECORE_API CritResult resolveCrit(double damage, double critChance, bool executionCrit, Random& rng,
                       const AttributeConfig& cfg = {});

FORGECORE_API WeightClass weightClass(double totalCombatEquipmentWeight, const AttributeConfig& cfg = {});

} // namespace forge
