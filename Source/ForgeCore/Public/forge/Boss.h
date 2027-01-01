// Jefe de la mazmorra (GDD 2.7 y 5.5, hito 14): bestia de la anomalía de tres fases (cambios al 66 % y al 33 %).
//   1. Acecho: zarpazos en combo de 3 (se bloquean y se desvían) y embestida recta que la deja clavada.
//   2. Grieta: invoca larvas, y al hacerlo expone su núcleo (punto débil), y golpea el suelo con una onda.
//   3. Desgarro: más rápida, combos que mezclan imparables y un salto que abre grietas; tras él la ruptura sube el doble.
// Cada cambio de fase es un rugido que no daña ni se puede castigar. Aquí se decide qué hace; el motor la mueve.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Combat.h"
#include "forge/Enemy.h"
#include "forge/Export.h"
#include "forge/Random.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace forge {

enum class BossAttack : std::uint8_t { None, Claws, Lunge, Summon, Slam, Mixed, Leap };
FORGECORE_API const char* bossAttackName(BossAttack a);  // Clave estable para las métricas

enum class BossMode : std::uint8_t {
    Asleep,     // Encogida en la arena hasta que se cierra la puerta
    Roar,       // Rugido de entrada o de cambio de fase: ni daña ni se puede castigar
    Stalk,      // Acecha: rodea, se acerca o espera ficha
    Telegraph,  // Aviso del ataque
    Follow,     // Hueco breve tras cada golpe del combo
    Lunge,      // Embistiendo
    Leaping,    // En el aire
    Stuck,      // Clavada tras la embestida o el salto: ventana de castigo
    Exposed,    // Con el núcleo a la vista tras invocar: ventana de castigo con punto débil
    Stunned,    // Descolocada por un parry
    Broken,     // Ruptura llena: vulnerable al remate
    Dead
};
FORGECORE_API const char* bossModeName(BossMode m);

// Los ataques de una fase se encadenan según un patrón de letras:
// Z zarpazos, E embestida, I invocar larvas, S golpe de suelo, M combo mixto, D salto (desgarro).
struct BossPhaseConfig {
    double from = 1.0;                  // Fracción de vida en la que empieza
    std::string opener;                 // Lo primero que hace tras el rugido: enseña el patrón nuevo
    std::vector<std::string> patterns;  // Se elige uno al azar cada vez que se acaba el anterior
    double telegraphScale = 1.0;
    double recoverScale = 1.0;
    double speedScale = 1.0;
};

struct BossConfig {
    double maxHealth = 5200;
    int level = 6;
    int tier = 1;
    // Más resistente que la de los enemigos normales, pero nunca inmune (2.7).
    BreakConfig breakConfig{420, 4.0, 12, 3.5, 1.5};

    double introSeconds = 2.4;
    double roarSeconds = 1.8;
    double parriedStun = 1.0;

    StrikeKindConfig normal{0.85, 40, 38};       // Zarpazo
    StrikeKindConfig fast{0.50, 28, 24};
    StrikeKindConfig unblockable{1.10, 58, 80};  // Zarpazo imparable de los combos mixtos
    StrikeKindConfig lunge{1.15, 62, 90};
    StrikeKindConfig slam{1.20, 50, 80};
    StrikeKindConfig leap{1.00, 70, 100};
    double summonTelegraph = 1.2;
    // Golpes de cada combo: N normal, R rápido, I imparable.
    std::vector<std::string> clawCombos{"NNN", "RRN", "NRN"};
    std::vector<std::string> mixedCombos{"NRI", "RNI", "NIR", "RRNI"};
    double strikeGap = 0.30;     // s entre golpes de un combo
    double recoverTime = 1.5;    // s acechando entre un ataque y el siguiente

    double clawRange = 300;      // cm entre centros para empezar un combo
    double slamRange = 650;
    double approachTimeout = 2.5;  // s persiguiendo para un combo; si no llega, embiste

    double lungeSeconds = 0.95;
    double lungeStuckSeconds = 2.0;
    double exposedSeconds = 3.0;
    double leapSeconds = 0.8;
    double leapStuckSeconds = 1.5;
    double breakBoost = 2.0;         // Tras el salto la ruptura sube el doble…
    double breakBoostSeconds = 4.0;  // …estos segundos

    int broodSize = 4;           // Larvas por invocación
    int broodMax = 6;            // Con tantas vivas que no cabe otra camada, golpea el suelo en vez de invocar
    int tokenCost = 2;           // Fichas de ataque que ocupa (2.5)
    double tokenPatience = 2.5;  // s esperando ficha; después ataca igualmente

    std::array<BossPhaseConfig, 3> phases{{
        {1.00, "Z", {"ZE", "ZZE", "EZE"}, 1.0, 1.0, 1.0},
        {0.66, "I", {"ZSI", "EZSI", "SZEI"}, 0.95, 0.9, 1.05},
        {0.33, "D", {"MED", "MSD", "ZMEID"}, 0.8, 0.6, 1.2},
    }};
};

struct BossPerception {
    bool targetValid = true;  // false si el jugador ha muerto
    bool engaged = false;     // La arena se ha cerrado: empieza el combate
    double distance = 1e9;    // cm entre centros
    bool blocked = false;     // Embistiendo, ha chocado con un muro o una columna
    int brood = 0;            // Larvas suyas vivas
};

enum class BossMove : std::uint8_t { None, Hold, Approach, Circle, StepIn, Lunge, Leap };

// Lo que ocurre en este fotograma (como mucho una cosa).
enum class BossEvent : std::uint8_t { None, Intro, PhaseChange, Strike, LungeStart, Slam, Summon, LeapStart, Land };

struct BossCommand {
    BossMode mode = BossMode::Asleep;
    BossMove move = BossMove::None;
    BossEvent event = BossEvent::None;
    EnemyStrike strike;    // Strike, LungeStart, Slam y Land: el golpe, con su daño
    int summon = 0;        // Summon: cuántas larvas
    bool wantsToken = false;
};

struct BossHitReaction {
    double damage = 0;
    bool brokeGuard = false;
    bool died = false;
};

class FORGECORE_API BossBrain {
public:
    explicit BossBrain(BossConfig config = {}, std::uint64_t seed = 1);

    BossCommand tick(double dt, const BossPerception& p, bool hasToken);

    // Golpe del jugador ya resuelto. Dormida, rugiendo o en el aire no le afecta.
    BossHitReaction receiveHit(double damage, double impact, bool finisher, bool releases = false);
    // Le han desviado un zarpazo: corta el combo y suma ruptura.
    void receiveParry(double breakImpact);
    void reset();

    bool alive() const { return mode_ != BossMode::Dead; }
    bool canBeHurt() const;
    // Núcleo a la vista: todo golpe es crítico por ejecución (1.5.2).
    bool weakPointExposed() const { return mode_ == BossMode::Exposed; }
    bool breakBoosted() const { return boostLeft_ > 0; }

    BossMode mode() const { return mode_; }
    double modeTime() const { return modeTime_; }
    int phase() const { return phase_; }  // 1, 2 o 3
    BossAttack attack() const { return attack_; }
    char strikeKind() const;              // N, R o I del golpe del combo en curso
    int strikeIndex() const { return static_cast<int>(strikeIndex_); }
    double health() const { return health_; }
    double maxHealth() const { return config_.maxHealth; }
    const BreakMeter& breakMeter() const { return break_; }
    const BossConfig& config() const { return config_; }

    bool telegraphing() const { return mode_ == BossMode::Telegraph; }
    bool currentUnblockable() const;
    double telegraphFraction() const;
    double telegraphLeft() const;
    double speedScale() const { return phaseConfig().speedScale; }

    // Panel de pruebas: salta a una fase (deja la vida en su umbral) o fuerza el próximo ataque.
    void forcePhase(int phase);
    void forceAttack(BossAttack attack);

private:
    const BossPhaseConfig& phaseConfig() const { return config_.phases[static_cast<std::size_t>(phase_ - 1)]; }
    int phaseForHealth() const;
    const StrikeKindConfig& strikeConfig() const;
    double telegraphTotal() const;
    void enter(BossMode mode);
    void stalk(double wait);
    void chooseNext(int brood);
    void beginAttack();
    EnemyStrike makeStrike(const StrikeKindConfig& k, char kind) const;

    BossConfig config_;
    Random rng_;
    BossMode mode_ = BossMode::Asleep;
    double modeTime_ = 0;
    double health_ = 0;
    BreakMeter break_;
    int phase_ = 1;
    BossAttack attack_ = BossAttack::None;
    BossAttack next_ = BossAttack::None;
    std::string pattern_;
    std::size_t patternIndex_ = 0;
    std::string combo_;
    std::size_t strikeIndex_ = 0;
    double waitLeft_ = 0;     // Acechando antes del siguiente ataque
    double tokenWait_ = 0;
    double approachTime_ = 0;
    double boostLeft_ = 0;
};

FORGECORE_API bool parseBossAttack(char letter, BossAttack& out);

// ---- Onda del golpe de suelo ----
// Anillo que crece a ras de suelo. Se salta o se esquiva; solo cuenta una vez.

struct ShockWaveConfig {
    double startRadius = 150;
    double speed = 1000;       // cm/s
    double maxRadius = 1400;
    double thickness = 90;
    double clearHeight = 40;   // Pies por encima de esto: la ha saltado
    double targetRadius = 42;
};

enum class WaveContact : std::uint8_t { None, Hit, Jumped };

class FORGECORE_API ShockWave {
public:
    explicit ShockWave(ShockWaveConfig cfg = {}) : cfg_(cfg), radius_(cfg.startRadius) {}
    // distance: del centro de la onda al jugador; feet: altura de sus pies sobre el suelo.
    WaveContact tick(double dt, double distance, double feet);
    double radius() const { return radius_; }
    bool finished() const { return radius_ >= cfg_.maxRadius; }
    const ShockWaveConfig& config() const { return cfg_; }

private:
    ShockWaveConfig cfg_;
    double radius_;
    bool resolved_ = false;
    bool touched_ = false;  // Le ha pasado por debajo
};

// ---- Grietas del salto ----
// Franjas que salen del punto de caída. Avisan, dañan un poco cada medio segundo a quien las pisa y se cierran.

struct CrackConfig {
    int count = 5;
    double length = 1000, width = 130;
    double startOffset = 160;    // Dónde empiezan, desde el punto de caída
    double warningSeconds = 0.7;
    double activeSeconds = 6.0;
    double tickSeconds = 0.5;
    double damageShare = 0.05;   // De la vida máxima, cada tickSeconds
    double clearHeight = 40;
};

struct Crack {
    double yaw = 0;  // Grados
    double length = 0;
};

class FORGECORE_API CrackField {
public:
    CrackField(std::uint64_t seed, CrackConfig cfg = {});
    // Posición del jugador respecto al punto de caída. true si en este fotograma toca daño.
    bool tick(double dt, double x, double y, double feet);
    bool contains(double x, double y) const;
    bool warning() const { return time_ < cfg_.warningSeconds; }
    bool finished() const { return time_ >= cfg_.warningSeconds + cfg_.activeSeconds; }
    double time() const { return time_; }
    const std::vector<Crack>& cracks() const { return cracks_; }
    const CrackConfig& config() const { return cfg_; }

private:
    CrackConfig cfg_;
    std::vector<Crack> cracks_;
    double time_ = 0;
    double sinceHurt_ = 1e9;
};

} // namespace forge
