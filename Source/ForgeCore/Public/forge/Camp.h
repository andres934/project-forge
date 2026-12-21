// Campamentos y zonas de reaparición (GDD 5.1, hito 8). Cada tipo de enemigo vive en su zona del mapa; cuando
// el grupo pierde miembros, se vuelve a ocupar tras un tiempo de juego jugado, con el jugador lejos y sin que
// lo vea. Las zonas por oleadas (larvas de anomalía) duermen hasta que el jugador se acerca y entonces sacan
// varias oleadas seguidas; al acabar la última descansan y se rearman. Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Export.h"

#include <cstdint>

namespace forge {

struct CampConfig {
    int members = 4;                  // Enemigos por grupo (o por oleada)
    double respawnSeconds = 120;      // s de juego jugado desde la primera baja hasta poder reocuparse
    double minPlayerDistance = 3000;  // cm: el jugador tiene que estar al menos así de lejos
    // Oleadas: 1 = campamento normal (empieza ocupado). Más de 1 = duerme hasta que el jugador entra en
    // activationRadius y entonces saca una oleada tras otra, con waveDelay s entre el final de una y la siguiente.
    int waves = 1;
    double waveDelay = 6;
    double activationRadius = 2500;   // cm
};

enum class CampEvent : std::uint8_t {
    None,
    RespawnDead,  // Volver a poner en su puesto a los miembros caídos (nunca a la vista)
    SpawnWave,    // Sacar una oleada completa (zonas por oleadas)
};

class FORGECORE_API SpawnCamp {
public:
    explicit SpawnCamp(CampConfig config = {});

    // Avanza el tiempo de juego. playerDistance en cm desde el centro del campamento; campVisible = el jugador
    // ve el campamento ahora mismo. Devuelve qué tiene que hacer el motor (y ya cuenta a los nuevos como vivos).
    CampEvent tick(double dt, double playerDistance, bool campVisible);
    // Un miembro ha caído.
    void memberDied();
    // Panel de pruebas: todo el campamento vuelve a estar como al empezar.
    void reset();

    const CampConfig& config() const { return config_; }
    int alive() const { return alive_; }
    bool wavesMode() const { return config_.waves > 1; }
    int wave() const { return wave_; }              // Oleada en curso (0 = dormido)
    bool resting() const { return resting_; }       // Oleadas: terminadas, esperando para rearmarse
    double respawnLeft() const;                     // s que faltan para poder reocuparse (0 si nada pendiente)

private:
    CampConfig config_;
    int alive_ = 0;
    int wave_ = 0;
    bool resting_ = false;
    bool pending_ = false;      // Hay bajas esperando reaparición (o descanso tras las oleadas)
    double sincePending_ = 0;   // s de juego desde la primera baja
    double waveWait_ = 0;
};

} // namespace forge
