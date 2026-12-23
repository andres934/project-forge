// Habilidades por afinidad (GDD 1.6 y 1.6.1): catálogo de guanteletes y espada, desbloqueo por nivel de afinidad,
// puntos y rangos, 8 accesos directos (habilidades por arma y objetos de recuperación comunes a las dos), enfriamientos, pasivas, ímpetu y definitiva (tecla R).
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
    Held,        // La ejecuta otro control (Puño plantado = mantener clic izquierdo)
    Channel      // Se mantiene pulsada: postura fija con golpes que se aceleran y remate al final (Ráfaga)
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

// Habilidad de mantener (Ráfaga, 20 dic): postura fija, inamovible y con menos daño recibido; golpes alternos
// que se aceleran con cada golpe; gasta estamina de forma progresiva; remate solo si se mantiene hasta el final.
struct ChannelSpec {
    double maxDuration = 4.0;      // s de mantener como máximo (duración inicial; puede subir con los rangos)
    double durationPerRank = 0.0;  // s extra por rango por encima del 1
    double firstInterval = 0.28;   // s hasta el primer golpe y entre el primero y el segundo
    double acceleration = 0.94;    // Cada intervalo es el anterior por esto (6 % más rápido por golpe)
    double minInterval = 0.07;     // s entre golpes a la velocidad máxima
    double staminaPerSecond = 5;   // Gasto de estamina al empezar…
    double staminaGrowth = 5;      // …que crece esto por cada segundo mantenido (resistencia progresiva)
    double damageReduction = 0.30; // Fracción del daño recibido que se quita mientras se mantiene
    AttackAction finisher;         // Remate al llegar al final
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
    ChannelSpec channel;         // Habilidades de mantener (AbilityBehavior::Channel)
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
    int slots = 8;                    // Accesos directos (Paola, 23 dic): teclas 1-8, como mucho kMaxSlots
    int autoSlots = 4;                // Las habilidades nuevas entran solas solo en estos; el resto queda libre
};

constexpr int kMaxSlots = 8;
// Un acceso directo guarda el id de una habilidad u «objeto:<nombre>».
inline constexpr const char* kItemSlotPrefix = "objeto:";
FORGECORE_API std::string itemSlotId(const std::string& itemId);
FORGECORE_API std::string itemOfSlotId(const std::string& slotId);  // Vacío si no es un objeto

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

    // Los objetos de recuperación ocupan el mismo acceso con las dos armas (cambiar de arma no los mueve). La habilidad
    // que hubiera ahí pasa al primer acceso libre. Si el objeto ya estaba en otro, se intercambian. false si no se puede.
    bool equipItem(int slot, const std::string& itemId);
    std::string slotItem(int slot) const;  // Vacío si no hay un objeto
    void clearAbilities(WeaponFamily family);  // Deja los objetos
    // Primer acceso sin nada; -1 si están todos ocupados.
    int freeSlot(WeaponFamily family) const;

    // Ranuras 0..slots-1. equip() quita la habilidad de otra ranura si ya estaba puesta.
    bool equip(WeaponFamily family, int slot, const AbilityDef& def, int affinityLevel);
    void unequip(WeaponFamily family, int slot);
    // Intercambia dos ranuras (si la de destino está vacía, la habilidad se mueve). false si alguna no existe.
    bool swapSlots(WeaponFamily family, int a, int b);
    const AbilityDef* slot(WeaponFamily family, int slot) const;
    // Rellena las ranuras vacías con lo desbloqueado, en el orden del catálogo (al subir de nivel).
    // Con fromLevel solo entran las que se desbloquean por encima de ese nivel (las recién llegadas), para no
    // volver a poner lo que el jugador quitó a propósito. Devuelve cuántas habilidades nuevas ha equipado.
    int autoEquip(WeaponFamily family, int affinityLevel, int fromLevel = 0);

    PassiveModifiers passives(WeaponFamily family, int affinityLevel) const;

    // Guardado (hito 7): rangos comprados e ids de las ranuras, tal cual.
    const std::map<std::string, int>& boughtRanks() const { return bought_; }
    const std::string& slotId(WeaponFamily family, int slotIndex) const;
    // Restaura lo guardado. Los ids que ya no existen en el catálogo se descartan y se devuelven
    // para avisar (nunca se pierden en silencio, 14.5).
    std::vector<std::string> restore(const std::map<std::string, int>& bought,
                                     const std::array<std::array<std::string, 8>, 2>& slots);

private:
    AbilityConfig config_;
    std::map<std::string, int> bought_;  // Rangos comprados por encima del 1
    int slotCount() const;
    std::array<std::array<std::string, 8>, 2> slots_{};  // Los objetos están repetidos en las dos filas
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

// Ejecución de una habilidad de mantener: cuándo toca cada golpe, cuánto cuesta seguir y si llega al remate.
class FORGECORE_API ChannelRun {
public:
    explicit ChannelRun(ChannelSpec spec = {}, int rank = 1);

    // Avanza dt mientras se mantiene; devuelve cuántos golpes tocan en este tramo.
    int tick(double dt);
    // Soltar: se acaba sin remate.
    void release() { active_ = false; }

    bool active() const { return active_; }
    // Se ha mantenido la duración completa: toca el remate (se consulta una vez y se acaba).
    bool reachedEnd() const { return elapsed_ >= duration_; }
    double elapsed() const { return elapsed_; }
    double duration() const { return duration_; }
    int hitsDone() const { return hits_; }
    // s entre el golpe actual y el siguiente.
    double currentInterval() const { return interval_; }
    // s hasta el siguiente golpe (para sincronizar la animación del bucle).
    double timeToNextHit() const { return nextHit_ - elapsed_; }
    // Gasto de estamina por segundo en este momento.
    double staminaPerSecond() const { return spec_.staminaPerSecond + spec_.staminaGrowth * elapsed_; }
    const ChannelSpec& spec() const { return spec_; }

private:
    ChannelSpec spec_;
    double duration_;
    double elapsed_ = 0;
    double nextHit_;
    double interval_;
    int hits_ = 0;
    bool active_ = true;
};

// Instantes de todos los golpes si se mantiene hasta el final (para revisar el ritmo y para las animaciones).
FORGECORE_API std::vector<double> channelHitTimes(const ChannelSpec& spec, int rank = 1);
// Estamina total que cuesta mantener hasta el final.
FORGECORE_API double channelStaminaTotal(const ChannelSpec& spec, int rank = 1);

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
