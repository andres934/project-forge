// Vida del pueblo (Paola, 23 dic): gallinas que picotean y dan pasos cortos, sonidos de ambiente que no se repiten a
// compás y la jornada de los vecinos con oficio. Es puro aspecto. Cifras PROVISIONALES.
#pragma once

#include "forge/Export.h"
#include "forge/Random.h"
#include "forge/Villagers.h"

#include <cstdint>
#include <string>
#include <vector>

namespace forge {

// ---- Gallinas ----
struct HenConfig {
    double roam = 0.7;                             // Hasta dónde se aleja de su sitio (m)
    double speed = 0.35;                           // m/s
    double stepMin = 0.12, stepMax = 0.45;         // Lo que anda de una vez (m)
    double pauseMin = 0.5, pauseMax = 2.4;         // Quieta entre una cosa y otra (s)
    double peckChance = 0.6;                       // Al parar, picotea o anda
    double peckSeconds = 0.38;                     // Lo que dura un picotazo
    double turnSpeed = 5.0;                        // Giro (rad/s)
};

class FORGECORE_API Hen {
public:
    Hen(std::uint64_t seed, const HenConfig& config);
    void update(double seconds);

    double x() const { return x_; }        // Desde su sitio (m)
    double y() const { return y_; }
    double yaw() const { return yaw_; }    // Radianes
    double neck() const;                   // 0 = cabeza arriba, 1 = pico en el suelo
    double stride() const;                 // -1..1: patas; 0 si está quieta
    bool walking() const { return state_ == State::Walk; }

private:
    enum class State { Idle, Peck, Turn, Walk };
    void choose();
    double pick(double min, double max) { return min + (max - min) * rng_.unit(); }

    HenConfig config_;
    Random rng_;
    State state_ = State::Idle;
    double x_ = 0, y_ = 0, yaw_ = 0, wanted_ = 0;
    double left_ = 0, length_ = 1, walked_ = 0;
    int pecks_ = 0;
};

// ---- Sonidos de ambiente ----
// Avisa de cuándo toca sonar: la espera cambia cada vez, para que no se note un compás.
class FORGECORE_API AmbientClock {
public:
    AmbientClock(std::uint64_t seed, double minGap, double maxGap);
    bool update(double seconds);  // Cierto el instante en que toca
private:
    Random rng_;
    double min_, max_, left_;
};

// ---- Trabajo de los vecinos ----
enum class WorkTool { Hammer, Saw };

struct WorkDef {
    VillagerRole role = VillagerRole::Smith;
    WorkTool tool = WorkTool::Hammer;
    std::string sound;             // Suena en cada contacto
    std::vector<double> contacts;  // Fracción de la animación en la que toca la pieza
    int seriesMin = 4, seriesMax = 7;      // Pasadas de la animación antes de descansar
    double restMin = 2.0, restMax = 4.5;   // Descanso entre series (s)
};
// Nulo si ese vecino no tiene un trabajo que se vea.
FORGECORE_API const WorkDef* villagerWork(VillagerRole role);

enum class WorkState { Attending, Going, Working, Resting, Returning };

// Va a su sitio de trabajo cuando lleva un rato tranquilo, trabaja a series y vuelve en cuanto alguien se acerca.
class FORGECORE_API WorkRoutine {
public:
    WorkRoutine(const WorkDef& def, std::uint64_t seed, double calmSeconds, double cycleSeconds);
    // disturbed: hay alguien cerca o está hablando. arrived: ya está donde quería ir.
    // Devuelve cuántas veces ha tocado la pieza la herramienta en este paso.
    int update(double seconds, bool disturbed, bool arrived);

    WorkState state() const { return state_; }
    double cycleTime() const { return time_; }  // Dentro de la animación (s)
    bool atWorkSpot() const { return state_ == WorkState::Going || state_ == WorkState::Working || state_ == WorkState::Resting; }

private:
    void startSeries();
    WorkDef def_;
    Random rng_;
    WorkState state_ = WorkState::Attending;
    double calmNeeded_, cycle_, calm_ = 0, time_ = 0, rest_ = 0;
    int left_ = 0;
};

} // namespace forge
