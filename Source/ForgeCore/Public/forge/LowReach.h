// Golpes a enemigos bajos (Paola, 23 dic): las animaciones apuntan a la cara y al estómago de alguien de tu altura, así que
// contra una larva o un lobo el cuerpo se agacha y se inclina y el puño baja hasta ellos. El hitbox va pegado al puño y
// baja con él, sin cambiar de tamaño. Contra enemigos altos no cambia nada. En cm, z = 0 en tus pies, x hacia delante.
// Cifras PROVISIONALES.
#pragma once

#include "forge/BossRig.h"
#include "forge/Export.h"

namespace forge {

struct LowReachConfig {
    double lowTop = 115;      // Más alto que esto (parte de arriba del enemigo) no es bajo
    double usualFist = 135;   // Altura normal del puño
    double aimShare = 0.68;   // A qué parte de su altura se apunta
    double dropShare = 0.36;  // De lo que hay que bajar, cuánto pone flexionar las rodillas…
    double dropMax = 32;      // …como mucho, cm
    double bendPerCm = 0.42;  // Grados de inclinación del torso por cm que hay que bajar
    double bendMax = 38;
};

struct LowReach {
    bool active = false;
    double aim = 0;   // Altura a la que va el puño
    double drop = 0;  // cm que baja la pelvis
    double bend = 0;  // Grados que se inclina el torso
};
// bottom y top: pies y parte de arriba del enemigo respecto a tus pies (en cuesta o en el aire cambian).
FORGECORE_API LowReach lowReach(double bottom, double top, const LowReachConfig& cfg = {});

// Grados que hay que girar el brazo en vertical para que la mano acabe a la altura aim. Solo baja el brazo que va
// estirado hacia delante (reach 0–1 desde el hombro, medido en la animación): el de la guardia se queda donde está.
FORGECORE_API double armPitch(const RigPoint& shoulder, const RigPoint& hand, double reach, double aim, double maxDegrees = 75);

// Rodilla al bajar la cadera con el pie quieto: misma largura de muslo y pantorrilla, doblando hacia donde ya doblaba.
FORGECORE_API RigPoint bentKnee(const RigPoint& hip, const RigPoint& knee, const RigPoint& foot, const RigPoint& newHip);

} // namespace forge
