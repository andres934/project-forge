// Golpes del jugador (GDD 1.3.1, 1.5.2, 2.1, 2.2): acciones con sus coeficientes, combo,
// golpe cargado, barra de ruptura del enemigo y remate como crítico por ejecución.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Attributes.h"
#include "forge/Export.h"

#include <string>
#include <vector>

namespace forge {

// Una acción ofensiva: un golpe del combo, el cargado o, más adelante, una habilidad.
struct AttackAction {
    std::string id;           // «punetazo_rapido», «patada_giratoria»…
    std::string name;         // Nombre para el jugador y las métricas
    double damageMultiplier = 1.0;
    double impact = 20;       // Llena la ruptura (independiente del daño)
    double technicalCoef = 0.8;  // XP de Ataque (tabla de 1.3.1)
    double powerCoef = 0.35;     // XP de Fuerza
    double windup = 0.12;     // s hasta que el golpe conecta
    double recovery = 0.25;   // s tras el golpe antes de poder encadenar
    double reach = 170;       // cm por delante del personaje
    double radius = 60;       // cm del volumen de impacto
    double hitstop = 0.04;    // s de micro-pausa al conectar (2.2: 30–100 ms)
    double cameraShake = 0.3; // 0–1
    double gapClose = 0;      // cm: si > 0, el golpe se lanza hacia el objetivo si está a esta distancia o menos
    // Hito 6 (habilidades): varios impactos, área, estocada frente a corte y efectos sobre el enemigo.
    int hits = 1;             // Impactos de la acción (ráfagas, remolinos, definitivas)
    double hitInterval = 0.1; // s entre impactos
    double arcDegrees = 0;    // 0 = barrido frontal; > 0 = área de ese ángulo alrededor (360 = giro completo)
    bool thrust = false;      // Estocada (frente a corte): la pasiva Versatilidad premia alternarlos
    double launch = 0;        // cm/s hacia arriba: lanza al enemigo al aire
    double knockback = 0;     // cm/s: empuja al enemigo
    // Golpes encadenados: el final de cada uno es la carga del siguiente, así que cada golpe dice cuándo puede salir el otro.
    double chain = -1;        // s tras el impacto (menos de 0: la fracción de la recuperación de siempre)
    double settle = 0;        // s que el cuerpo aguanta la pose tras la recuperación, ya libre para moverse o seguir el combo
    double backstep = 0;      // cm que salta hacia atrás al cargar, antes de cruzar de golpe hasta el enemigo
};

// Contraataque de anime con guanteletes (Paola, 25 dic): tras un esquive perfecto, un gancho que sale del suelo; tras un parry, un
// directo que entra por debajo del brazo desviado. Los dos cuentan como «contraataque perfecto» (1.3.1). Tiempos al compás de
// Tools/Editor/counter_anims.py.
FORGECORE_API AttackAction answerAction(bool fromDodge);
FORGECORE_API bool isAnswer(const std::string& action);

struct ChargeConfig {
    double minHold = 0.30;        // s: por debajo es un golpe ligero
    double fullCharge = 1.20;     // s para la carga completa
    double damageAtMin = 1.5;     // multiplicador de daño al soltar con carga mínima…
    double damageAtFull = 2.6;    // …y con carga completa
    double impactAtMin = 45;
    double impactAtFull = 90;
};

// Lista de acciones de un arma: combo ligero en orden y golpe cargado.
struct WeaponMoveset {
    std::vector<AttackAction> combo;
    AttackAction charged;
    // Contraataque tras esquiva perfecta (siguiente golpe básico). Guanteletes: acercamiento + uppercut.
    AttackAction counter;
    ChargeConfig charge;
    double comboResetTime = 0.9;  // s sin golpear para volver al primer golpe
};

// Combo Relámpago (elegido por Paola el 24 dic): tres puños seguidos, gancho al costado, un silencio y un directo que atraviesa.
FORGECORE_API WeaponMoveset gauntletMoveset();
// Combo anterior, Aguja de brújula (20 dic): el de «ForgeAnime 0».
FORGECORE_API std::vector<AttackAction> needleCombo();
// Espada convencional (hito 6): versátil, alterna cortes y estocadas; golpes algo más lentos y con más impacto.
FORGECORE_API WeaponMoveset swordMoveset();

// Lleva la cuenta del combo: qué golpe toca y cuándo se reinicia.
class FORGECORE_API ComboTracker {
public:
    explicit ComboTracker(const WeaponMoveset* moveset = nullptr) : moveset_(moveset) {}
    void setMoveset(const WeaponMoveset* moveset) { moveset_ = moveset; step_ = 0; }

    // Devuelve el siguiente golpe ligero del combo y avanza.
    const AttackAction& nextLight();
    void tick(double dt);
    void reset() { step_ = 0; idle_ = 0; }
    // El último golpe pedido no llegó a darse (el clic acabó siendo un golpe cargado): vuelve a tocar el mismo.
    void undo() { step_ = before_; }
    int step() const { return step_; }

private:
    const WeaponMoveset* moveset_;
    int step_ = 0;
    int before_ = 0;
    double idle_ = 0;
};

// Acción cargada resultante tras mantener el botón holdSeconds.
FORGECORE_API AttackAction chargedAction(const WeaponMoveset& moveset, double holdSeconds);
FORGECORE_API double chargeFraction(const ChargeConfig& charge, double holdSeconds);

// ---- Ruptura (2.2) ----

struct BreakConfig {
    double maximum = 100;
    double decayDelay = 1.5;       // s sin recibir impacto antes de vaciarse
    double decayPerSecond = 20;
    double vulnerableSeconds = 3.0;  // 2–4 s ilustrativo
    double resistance = 1.0;       // Élites y jefes > 1: el impacto llena menos
};

class FORGECORE_API BreakMeter {
public:
    explicit BreakMeter(BreakConfig config = {}) : config_(config) {}

    // Suma impacto; devuelve true si en este golpe se rompe la guardia.
    bool addImpact(double impact);
    void tick(double dt);
    // El remate consume la vulnerabilidad.
    void consumeVulnerability();

    double value() const { return value_; }
    double fraction() const { return value_ / config_.maximum; }
    bool vulnerable() const { return vulnerableLeft_ > 0; }
    double vulnerableLeft() const { return vulnerableLeft_; }
    const BreakConfig& config() const { return config_; }

private:
    BreakConfig config_;
    double value_ = 0;
    double sinceImpact_ = 1e9;
    double vulnerableLeft_ = 0;
};

// ---- Resolución de un golpe ----

struct HitContext {
    double baseDamage = 0;          // meleeDamage(...).value()
    double statCritChance = 0.05;   // Crítico estadístico de equipo y familia
    bool targetVulnerable = false;  // Ruptura llena: el golpe es remate si canFinish
    // Solo remata el clic (combo, su golpe cargado y el contraataque). Una habilidad saca al enemigo del aturdimiento sin el
    // daño extra del remate (Paola, 1 ene).
    bool canFinish = true;
    bool ownBreak = false;          // Este mismo uso de la habilidad lo ha roto: sus golpes siguientes no gastan la ruptura
    bool counter = false;           // Contraataque tras parry o esquiva perfecta (crítico por ejecución)
    bool weakPoint = false;         // Punto débil a la vista (jefe, 5.5): crítico por ejecución sin ser remate
    double targetHealth = 1e9;      // Para no contar el daño sobrante en la XP
    double finisherMultiplier = 1.4;  // Extra del remate sobre el crítico (espectáculo)
    double damageMultiplier = 1.0;    // Pasivas y rangos de habilidad (hito 6)
};

struct HitOutcome {
    double damage = 0;
    double effectiveDamage = 0;  // Sin el sobrante por encima de la vida que quedaba
    double impact = 0;
    bool critical = false;
    bool finisher = false;  // Remate tras ruptura (crítico por ejecución)
    bool releases = false;  // Habilidad a un enemigo roto: deja de estarlo, sin remate
    bool brokeGuard = false;
    bool counter = false;   // Contraataque (crítico por ejecución sin remate)
    bool weakPoint = false; // Golpe al punto débil
};

FORGECORE_API HitOutcome resolvePlayerHit(const AttackAction& action, const HitContext& ctx, Random& rng,
                                          const AttributeConfig& attr = {});

} // namespace forge
