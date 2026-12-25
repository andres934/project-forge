// Recorrido del esquive a ras de suelo (Paola, 25 dic): el cuerpo se desliza por debajo del golpe. Vale para cualquier arma.
// Sin enemigo fijado es una recta. Con uno fijado, el esquive trabaja para el combate:
//  - de lado, rodea al enemigo sin dejar de mirarlo y acaba a distancia de golpe, no a cinco metros;
//  - hacia él, no choca: pasa rozándolo y acaba detrás, vuelto hacia él;
//  - hacia atrás, se aleja toda la distancia sin perderlo de vista.
// Coordenadas del plano del suelo como en Unreal: x delante, y a la derecha; ángulos en radianes. Cifras PROVISIONALES.
#pragma once

#include "forge/Export.h"

namespace forge {

struct Flat {
    double x = 0, y = 0;
};

enum class SlideSide { Forward, Back, Left, Right };  // Respecto a donde mira el cuerpo al salir

struct DodgeConfig {
    double nearEnd = 230;    // cm al centro del enemigo a los que se acaba si se empezó más cerca (alcance del primer golpe)
    double orbitMax = 100;   // Grados que se rodea como mucho en un esquive de lado
    double passGap = 25;     // cm entre los dos cuerpos al cruzarse
    double early = 0.4;      // 0 = velocidad constante; más, sale más deprisa y llega frenando
    double turnFrom = 0.55;  // Fracción del recorrido en la que, tras cruzar, empieza a volverse hacia el enemigo
};

// Se fija al empezar y se recorre con u de 0 a 1.
class FORGECORE_API DodgePath {
public:
    DodgePath() = default;
    // want: hacia dónde se pide; facing: hacia dónde mira y seguirá mirando.
    static DodgePath straight(Flat want, double distance, double facing, const DodgeConfig& cfg = {});
    // target: del jugador al enemigo fijado; bodies: suma de los radios de los dos; hint: lado por el que cruzar si se va
    // recto hacia él (positivo, por la derecha).
    static DodgePath locked(Flat want, double distance, Flat target, double bodies, double hint, const DodgeConfig& cfg = {});

    Flat at(double u) const;         // cm desde el punto de salida
    double facing(double u) const;   // Hacia dónde mira el cuerpo
    SlideSide side() const { return side_; }
    double length() const { return length_; }

private:
    enum class Shape { Line, Orbit, Pass };
    double pace(double u) const;

    DodgeConfig cfg_;
    Shape shape_ = Shape::Line;
    SlideSide side_ = SlideSide::Back;
    Flat direction_{1, 0};
    Flat target_;
    bool watch_ = false;  // Mira al enemigo todo el camino
    double length_ = 0;
    double facing_ = 0;
    double angle_ = 0;    // Orbit: radianes que rodea, con signo (positivo: hacia la derecha del jugador)
    double from_ = 0, to_ = 0;  // Orbit: radio al empezar y al acabar
};

} // namespace forge
