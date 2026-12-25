// Pies en el suelo (Paola, 23 dic): las animaciones están hechas para suelo llano. Con el suelo medido bajo cada pie, la suela
// sigue la inclinación, la pierna se dobla o se estira y la cadera baja lo justo para que el pie de abajo llegue. En llano solo evita que
// la suela o la puntera se metan en el suelo. En cm, z = 0 en el suelo de la animación.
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
    double climbMax = 40;     // cm que se sube o se baja un pie como mucho
    double tiltMax = 40;      // Grados que se inclina la suela
    double hipMax = 32;       // cm que baja la cadera
    double liftFrom = 25;     // Un pie levantado más de esto deja de seguir el suelo poco a poco...
    double liftTo = 60;       // ...y desde aquí (patadas) va como en la animación
    double soleHeight = 0.75; // De la suela al hueso de la bola del pie
};
struct GroundedFoot {
    RigPoint ankle;
    RigPoint axis{1, 0, 0};  // Giro de todo el pie, por la regla de la mano derecha
    double degrees = 0;
    double rise = 0;         // cm que sube (o baja, negativo) la bola del pie
};
// El pie conserva su altura sobre el suelo: el que la animación levanta sigue levantado. heel es la suela bajo el talón: si
// ella o la bola están bajo el suelo de la animación, el pie sube hasta pisar. weight 0–1.
FORGECORE_API GroundedFoot groundFoot(const RigPoint& ankle, const RigPoint& ball, const RigPoint& heel, const GroundSpot& spot, double weight,
                                      const GroundFeetConfig& cfg = {});
// Suaviza el suelo de un fotograma a otro (step 0–1) comparando los dos planos en el mismo punto: en una cuesta lisa no hay
// retraso por mucho que corra el pie, y un escalón se sube poco a poco.
FORGECORE_API GroundSpot followGround(const GroundSpot& before, const GroundSpot& now, double step);
// Grados que se doblan los dedos hacia arriba para que la puntera no se hunda al despegar el talón. Alturas de la animación.
FORGECORE_API double toeBend(const RigPoint& ball, const RigPoint& tip, const GroundFeetConfig& cfg = {});
// Cuánto tiene que bajar la cadera (0 o negativo) para que una pierna de ese largo alcance el tobillo. Solo lo justo: si bajara
// todo lo que baja el pie de atrás, cuesta arriba la rodilla de delante acabaría en el suelo.
FORGECORE_API double hipReach(const RigPoint& hip, const RigPoint& ankle, double leg);

// Deslizándose a ras de suelo, el cuerpo entero se tumba con la cuesta: si no, la mano que roza el suelo o el pie estirado se
// meten en él. Los pies se ajustan antes, con el suelo visto desde el cuerpo ya tumbado (seenFrom), y luego gira todo junto.
struct GroundLean {
    RigPoint axis{1, 0, 0};  // Por la regla de la mano derecha, alrededor del punto del suelo bajo el cuerpo
    double degrees = 0;
};
FORGECORE_API GroundLean leanOnGround(const RigPoint& normal, double weight, double most);
FORGECORE_API GroundSpot seenFrom(const GroundLean& lean, const GroundSpot& spot);

} // namespace forge
