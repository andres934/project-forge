// Defensa del jugador (GDD 1.5.3, 2.3, 2.4): bloqueo (mantener clic derecho), bloqueo perfecto
// (toque sincronizado), parry (F), esquiva perfecta, imparables, estabilidad y tambaleo,
// ruptura de guardia por agotar la estamina y contraataque tras parry o esquiva perfecta.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Attributes.h"
#include "forge/Experience.h"
#include "forge/Export.h"
#include "forge/Stamina.h"

namespace forge {

struct DefenseConfig {
    // Ventanas: tiempo máximo entre pulsar y recibir el golpe (2.3).
    double perfectBlockWindow = 0.15;  // s, toque de clic derecho (0,20 era demasiado fácil, Paola 16 dic)
    double parryWindow = 0.18;         // s, F (borrador 0,15–0,20)
    double perfectDodgeWindow = 0.10;  // s desde que empieza la esquiva (0,15 era demasiado fácil)
    double dodgeCredit = 0.6;          // s: un golpe que falla por distancia tras esquivar cuenta como esquivado
    // Repetir el toque de bloqueo muy seguido no abre otra ventana perfecta (evita machacar el botón).
    double perfectBlockRetapLockout = 0.35;
    double parryFailRecovery = 0.5;    // s sin poder defenderse tras un parry al aire
    double parryBreakImpact = 120;     // Impacto que el parry mete en la ruptura del enemigo («mucho»)
    double guardBreakSeconds = 1.2;    // s aturdido al agotar la estamina bloqueando
    double staggerSeconds = 0.5;       // s de tambaleo cuando el impacto supera la estabilidad
    double playerStability = 35;       // Umbral de impacto (1.5.3); sale del equipo más adelante
    // Contraataque tras parry o esquiva perfecta: el siguiente golpe es crítico por ejecución (1.5.2).
    double counterWindow = 1.0;
    double counterTechnicalCoef = 1.5;  // Tabla de 1.3.1: contraataque perfecto
    double counterPowerCoef = 0.4;
};

// Golpe enemigo que llega al jugador.
struct IncomingAttack {
    double damage = 10;
    double impact = 20;
    bool unblockable = false;  // Imparable: solo se esquiva
    bool inReach = true;       // false si el golpe falla por distancia o ángulo
    int enemyLevel = 1;
    int enemyTier = 1;
    double penetration = 0;
};

enum class DefenseResult {
    Hit,           // Recibido de lleno
    Blocked,       // Bloqueo normal: mitiga según la estabilidad del arma
    PerfectBlock,  // 100 % mitigado, menos estamina, sin ruptura al enemigo
    Parried,       // Desviado: llena la ruptura del enemigo y abre contraataque
    Dodged,        // Esquivado (invulnerable o fuera de alcance tras esquivar)
    PerfectDodge,  // Esquiva en el último instante: abre contraataque
    Missed         // Falló sin que el jugador hiciera nada
};

FORGECORE_API const char* defenseResultName(DefenseResult r);

struct DefenseOutcome {
    DefenseResult result = DefenseResult::Hit;
    HitResult hit;               // Daño bruto, armadura, bloqueo, recibido y estamina
    bool staggered = false;      // El impacto superó la estabilidad: se interrumpe la acción
    bool guardBroken = false;    // Se agotó la estamina bloqueando
    double enemyBreakImpact = 0; // Lo que hay que sumar a la ruptura del enemigo (parry)
    bool fromStance = false;     // Desviado por la postura de una habilidad
    XpAwards xp;                 // Defensa, Vitalidad y Agilidad (1.3.2)
};

// Estado de la defensa del jugador: entradas, ventanas y bloqueos temporales.
class FORGECORE_API DefenseState {
public:
    explicit DefenseState(DefenseConfig config = {}) : config_(config) {}

    void pressBlock();
    void releaseBlock() { blockHeld_ = false; }
    // Mantener el bloqueo sin abrir ventana perfecta (al volver a guardia tras atacar o esquivar).
    void holdBlock(bool held) { blockHeld_ = held; }
    // Devuelve false si no se puede (recuperación de un parry fallido o guardia rota).
    bool pressParry();
    void startDodge(bool invulnerable, WeightClass weight = WeightClass::Light);
    // Postura de parry de una habilidad (Hoja vigilante, Postura de flujo): mientras dure, todo golpe que se
    // pueda desviar se desvía, sin gastar la pulsación de F ni fallar al acabar (hito 6).
    void startParryStance(double seconds) { stanceLeft_ = seconds; }
    void endParryStance() { stanceLeft_ = 0; }
    bool inParryStance() const { return stanceLeft_ > 0; }
    // Cambia las cifras (al cambiar de arma: la empuñadura y las pasivas modifican ventana y estabilidad).
    void setConfig(const DefenseConfig& config) { config_ = config; }
    void tick(double dt, bool invulnerable);

    // Resuelve un golpe: gasta estamina en `stamina` y calcula daño, XP y efectos.
    DefenseOutcome resolve(const IncomingAttack& attack, Stamina& stamina, const Progression& progression,
                           double defence, const WeaponProfile& guard, const AttributeConfig& attr = {},
                           const ExperienceConfig& xp = {});

    // El siguiente golpe del jugador es contraataque si cae dentro de la ventana; lo consume.
    bool consumeCounter();
    // El contraataque ya ha salido: que la ventana no se cierre antes de que llegue el puño.
    void holdCounter(double seconds);

    bool blocking() const { return blockHeld_ && canDefend(); }
    bool canDefend() const { return guardBrokenLeft_ <= 0 && parryRecoveryLeft_ <= 0; }
    bool parryActive() const { return sinceParry_ <= config_.parryWindow; }
    bool counterReady() const { return counterLeft_ > 0; }
    // El contraataque viene de una esquiva perfecta (los guanteletes lo convierten en acercamiento + uppercut).
    bool counterFromDodge() const { return counterReady() && counterFromDodge_; }
    double counterLeft() const { return counterLeft_; }
    double guardBrokenLeft() const { return guardBrokenLeft_; }
    double parryRecoveryLeft() const { return parryRecoveryLeft_; }
    // Se pide al motor: una vez leído vuelve a false. Sirve para avisar «parry fallido».
    bool takeParryFailed();
    const DefenseConfig& config() const { return config_; }

private:
    DefenseConfig config_;
    bool blockHeld_ = false;
    double sinceBlockPress_ = 1e9;
    bool perfectArmed_ = false;   // El último toque abrió una ventana perfecta válida
    double sinceParry_ = 1e9;
    bool parryUsed_ = true;       // La pulsación ya desvió un golpe o ya se dio por fallida
    bool parryFailedFlag_ = false;
    double parryRecoveryLeft_ = 0;
    double guardBrokenLeft_ = 0;
    double sinceDodge_ = 1e9;
    WeightClass dodgeWeight_ = WeightClass::Light;
    double counterLeft_ = 0;
    bool counterFromDodge_ = false;
    bool invulnerable_ = false;
    double stanceLeft_ = 0;
};

} // namespace forge
