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
    double shiftShare = 0.35; // cm que la cadera avanza por cada cm que baja: el paso se alarga hacia el enemigo
    double hipMin = 56;       // La cadera nunca queda más baja: si el golpe ya venía agachado, baja menos
};

struct LowReach {
    bool active = false;
    double aim = 0;   // Altura a la que va el puño
    double drop = 0;  // cm que baja la pelvis
    double bend = 0;  // Grados que se inclina el torso
    double shift = 0; // cm que avanza la pelvis
    double hipMin = 0;
};
// bottom y top: pies y parte de arriba del enemigo respecto a tus pies (en cuesta o en el aire cambian).
FORGECORE_API LowReach lowReach(double bottom, double top, const LowReachConfig& cfg = {});

// Lo que baja la pelvis en esta postura (hip: su altura en la animación) sin pasar de hipMin.
FORGECORE_API double hipDrop(const LowReach& low, double hip);

// A dónde va la mano que golpea: a la altura aim y tan adelante como en la animación (reachX), si el brazo da para ello.
// Solo se lleva el brazo que va estirado hacia delante (reach 0–1 desde el hombro, medido en la animación): el de la
// guardia se queda donde está. armLength: del hombro a la muñeca con el codo recto.
FORGECORE_API RigPoint lowHand(const RigPoint& shoulder, const RigPoint& hand, double reach, double reachX, double aim, double armLength);

// Rodilla o codo al mover los extremos: mismas larguras, doblando hacia donde ya doblaba.
FORGECORE_API RigPoint bentJoint(const RigPoint& root, const RigPoint& joint, const RigPoint& end, const RigPoint& newRoot, const RigPoint& newEnd);

} // namespace forge
