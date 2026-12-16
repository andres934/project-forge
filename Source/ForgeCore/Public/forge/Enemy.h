// Enemigos con IA (GDD 2.5, 5.4): director de combate con fichas de ataque, percepción y persecución
// (actividad → alerta → combate → retirada), combos con aviso, tambaleo, ruptura y recuperación fuera de combate
// con las mismas reglas que el jugador (1.5.4). El motor mueve el cuerpo; aquí solo se decide qué hacer.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Combat.h"
#include "forge/Export.h"
#include "forge/Random.h"

#include <cstdint>
#include <string>
#include <vector>

namespace forge {

// ---- Director de combate: fichas de ataque (2.5) ----
// Limita cuántos enemigos atacan a la vez. Las fichas se reparten por orden de llegada; si al primero de la cola
// no le caben (élites y jefes cuestan más), espera y nadie se le cuela, para que nunca se quede sin atacar.
class FORGECORE_API AttackDirector {
public:
    explicit AttackDirector(int capacity = 2) : capacity_(capacity) {}

    void setCapacity(int capacity) { capacity_ = capacity < 0 ? 0 : capacity; }
    int capacity() const { return capacity_; }

    // Pide una ficha (idempotente). Se concede en update() o al momento si hay hueco y nadie espera.
    void request(int enemyId, int cost = 1);
    // Devuelve la ficha o sale de la cola.
    void release(int enemyId);
    // Reparte las fichas libres por orden de llegada.
    void update();

    bool holds(int enemyId) const;
    bool waiting(int enemyId) const;
    int inUse() const;
    int holders() const { return static_cast<int>(holders_.size()); }
    int queued() const { return static_cast<int>(queue_.size()); }

private:
    struct Entry {
        int id;
        int cost;
    };
    int capacity_;
    std::vector<Entry> holders_;
    std::vector<Entry> queue_;
};

// ---- Enemigo ----

enum class EnemyMode : std::uint8_t {
    Idle,       // Actividad de mundo vivo (en el hito 5: quieto en su puesto)
    Alert,      // Acaba de detectar al jugador: breve reacción antes de lanzarse
    Chase,      // Persigue hasta su distancia de combate
    Circle,     // Rodea y amenaza mientras espera ficha
    Attack,     // Ejecuta un combo con avisos
    Recover,    // Tras el combo se aparta un momento
    Staggered,  // Tambaleo por impacto o descolocado por un parry
    Broken,     // Ruptura llena: vulnerable al remate
    Return,     // Perdió al jugador: vuelve a su puesto
    Dead
};

FORGECORE_API const char* enemyModeName(EnemyMode mode);

// Tipos de golpe enemigo (mismo código que los muñecos del hito 4).
struct StrikeKindConfig {
    double telegraph = 0.9;  // s de aviso antes del golpe
    double damage = 10;
    double impact = 20;
};

struct EnemyConfig {
    double maxHealth = 120;
    int level = 1;
    int tier = 1;
    BreakConfig breakConfig;

    // Estabilidad propia: un golpe con más impacto lo tambalea e interrumpe su ataque (2.2), salvo los imparables.
    double stability = 25;
    double staggerSeconds = 0.6;
    double staggerImmunity = 1.5;  // s tras un tambaleo en que no se le puede volver a tambalear
    double parriedStun = 1.2;

    // Percepción y persecución (2.5): persigue mientras vea u oiga al jugador.
    double alertTime = 0.5;    // s de reacción
    double loseTime = 5.0;     // s sin verlo ni oírlo para darse por perdido
    double homeReached = 120;  // cm: ha vuelto a su puesto

    // Distancias de combate (cm).
    double engageRange = 420;  // Radio al que rodea esperando ficha
    double attackRange = 200;  // Empieza el combo a esta distancia o menos
    double approachTimeout = 4.0;  // s con ficha sin llegar a distancia: la devuelve

    // Ritmo.
    double strikeGap = 0.25;   // s entre golpes de un mismo combo
    double recoverTime = 1.4;  // s tras el combo antes de volver a pedir ficha
    int tokenCost = 1;

    StrikeKindConfig normal{0.9, 10, 20};
    StrikeKindConfig fast{0.45, 7, 15};
    StrikeKindConfig unblockable{1.2, 20, 60};
    // Combos posibles: N normal, R rápido, I imparable. Se elige uno al azar en cada ataque.
    std::vector<std::string> combos{"N"};

    // Recuperación fuera de combate, como el jugador (1.5.4).
    double outOfCombatDelay = 5.0;
    double regenFraction = 0.02;  // de la vida máxima por segundo
};

struct EnemyPerception {
    bool targetValid = true;  // false si el jugador ha muerto
    double distance = 1e9;    // cm al jugador
    bool seen = false;        // Dentro de vista y sin obstáculos
    bool heard = false;       // Dentro del radio de oído
    double distanceHome = 0;  // cm a su puesto
};

// Movimiento pedido al motor: acercarse hasta el radio de combate, entrar a distancia de golpe,
// rodear, quedarse quieto o volver al puesto.
enum class EnemyMove : std::uint8_t { None, Approach, Engage, Circle, Hold, ReturnHome };

struct EnemyStrike {
    char kind = 'N';
    double damage = 0;
    double impact = 0;
    bool unblockable = false;
};

// Órdenes del cerebro para el motor en cada fotograma.
struct EnemyCommand {
    EnemyMode mode = EnemyMode::Idle;
    EnemyMove move = EnemyMove::None;
    bool wantsToken = false;   // Debe tener (o pedir) ficha
    bool justAlerted = false;  // Acaba de detectar al jugador: avisar a los aliados cercanos
    bool strike = false;       // Soltar el golpe ahora
    EnemyStrike strikeSpec;
};

struct EnemyHitReaction {
    double damage = 0;
    bool staggered = false;
    bool brokeGuard = false;
    bool died = false;
};

class FORGECORE_API EnemyBrain {
public:
    explicit EnemyBrain(EnemyConfig config = {}, std::uint64_t seed = 1);

    EnemyCommand tick(double dt, const EnemyPerception& perception, bool hasToken);

    // Golpe del jugador ya resuelto (resolvePlayerHit).
    EnemyHitReaction receiveHit(double damage, double impact, bool finisher);
    // El jugador desvió su golpe con parry: descolocado y ruptura (2.3).
    void receiveParry(double breakImpact);
    // Un aliado o un golpe le avisa de que hay pelea.
    void alert();
    // El jugador ha muerto o desaparecido: vuelve a su puesto.
    void forgetTarget();
    // Reaparece entero en su puesto (5.1).
    void reset();

    EnemyMode mode() const { return mode_; }
    bool alive() const { return mode_ != EnemyMode::Dead; }
    bool inCombat() const;
    double health() const { return health_; }
    double maxHealth() const { return config_.maxHealth; }
    const BreakMeter& breakMeter() const { return break_; }
    const EnemyConfig& config() const { return config_; }

    // Aviso del golpe en curso (para el HUD y el color del cuerpo).
    bool telegraphing() const { return mode_ == EnemyMode::Attack && phaseTelegraph_; }
    char currentKind() const;
    double telegraphFraction() const;
    double telegraphLeft() const;
    double modeTime() const { return modeTime_; }

private:
    void enter(EnemyMode mode);
    void startCombo();
    const StrikeKindConfig& kindConfig(char kind) const;

    EnemyConfig config_;
    Random rng_;
    EnemyMode mode_ = EnemyMode::Idle;
    double modeTime_ = 0;
    double health_ = 0;
    BreakMeter break_;
    double sinceCombat_ = 1e9;
    double sincePerceived_ = 1e9;
    double staggerLeft_ = 0;
    double staggerImmuneLeft_ = 0;
    // Combo en curso.
    std::string combo_;
    std::size_t strikeIndex_ = 0;
    bool phaseTelegraph_ = false;
    double phaseTime_ = 0;
    // Fichas: tiempo con ficha sin llegar a golpear y espera tras devolverla.
    double tokenHeldTime_ = 0;
    double tokenCooldown_ = 0;
    bool broadcast_ = false;  // Avisar a los aliados en el próximo tick
};

} // namespace forge
