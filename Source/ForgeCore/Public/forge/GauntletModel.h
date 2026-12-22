// Modelo del guantelete «Articulado» (Paola, 22 dic): láminas de la muñeca a los dedos y puño acampanado. Hecho por
// código a la medida de la mano: recibe dónde están las articulaciones y devuelve una malla rígida por hueso, como una
// armadura de verdad, así que sirve para cualquier esqueleto y para las dos manos.
// El motor solo cuelga cada pieza de su hueso; así se dibuja y se prueba también fuera (Core/tools/forge_gauntlet.cpp).
// Las variantes de la misma base cambian GauntletStyle y los colores, no la silueta. Medidas en cm, PROVISIONALES.
#pragma once

#include "forge/Export.h"

#include <array>
#include <cstddef>
#include <vector>

namespace forge {

struct ModelPoint {
    double x = 0, y = 0, z = 0;
};

// Articulaciones en un mismo espacio cualquiera, con la mano relajada (dedos algo doblados hacia la palma).
struct HandJoints {
    ModelPoint elbow, wrist;
    std::array<std::array<ModelPoint, 3>, 4> fingers{};  // Índice, corazón, anular y meñique; del nudillo a la punta
    std::array<ModelPoint, 3> thumb{};
};

// Huesos de los que cuelga: antebrazo, mano, tres por dedo (índice a meñique) y tres del pulgar.
inline constexpr int kGauntletForearm = 0;
inline constexpr int kGauntletHand = 1;
inline constexpr int kGauntletThumb = 14;
inline constexpr int kGauntletBones = 17;
inline constexpr int gauntletFingerBone(int finger, int joint) { return 2 + finger * 3 + joint; }

enum class GauntletPaint { Metal, Trim };  // Láminas; remaches, nudillera y reborde

struct GauntletPiece {
    int bone = kGauntletHand;
    GauntletPaint paint = GauntletPaint::Metal;
    std::vector<ModelPoint> vertices;  // En el espacio de las articulaciones
    std::vector<ModelPoint> normals;
    std::vector<double> wear;          // 0 hueco oscuro … 1 canto gastado y brillante
    std::vector<int> triangles;        // De tres en tres; (b-a)×(c-a) apunta hacia fuera
};

struct GauntletStyle {
    double clearance = 0.35;    // Hueco entre la piel y el metal
    double thickness = 0.22;
    double fingerRadius = 0.95; // Grosor de los dedos, sin guantelete
    double handHeight = 1.55;   // De los huesos de la mano al dorso
    double wristWidth = 3.0, wristHeight = 2.4;  // Medio ancho y medio alto del brazo en la muñeca
    double cuffLength = 14.5;
    double cuffFlare = 3.0;     // Cuánto se abre el puño al final
    int handLames = 3;          // Láminas del dorso
    double knuckleBump = 0.45;  // Relieve de cada nudillo
    bool rivets = true;
};

FORGECORE_API std::vector<GauntletPiece> buildArticulatedGauntlet(const HandJoints& hand, const GauntletStyle& style = {});

} // namespace forge
