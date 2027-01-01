// Puesta en escena del combate (Paola, 24 dic: que se sienta como el combate de un anime). Decide cuánto se para el tiempo en
// cada golpe, cuándo va el mundo a cámara lenta, qué hace la cámara y cuándo salta el fotograma de impacto.
// La regla que lo ordena todo es el contraste: los golpes normales apenas se detienen para que el combo corra, y lo
// grande se reserva a tres momentos (el último golpe del combo, romper la guardia y el remate). Si todo es especial, nada lo es.
// No cambia impacto ni alcance. El remate sí tiene tiempos propios y un daño mínimo. Cifras PROVISIONALES.
#pragma once

#include "forge/Combat.h"
#include "forge/Export.h"

#include <vector>

namespace forge {

enum class Beat {
    Tap,       // Golpe normal del combo
    Accent,    // Último golpe del combo, cargado y habilidades pesadas
    Counter,   // Contraataque tras parry o esquive perfecto: al mundo le vuelve el color
    Break,     // Rompe la guardia: «ahora»
    Finisher,  // Remate a un enemigo roto
};

struct BeatInput {
    bool finisher = false;
    bool brokeGuard = false;
    double impact = 0;    // De la acción, sin el arma
    int hits = 1;         // Impactos de la acción: las ráfagas no se paran en cada puño
    bool channel = false; // Puños de la Ráfaga
    bool counter = false; // Contraataque tras parry o esquive perfecto
    bool closing = false; // Cierre de algo largo: remate de la Ráfaga, último golpe de la definitiva o carga completa
    bool crowd = false;   // Enemigo corriente con más enemigos peleando: romperlo no frena el mundo
    bool killed = false;  // Lo ha matado
};

// Posición de la cámara respecto a la de siempre.
struct CameraPose {
    double dolly = 0;  // cm que se acerca (negativo: se aleja)
    double roll = 0;   // grados que se ladea
};

struct CameraKey {
    double t = 0;  // s reales
    CameraPose pose;
};

struct Staging {
    double freeze = 0;        // s reales con atacante y golpeado parados (0: la micro-pausa de la propia acción)
    double slowScale = 1;     // Velocidad del mundo al empezar la cámara lenta (1 = sin ella)
    double slowSeconds = 0;   // s reales hasta volver a la velocidad normal
    double impactFrame = 0;   // s reales de fotograma de impacto (0 = sin él)
    double throwSpeed = 0;    // cm/s: sale despedido
    double throwLift = 0;     // cm/s hacia arriba
    int ghosts = 0;           // Siluetas que deja el latigazo
    std::vector<CameraKey> camera;
};

struct DramaConfig {
    double accentImpact = 30;     // Impacto desde el que un golpe es acento
    double accentFreeze = 0.11;
    // Entre los acentos manda la fuerza: cada punto de impacto de más para un poco más el tiempo y abre más la cámara.
    double accentFreezePerImpact = 0.0025;
    double accentFreezeMax = 0.21;    // Siempre por debajo del remate
    double accentCamera = 0.9;        // Cuánto crece el movimiento de cámara del acento más suave al más fuerte
    double closingImpact = 62;        // Un cierre pesa al menos como un golpe de este impacto…
    double closingSlow = 0.45;        // …y deja un instante de cámara lenta
    double closingSlowSeconds = 0.30;
    double killFreeze = 0.06;         // Matar con un golpe normal también se nota
    double breakFreeze = 0.15;
    double finisherFreeze = 0.24;
    double breakSlow = 0.35;
    double breakSlowSeconds = 0.40;
    double finisherSlow = 0.18;
    double finisherSlowSeconds = 0.75;
    // Esquive perfecto: el mundo se frena y pierde el color; el jugador sigue a su velocidad (menos lo que quite dodgeOwnPace).
    double dodgeSlow = 0.30;
    double dodgeSlowSeconds = 0.55;
    double dodgeOwnPace = 0.85;       // 1 = el jugador no nota el freno; 0 = se frena como todo
    // Parry: el mismo mundo sin color, más corto. El contraataque lo mantiene hasta que llega el puño, y entonces el color vuelve de golpe.
    double parryFreeze = 0.08;
    double parrySlowSeconds = 0.50;
    double counterFreeze = 0.17;
    double counterSlow = 0.40;
    double counterSlowSeconds = 0.42;
    double counterThrow = 240;        // cm/s: el directo empuja...
    double counterLift = 240;         // ...y el gancho levanta
    double counterLeaveFrom = 0.38;   // Fracción de la preparación que pasa agazapado antes de cruzar
    double counterDashSpeed = 3600;   // cm/s como mucho al cruzar
    double impactFrame = 0.085;
    double finisherThrow = 420;
    double finisherLift = 260;
    // Remate de un golpe normal a un enemigo roto: se planta, un instante de calma y sale. Segundos del núcleo.
    double finisherWindup = 0.24;
    double finisherRecovery = 0.46;
    // Daño mínimo del remate (multiplicador, antes del crítico): sea cual sea el golpe que tocaba, siempre pega más que un contraataque,
    // que el último golpe del combo y que la carga completa (Paola, 25 dic).
    double finisherDamage = 1.25;
    // Avance del remate, al compás de FA_A_Remate (fracciones de la preparación): da el paso, se queda clavado cargando y
    // cruza lo que falte en el latigazo. Avanzar durante la quietud haría patinar los pies.
    double finisherStepUntil = 0.30;
    double finisherDashFrom = 0.84;
    double finisherStepSpeed = 350;   // cm/s
    double finisherDashSpeed = 2200;  // cm/s
    double airDash = 60;              // cm que avanza sin enemigo delante un golpe que salta hacia atrás para cargar
    double comboDash = 130;           // cm que cruza como mucho un golpe del combo para llegar al enemigo; más lejos, solo su paso
};

FORGECORE_API Beat beatOf(const BeatInput& in, const DramaConfig& cfg = {});
FORGECORE_API Staging stagingFor(Beat beat, const DramaConfig& cfg = {});
// La misma, medida por la fuerza del golpe y por lo que hay alrededor.
FORGECORE_API Staging stagingFor(const BeatInput& in, const DramaConfig& cfg = {});

FORGECORE_API Staging dodgeStaging(const DramaConfig& cfg = {});
FORGECORE_API Staging parryStaging(const DramaConfig& cfg = {});
// Mientras se prepara el contraataque (windup, s del jugador), el mundo sigue frenado y sin color; si el golpe no llega, vuelve solo.
FORGECORE_API Staging counterHold(double windup, const DramaConfig& cfg = {});
// Velocidad del cruce (cm/s) a left segundos del impacto: agazapado y, de golpe, hasta el enemigo.
FORGECORE_API double counterApproach(double left, double windup, double room, double away, double dt, const DramaConfig& cfg = {});
// Por cuánto hay que acelerar al jugador cuando el mundo va a speed, y cuánto color ha perdido el mundo (0–1).
FORGECORE_API double dodgeOwnSpeed(double speed, const DramaConfig& cfg = {});
FORGECORE_API double dodgeGray(double speed, const DramaConfig& cfg = {});

// El golpe ligero que tocaba, con el tiempo del remate: mismo impacto y alcance, y al menos el daño de finisherDamage.
FORGECORE_API AttackAction finisherAction(const AttackAction& light, const DramaConfig& cfg = {});
// Velocidad del avance del remate (cm/s) a left segundos del impacto: room es lo que falta hasta la distancia del puño, away lo
// deprisa que se aleja el enemigo y dt lo que dura este fotograma. Con backstep, en vez de dar el paso salta esos cm hacia atrás.
FORGECORE_API double finisherApproach(double left, double windup, double room, double away, double dt, const DramaConfig& cfg = {},
                                      double backstep = 0);
// Por cuánto se multiplica el paso de un golpe del combo, de steps cm, para acabar a la distancia del puño.
FORGECORE_API double stepStretch(double room, double steps, const DramaConfig& cfg = {});
// Golpe corto (Puño plantado) a un enemigo recién roto, que recula: lo sigue durante toda la preparación.
FORGECORE_API double chaseSpeed(double left, double room, double away, double dt, const DramaConfig& cfg = {});
// Cámara durante la preparación, de windup s reales: se cierra hacia la espalda. Vuelve sola si el golpe no da.
FORGECORE_API std::vector<CameraKey> windupCamera(bool finisher, double windup);

// Velocidad del mundo a los t segundos reales del impacto: lenta durante la pausa y acelerando hasta 1.
FORGECORE_API double worldSpeed(const Staging& s, double t);

// Recorre una lista de claves partiendo de donde esté la cámara: un golpe a mitad de otro no da saltos.
class FORGECORE_API CameraTrack {
public:
    void play(std::vector<CameraKey> keys);
    const CameraPose& tick(double dt);
    const CameraPose& pose() const { return now_; }
    bool active() const { return !keys_.empty(); }
    void reset();

private:
    std::vector<CameraKey> keys_;
    CameraPose from_;
    CameraPose now_;
    double time_ = 0;
};

} // namespace forge
