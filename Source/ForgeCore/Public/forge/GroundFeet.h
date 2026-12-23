// Pies en cuesta (Paola, 23 dic): las animaciones propias están hechas para suelo llano y en los golpes sus piernas mandan
// sobre el ajuste de pies del maniquí. Con el suelo medido bajo cada pie, la suela sigue la inclinación, la pierna se dobla o
// se estira y la cadera baja hasta que el pie de abajo llega. En llano no cambia nada. En cm, z = 0 en el suelo de la animación.
#pragma once

#include "forge/BossRig.h"
#include "forge/Export.h"

namespace forge {

struct GroundSpot {
    bool found = false;  // false: borde o vacío; el pie se queda como en la animación
    RigPoint at;         // Punto del suelo, cerca del pie
    RigPoint normal{0, 0, 1};
};
struct GroundFeetConfig {
    double climbMax = 30;  // cm que se sube o se baja un pie como mucho
    double tiltMax = 40;   // Grados que se inclina la suela
    double hipMax = 24;    // cm que baja la cadera
};
struct GroundedFoot {
    RigPoint ankle;
    RigPoint axis{1, 0, 0};  // Giro de todo el pie, por la regla de la mano derecha
    double degrees = 0;
    double rise = 0;         // cm que sube (o baja, negativo) la bola del pie
};
// El pie conserva su altura sobre el suelo: el que la animación levanta sigue levantado. weight 0–1.
FORGECORE_API GroundedFoot groundFoot(const RigPoint& ankle, const RigPoint& ball, const GroundSpot& spot, double weight, const GroundFeetConfig& cfg = {});
// Cuánto se mueve la cadera en vertical (0 o negativo) para que llegue el pie que queda más abajo.
FORGECORE_API double groundHip(const GroundedFoot& left, const GroundedFoot& right, const GroundFeetConfig& cfg = {});

} // namespace forge
