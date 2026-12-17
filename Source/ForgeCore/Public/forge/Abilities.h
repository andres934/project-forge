// Habilidades por afinidad (GDD 1.6 y 1.6.1): catálogo de guanteletes y espada, desbloqueo por nivel de afinidad,
// puntos y rangos, 4 ranuras de activas por arma, enfriamientos, pasivas, ímpetu y definitiva (tecla R).
// Nombres, niveles y cifras PROVISIONALES (1.6.1) y configurables.
#pragma once

#include "forge/Combat.h"
#include "forge/Export.h"
#include "forge/Weapons.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace forge {

enum class AbilityKind { Core, Active, Passive, Ultimate };
FORGECORE_API const char* abilityKindName(AbilityKind k);

// Cómo se ejecuta una habilidad en el motor.
enum class AbilityBehavior {
    Strike,      // Golpe (o ráfaga, o área) en el sitio
    DashStrike,  // Acercamiento rápido hasta el objetivo y golpe
    Projectile,  // Ondas o proyecciones a distancia
    Stance,      // Postura breve de parry; con autoCounter contraataca sola
    Passive,     // Sin ejecución: modifica cifras
    Held         // La ejecuta otro control (Puñetazo cargado = mantener clic izquierdo)
};

// Efecto de las pasivas (1.6.1): cada rango suma `perRank`.
enum class PassiveEffect {
    None,
    ComboSpeed,          // Ritmo: golpes encadenados más rápidos (fracción de tiempo menos)
    DodgeCounterImpact,  // Puño de hierro: más impacto en el contraataque tras esquiva perfecta
    BlockStability,      // Antebrazos firmes: más estabilidad al bloquear
    MomentumGain,        // Respiración: el ímpetu se llena más rápido
    FinisherDamage,      // Remate marcial / Golpe decisivo: más daño en remates tras ruptura
    AlternateDamage,     // Versatilidad: alternar corte y estocada sube el daño
    StabilityAndParry,   // Hoja firme: estabilidad y ventana de parry (la ventana suma perRank * 0,25 s)
    ParryCounterDamage,  // Filo preciso: más daño crítico en el contraataque tras parry
    HandAndHalfDamage    // Mano libre: más daño con empuñadura de mano y media
};

struct ProjectileSpec {
    int count = 1;              // Ondas por lanzamiento (abanico)
    double spreadDegrees = 0;   // Apertura total del abanico
    double speed = 2200;        // cm/s
    double range = 1600;        // cm
    double radius = 55;         // cm del volumen de impacto
    bool pierce = true;         // Atraviesa enemigos
    int volleys = 1;            // Lanzamientos seguidos
    double volleyInterval = 0.25;
};

struct StanceSpec {
    double duration = 0.8;    // s de postura
    bool autoCounter = false; // Si te golpean, contraataca sola (Postura de flujo)
};

struct AbilityDef {
    std::string id;
    std::string name;
    std::string description;
    WeaponFamily family = WeaponFamily::Gauntlets;
    AbilityKind kind = AbilityKind::Core;
    AbilityBehavior behavior = AbilityBehavior::Strike;
    int unlockLevel = 1;
    int maxRank = 10;         // Activas hasta 10, pasivas hasta 3 (1.6.1, ilustrativo)
    double cooldown = 8;      // s (no gastan estamina, 2.1)
    AttackAction action;      // Golpe que conecta (también el de cada onda)
    double dashRange = 0;     // cm (DashStrike)
    ProjectileSpec projectile;
    StanceSpec stance;
    AttackAction counterStrike;  // Golpe automático de la postura con autoCounter
    PassiveEffect passive = PassiveEffect::None;
    double passivePerRank = 0;
};

struct AbilityConfig {
    double damagePerRank = 0.08;      // +8 % de daño por rango por encima del 1
    double impactPerRank = 0.04;
    double cooldownPerRank = 0.02;    // -2 % de enfriamiento por rango (tope 30 %)
    // Ímpetu (1.6): se llena al conectar golpes, con parry y con esquiva perfecta; se vacía fuera de combate.
    double momentumMax = 100;
    double momentumPerHit = 3;
    double momentumPerParry = 15;
    double momentumPerPerfectDodge = 12;
    double momentumPerPerfectBlock = 8;
    double momentumDecayDelay = 6;    // s sin combate
    double momentumDecayPerSecond = 4;
    int slots = 4;                    // Activas equipadas por arma (gatillo + 4 botones)
};

// Catálogo completo de 1.6.1: 14 habilidades por familia.
FORGECORE_API const std::vector<AbilityDef>& abilityCatalog();
FORGECORE_API const AbilityDef* findAbility(const std::string& id);
FORGECORE_API std::vector<const AbilityDef*> abilitiesOf(WeaponFamily family);
FORGECORE_API const AbilityDef* ultimateOf(WeaponFamily family);
// Se puede poner en una ranura (núcleo y activas que se ejecutan con un botón).
FORGECORE_API bool isSlottable(const AbilityDef& def);

// Acción con el rango aplicado (daño e impacto).
FORGECORE_API AttackAction rankedAction(const AttackAction& action, int rank, const AbilityConfig& cfg = {});
FORGECORE_API double rankedCooldown(const AbilityDef& def, int rank, const AbilityConfig& cfg = {});

// Modificadores que suman las pasivas desbloqueadas del arma activa.
struct PassiveModifiers {
    double comboSpeed = 0;          // Fracción de tiempo que se quita a los golpes encadenados
    double dodgeCounterImpact = 1;  // Multiplicador
    double blockStability = 0;      // Se suma a la estabilidad del arma
    double momentumGain = 1;        // Multiplicador
    double finisherBonus = 0;       // Se suma al multiplicador del remate
    double alternateDamage = 0;     // Fracción extra al alternar corte y estocada
    double parryWindow = 0;         // s extra
    double parryCounterDamage = 0;  // Fracción extra en el contraataque tras parry
    double handAndHalfDamage = 0;   // Fracción extra con mano y media
};

// Libro de habilidades del personaje: rangos comprados, puntos gastados y ranuras por arma.
// Las núcleo y las activas o pasivas llegan a rango 1 solas al alcanzar su nivel; los puntos suben rangos.
class FORGECORE_API AbilityBook {
public:
    explicit AbilityBook(AbilityConfig config = {});

    const AbilityConfig& config() const { return config_; }

    static bool unlocked(const AbilityDef& def, int affinityLevel) { return affinityLevel >= def.unlockLevel; }
    // 0 si no está desbloqueada.
    int rank(const AbilityDef& def, int affinityLevel) const;

    // Un punto por nivel de afinidad a partir del 2 (98 en el 99).
    int pointsTotal(int affinityLevel) const { return affinityLevel > 1 ? affinityLevel - 1 : 0; }
    int pointsSpent(WeaponFamily family) const;
    int pointsAvailable(WeaponFamily family, int affinityLevel) const;
    // Sube un rango si hay punto libre y no está al máximo.
    bool raiseRank(const AbilityDef& def, int affinityLevel);
    // Reasignación gratis: devuelve todos los puntos de la familia (solo fuera de combate, lo comprueba el motor).
    void resetPoints(WeaponFamily family);

    // Ranuras 0..slots-1. equip() quita la habilidad de otra ranura si ya estaba puesta.
    bool equip(WeaponFamily family, int slot, const AbilityDef& def, int affinityLevel);
    void unequip(WeaponFamily family, int slot);
    const AbilityDef* slot(WeaponFamily family, int slot) const;
    // Rellena las ranuras vacías con lo desbloqueado, en el orden del catálogo (al subir de nivel).
    // Devuelve cuántas habilidades nuevas ha equipado.
    int autoEquip(WeaponFamily family, int affinityLevel);

    PassiveModifiers passives(WeaponFamily family, int affinityLevel) const;

private:
    AbilityConfig config_;
    std::map<std::string, int> bought_;  // Rangos comprados por encima del 1
    std::array<std::array<std::string, 8>, 2> slots_{};
};

// Enfriamientos por habilidad.
class FORGECORE_API Cooldowns {
public:
    void start(const std::string& id, double seconds);
    void tick(double dt);
    double remaining(const std::string& id) const;
    bool ready(const std::string& id) const { return remaining(id) <= 0; }
    void clear() { left_.clear(); }

private:
    std::map<std::string, double> left_;
};

// Medidor de ímpetu para la definitiva (1.6).
class FORGECORE_API Momentum {
public:
    explicit Momentum(AbilityConfig config = {}) : config_(config) {}
    void add(double amount);  // Ya con el multiplicador de Respiración
    // sinceCombat: s desde el último golpe dado o recibido.
    void tick(double dt, double sinceCombat);
    bool full() const { return value_ >= config_.momentumMax; }
    bool consume();
    void set(double v);
    double value() const { return value_; }
    double fraction() const { return value_ / config_.momentumMax; }

private:
    AbilityConfig config_;
    double value_ = 0;
};

} // namespace forge
