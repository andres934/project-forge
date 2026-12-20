// Puerta genérica que se abre y se cierra al interactuar (tecla E en el juego).
// Primera pieza de interacción con el mundo: la usa la entrada de la grieta de anomalía y servirá
// para cualquier puerta (casas, mazmorras, puerta del jefe). Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Export.h"

namespace forge {

struct DoorConfig {
    double openSeconds = 0.8;       // Lo que tarda en abrirse o cerrarse del todo
    double autoCloseSeconds = 0.0;  // Abierta del todo, se cierra sola tras este tiempo (0 = nunca)
    bool startsOpen = false;
};

enum class DoorState { Closed, Opening, Open, Closing };

class FORGECORE_API Door {
public:
    explicit Door(const DoorConfig& config = {});

    // Pulsar E: abre si está cerrada o cerrándose, cierra si está abierta o abriéndose
    // (a mitad de recorrido se da la vuelta desde donde esté).
    void interact();
    void open();
    void close();
    void update(double dt);

    DoorState state() const { return state_; }
    // 0 = cerrada, 1 = abierta del todo.
    double openFraction() const { return fraction_; }
    // Se puede pasar cuando está abierta lo suficiente (más de la mitad).
    bool passable() const { return fraction_ > 0.5; }
    bool isOpenOrOpening() const { return state_ == DoorState::Open || state_ == DoorState::Opening; }

private:
    DoorConfig config_;
    DoorState state_ = DoorState::Closed;
    double fraction_ = 0.0;
    double openTime_ = 0.0;  // Tiempo abierta del todo (para el cierre automático)
};

}  // namespace forge
