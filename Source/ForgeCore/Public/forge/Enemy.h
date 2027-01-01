// Enemigos con IA (GDD 2.5, 5.4): director de combate con fichas de ataque, percepción y persecución
// (actividad → alerta → combate → retirada), combos con aviso, tambaleo, ruptura y recuperación fuera de combate
// con las mismas reglas que el jugador (1.5.4). El motor mueve el cuerpo; aquí solo se decide qué hacer.
// Hito 8: temperamentos de fauna (territorial, huidiza), tiradores que guardan la distancia, cargas imparables
// y élites con rasgos (5.3). Cifras PROVISIONALES y configurables.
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
    Flee,       // Fauna huidiza: se aleja del jugador (hito 8)
    Dead
};

// Cómo reacciona al jugador (2.5): agresivo (humanoides, larvas), territorial (solo si invades su terreno o le
// pegas) o huidizo (fauna neutral: huye y nunca ataca).
enum class Temperament : std::uint8_t { Aggressive, Territorial, Skittish };

FORGECORE_API const char* temperamentName(Temperament t);

FORGECORE_API const char* enemyModeName(EnemyMode mode);

// Tipos de golpe enemigo (mismo código que los muñecos del hito 4).
struct StrikeKindConfig {
    double telegraph = 0.9;  // s de aviso antes del golpe
    double damage = 10;
    double impact = 20;
};

struct EnemyConfig {
    Temperament temperament = Temperament::Aggressive;
    double maxHealth = 120;
    int level = 1;
    int tier = 1;
    BreakConfig breakConfig;

    // Estabilidad propia: un golpe con más impacto lo tambalea e interrumpe su ataque (2.2), salvo los imparables.
    double stability = 25;
    double staggerSeconds = 0.6;
    double staggerImmunity = 1.5;  // s tras un tambaleo en que no se le puede volver a tambalear
    double parriedStun = 1.2;

    // Peso (1 = saqueador raso): cuánto lo mueven los empujones y lanzamientos y cuánto acusa el cuerpo cada golpe.
    double weight = 1.0;
    double minLift = 140;           // cm/s: si su peso deja el lanzamiento en menos, no despega
    double landSeconds = 0.35;      // s que tarda en recomponerse al caer de un lanzamiento
    double knockdownSeconds = 0.9;  // s en levantarse tras un remate que lo ha tumbado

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
    // Carga imparable en línea recta (jabalí): aviso parado y luego embestida durante chargeSeconds.
    StrikeKindConfig charge{1.0, 30, 70};
    double chargeSeconds = 0.9;
    // Combos posibles: N normal, R rápido, I imparable, C carga. Se elige uno al azar en cada ataque.
    std::vector<std::string> combos{"N"};
    // Probabilidad de que cada golpe normal pase a imparable (rasgo Inamovible).
    double unblockableChance = 0;

    // Tirador (2.5): sus golpes son proyectiles. Ataca desde attackRange, rodea a engageRange y retrocede si el
    // jugador se acerca a menos de retreatRange (0 = nunca).
    bool ranged = false;
    double retreatRange = 0;

    // Territorial: solo se fija en el jugador dentro de territoryRadius de su puesto (cm) y lo deja ir
    // cuando sale más allá de territoryRadius × territoryLeash.
    double territoryRadius = 1500;
    double territoryLeash = 1.4;
    // Huidizo: huye hasta fleeSeconds después de dejar de percibir al jugador.
    double fleeSeconds = 4.0;

    // Rasgos de élite (5.3) ya aplicados por makeElite; con un enemigo normal no hacen nada.
    double damageTaken = 1.0;       // Acorazado: < 1
    int vengefulHits = 0;           // Vengativo: golpes seguidos que encajan antes de contraatacar (0 = no)
    double vengefulWindow = 2.5;    // s máximos entre golpes para seguir contando la racha
    std::string vengefulCombo = "RR";
    bool warlord = false;           // Caudillo: anima a los aliados cercanos (lo aplica el motor con setRallied)
    double warlordRallyScale = 0.5; // Caudillo: escala de la espera entre ataques de los aliados que anima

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
    double targetDistanceHome = 0;  // cm del jugador al puesto del enemigo (territorio)
};

// Movimiento pedido al motor: acercarse hasta el radio de combate, entrar a distancia de golpe,
// rodear, quedarse quieto, volver al puesto, retroceder (tirador), huir (fauna) o embestir en línea recta.
enum class EnemyMove : std::uint8_t { None, Approach, Engage, Circle, Hold, ReturnHome, Retreat, Flee, Charge };

struct EnemyStrike {
    char kind = 'N';
    double damage = 0;
    double impact = 0;
    bool unblockable = false;
    bool ranged = false;  // Proyectil: el motor lo lanza en vez de golpear cuerpo a cuerpo
    bool charge = false;  // Embestida: el golpe se resuelve al chocar durante la carga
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

// Lo que un empujón o lanzamiento mueve de verdad a un enemigo (cm/s).
struct EnemyKnock {
    double push = 0;
    double lift = 0;
};

// Cuánto se mueve un cuerpo de ese peso respecto al saqueador raso (0,25–1,35).
FORGECORE_API double weightResponse(double weight);

class FORGECORE_API EnemyBrain {
public:
    explicit EnemyBrain(EnemyConfig config = {}, std::uint64_t seed = 1);

    EnemyCommand tick(double dt, const EnemyPerception& perception, bool hasToken);

    // Golpe del jugador ya resuelto (resolvePlayerHit).
    // releases: una habilidad lo saca de la ruptura sin rematarlo.
    EnemyHitReaction receiveHit(double damage, double impact, bool finisher, bool releases = false);
    // Empujón o lanzamiento, ya repartido según su peso. En el aire no ataca ni gira hasta caer (land). Los ataques
    // imparables no se cortan: tampoco se le mueve.
    EnemyKnock receiveKnock(double push, double lift, bool knockdown = false);
    void land();
    bool airborne() const { return airborne_; }
    bool grounded() const { return downLeft_ > 0; }   // Ha caído y se está recomponiendo
    bool knockedDown() const { return knockdown_ && (airborne_ || downLeft_ > 0); }
    double downLeft() const { return downLeft_; }
    // El jugador desvió su golpe con parry: descolocado y ruptura (2.3).
    void receiveParry(double breakImpact);
    // Un aliado o un golpe le avisa de que hay pelea.
    void alert();
    // El jugador ha muerto o desaparecido: vuelve a su puesto.
    void forgetTarget();
    // Reaparece entero en su puesto (5.1).
    void reset();
    // Un caudillo aliado está cerca (5.3): ataca con más frecuencia.
    void setRallied(bool rallied, double recoverScale = 0.5) { rallied_ = rallied; rallyScale_ = recoverScale; }
    bool rallied() const { return rallied_; }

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
    // Embistiendo tras el aviso de una carga.
    bool charging() const { return mode_ == EnemyMode::Attack && chargeLeft_ > 0; }

private:
    void enter(EnemyMode mode);
    void startCombo(const std::string* forced = nullptr);
    double recoverTime() const;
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
    double chargeLeft_ = 0;
    bool rallied_ = false;
    double rallyScale_ = 1.0;
    int hitStreak_ = 0;
    double sinceHit_ = 1e9;
    bool vengeance_ = false;
    bool airborne_ = false;
    bool knockdown_ = false;
    double airTime_ = 0;
    double downLeft_ = 0;
};

// ---- Élites (5.3) ----
// Un élite es un enemigo normal mejorado (más vida y ruptura más resistente, ocupa más fichas) con 1–2 rasgos
// visibles que cambian cómo hay que luchar. Lista de rasgos PROVISIONAL, solo física.

enum class EliteTrait : std::uint8_t { Armored, Frenzied, Immovable, Vengeful, Warlord };

FORGECORE_API const char* eliteTraitName(EliteTrait trait);       // Nombre visible en español
FORGECORE_API bool parseEliteTrait(const std::string& text, EliteTrait& out);  // Acepta el nombre en español

struct EliteConfig {
    double healthMultiplier = 1.8;
    double breakMultiplier = 1.5;   // Barra de ruptura más grande
    int tokenCost = 2;
    int levelBonus = 2;
    double weightMultiplier = 1.3;
    // Acorazado
    double armoredDamageTaken = 0.7;
    double armoredBreakResistance = 1.5;
    // Frenético
    double frenziedTelegraphScale = 0.8;
    double frenziedGapScale = 0.6;
    double frenziedRecoverScale = 0.6;
    // Inamovible
    double immovableStabilityBonus = 40;
    double immovableUnblockableChance = 0.35;
    double immovableWeight = 1.8;
    // Vengativo
    int vengefulHits = 3;
    // Caudillo
    double warlordRecoverScale = 0.5;
};

FORGECORE_API EnemyConfig makeElite(EnemyConfig base, const std::vector<EliteTrait>& traits, const EliteConfig& cfg = {});

} // namespace forge
