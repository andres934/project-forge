// La guardia se ajusta al casco (Paola, 24 dic): al bloquear, los antebrazos y los puños se apartan de lo que ocupe lo que se
// lleve en la cabeza, y sin nada, de la cabeza. El volumen se mide de la propia malla de la pieza, así que un casco nuevo
// funciona sin tocar nada aquí. En cm y en el espacio de la cabeza en la pose de referencia: x delante, y izquierda, z arriba.
// Cifras PROVISIONALES.
#pragma once

#include "forge/BossRig.h"
#include "forge/Export.h"
#include "forge/Gear.h"

#include <array>

namespace forge {

// Hasta dónde llega la cabeza por altura y dirección, desde un eje vertical que pasa por su centro.
struct HeadShape {
    static constexpr int kRows = 24, kAround = 24;
    static constexpr double kBottom = 148, kStep = 2, kAxis = 2.8;  // Altura de la primera fila, entre filas y eje (x)
    std::array<std::array<double, kAround>, kRows> reach{};
    // 0 por encima y por debajo de la cabeza. angle en radianes: 0 delante, positivo hacia la izquierda.
    FORGECORE_API double at(double z, double angle) const;
};
FORGECORE_API HeadShape bareHeadShape();
FORGECORE_API HeadShape headShape(ArmourStyle style);  // La cabeza con la pieza de ese peso puesta

// Grosor (radio) de los brazales de ese peso donde se cruzan los antebrazos; 0 si no llegan hasta ahí.
FORGECORE_API double armThickness(ArmourStyle style);

struct GuardFitConfig {
    double fist = 5.5;       // Grosor (radio) del puño y del antebrazo con guantelete y brazal
    double forearm = 7;
    double thumb = 2;        // Grosor del pulgar en su última articulación: cruzado el brazo, es lo que más se acerca a la cara
    double gap = 0.6;        // Aire que queda entre el brazo y el casco
    double sideAngle = 55;   // Hacia dónde se aparta el brazo: 0 = delante, 90 = a su lado
    double maxMove = 24;     // cm que se aparta como mucho
    double cross = 5.5;      // Grosor de cada antebrazo donde se cruzan los dos, con el guantelete y sin brazal grueso
    double bracer = 0;       // El de los brazales que se llevan (armThickness), si es mayor
    double bracerShare = 0.9; // Cuánto de lo que pasan de cross separa los brazos: se cruzan donde el brazal empieza y solo lo roza el borde
    // La X de Cuerpo endurecido, en espejo (Paola, 24 dic): grados que suben los antebrazos y dónde van los codos
    // (cm a su lado y altura).
    double crossAngle = 43;
    double crossElbowSide = 16;
    double crossElbow = 151;
};

struct GuardArm {
    RigPoint shoulder, elbow, wrist, knuckles;
    RigPoint thumb{};  // Última articulación del pulgar. Sin poner, no cuenta
};
// Lo que falta (negativo) o sobra para que el brazo no toque la cabeza.
FORGECORE_API double guardClearance(const HeadShape& head, const GuardArm& arm, const GuardFitConfig& cfg = {});
// El mismo brazo apartado lo justo, sin cambiar el largo de los huesos. left: el izquierdo. Un brazo cruzado por delante de la
// cara se aparta sobre todo hacia delante y abajo: de lado tendría que atravesarla.
FORGECORE_API GuardArm fitGuard(const HeadShape& head, const GuardArm& arm, bool left, const GuardFitConfig& cfg = {});

struct GuardPair {
    GuardArm left, right;
};
// cm entre los ejes de los dos antebrazos, contando los puños.
FORGECORE_API double armGap(const GuardArm& a, const GuardArm& b);
// Codo para esa muñeca con esas larguras, doblado hacia donde esté hint.
FORGECORE_API RigPoint elbowToward(const RigPoint& shoulder, const RigPoint& wrist, double upper, double fore, const RigPoint& hint);
// Los dos brazos a la vez. Cruzados, forman una X en espejo delante de la cara: uno pegado a la cabeza o al casco y el otro por
// delante, a la distancia justa para que no se toquen.
FORGECORE_API GuardPair fitGuards(const HeadShape& head, const GuardPair& arms, const GuardFitConfig& cfg = {});

} // namespace forge
