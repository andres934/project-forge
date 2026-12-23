// Golpes a enemigos bajos (Paola, 23 dic): las animaciones apuntan a la cara y al estómago de alguien de tu altura, así que
// contra una larva o un lobo el cuerpo se agacha y se inclina y el puño baja hasta ellos. El hitbox va pegado al puño y
// baja con él, sin cambiar de tamaño. Contra enemigos altos solo cambia cuesta abajo, donde cada golpe baja lo que baja el
// enemigo. A uno bajo que está cuesta arriba se le apunta también a su altura, subiendo el brazo si hace falta. En cm, z = 0 en tus pies, x hacia delante.
// Cifras PROVISIONALES.
#pragma once

#include "forge/BossRig.h"
#include "forge/Export.h"

namespace forge {

struct LowReachConfig {
    double lowTop = 115;      // Más alto que esto, de sus pies a su cabeza, no es bajo
    double usualFist = 135;   // Altura normal del puño
    double aimShare = 0.68;   // A qué parte de su altura se apunta
    double armShare = 28;     // cm que baja el brazo solo, sin mover el cuerpo: contra un lobo casi basta con eso
    double dropShare = 0.52;  // De lo que falta por bajar, cuánto pone flexionar las rodillas…
    double dropMax = 32;      // …como mucho, cm
    double bendPerCm = 0.62;  // Grados de inclinación del torso por cm que falta por bajar
    double bendMax = 38;
    double shiftShare = 0.35; // cm que la cadera avanza por cada cm que baja: el paso se alarga hacia el enemigo
    double hipMin = 56;       // La cadera nunca queda más baja: si el golpe ya venía agachado, baja menos
    double hipShare = 0.6;    // …y contra uno menos bajo se queda más arriba: esto por cada cm que no hace falta bajar
    double ankleAngle = 78;   // Grados mínimos entre la espinilla y el pie (del tobillo a la bola) antes de levantar el talón
    // Cuesta abajo, además: con el enemigo downFull cm por debajo se suma todo esto a bendMax y se resta a hipMin.
    double downFull = 60;
    double downBend = 20;
    double downHip = 14;
    // Y te plantas más cerca: esto por cada cm que el enemigo está por debajo, con un tope en cm.
    double downClose = 0.3;
    double downCloseMax = 20;
    // Cuesta arriba: cm que el puño sube como mucho por encima de usualFist para darle a uno bajo que está más alto que tú.
    // 0 = si pasa de lowTop deja de contar como bajo (los lanzados al aire).
    double upMax = 60;
};

struct LowReach {
    bool active = false;
    double aim = 0;   // Altura a la que va el puño (enemigos bajos)
    double lower = 0; // cm que baja cada golpe desde donde iba en la animación (enemigos altos cuesta abajo); 0 = va a aim
    double drop = 0;  // cm que baja la pelvis
    double bend = 0;  // Grados que se inclina el torso
    double shift = 0; // cm que avanza la pelvis
    double hipMin = 0;
    double ankleAngle = 0;
};
// Altura a la que va una mano que en la animación está a esa altura.
FORGECORE_API double handAim(const LowReach& low, double hand);
// bottom y top: pies y parte de arriba del enemigo respecto a tus pies (en cuesta o en el aire cambian).
// aimAt: altura del sitio al que se golpea (la cabeza o el costado de un animal) sobre sus pies, negativa si mira cuesta abajo
// y el morro le queda más bajo que las patas; 0 = aimShare de su altura.
FORGECORE_API LowReach lowReach(double bottom, double top, const LowReachConfig& cfg = {}, double aimAt = 0);

// cm que te acercas de más a un enemigo bajo que está cuesta abajo: con el brazo y el torso ya al límite, es lo que falta para que
// el puño le toque. 0 en llano, cuesta arriba y contra los altos.
FORGECORE_API double lowCloser(double bottom, double top, const LowReachConfig& cfg = {});

// Cuerpo alargado de un animal, respecto a su centro y en el suelo. Todo a 0 = cuerpo normal, de pie.
struct LongBody {
    double nose = 0, tail = 0;  // cm del centro al morro y a la grupa
    double half = 0;            // Medio ancho
    double headZ = 0, flankZ = 0;
    bool active() const { return nose > 0; }
};
// cm que el animal sobresale hacia quien está en (x, y) de su espacio (x = hacia su morro) más que un enemigo normal de
// radio usual: el jugador se planta esa distancia más lejos. De frente a un lobo es medio cuerpo; de costado, nada.
FORGECORE_API double bodyOverhang(const LongBody& body, double x, double y, double usual = 40);
// El mismo cuerpo inclinado con el suelo que pisa (grados, positivo = morro hacia arriba): mirando cuesta abajo el morro baja
// y se adelanta.
FORGECORE_API LongBody tiltedBody(const LongBody& body, double degrees);
// Altura a la que se le golpea desde ahí: la cabeza de frente, el costado o la grupa desde el resto.
FORGECORE_API double bodyAim(const LongBody& body, double x, double y);

// Lo que baja la pelvis en esta postura (hip: su altura en la animación) sin pasar de hipMin.
FORGECORE_API double hipDrop(const LowReach& low, double hip);

// A dónde va la mano que golpea: a la altura aim y tan adelante como en la animación (reachX), si el brazo da para ello.
// Solo se lleva el brazo que va estirado hacia delante (reach 0–1 desde el hombro, medido en la animación): el de la
// guardia se queda donde está. armLength: del hombro a la muñeca con el codo recto.
FORGECORE_API RigPoint lowHand(const RigPoint& shoulder, const RigPoint& hand, double reach, double reachX, double aim, double armLength);

// Rodilla o codo al mover los extremos: mismas larguras, doblando hacia donde ya doblaba.
FORGECORE_API RigPoint bentJoint(const RigPoint& root, const RigPoint& joint, const RigPoint& end, const RigPoint& newRoot, const RigPoint& newEnd);


// Pie apoyado al bajar la cadera: si la espinilla queda más tumbada de lo que da el tobillo, el talón se levanta girando
// sobre la bola del pie, que no se mueve del suelo. minAngle: grados entre la espinilla y la línea del tobillo a la bola.
struct FootLift {
    double degrees = 0;  // Cuánto se levanta el talón, alrededor de axis
    RigPoint axis{0, 1, 0};
    RigPoint ankle;
};
FORGECORE_API FootLift footLift(const RigPoint& hip, const RigPoint& knee, const RigPoint& ankle, const RigPoint& ball, const RigPoint& newHip, double minAngle);

} // namespace forge
