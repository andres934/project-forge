#include "Test.h"

#include "forge/GroundFeet.h"

#include <algorithm>
#include <cmath>

using namespace forge;

namespace {
double gap(const RigPoint& a, const RigPoint& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
const RigPoint kSole{15, 0, 0};  // Talón justo en el suelo
// Cuesta de grados que sube hacia delante, con su punto de altura 0 bajo la cadera.
GroundSpot slope(double degrees, double x) {
    const double a = degrees * 3.14159265358979 / 180;
    return {true, {x, 0, std::tan(a) * x}, {-std::sin(a), 0, std::cos(a)}};
}
} // namespace

TEST_CASE("Pies en cuesta: en llano, sin suelo o sin peso no cambia nada") {
    const RigPoint ankle{20, -12, 8}, ball{35, -12, 1};
    for (const GroundSpot& spot : {GroundSpot{true, {30, -12, 0}, {0, 0, 1}}, GroundSpot{}}) {
        const GroundedFoot foot = groundFoot(ankle, ball, kSole, spot, 1);
        CHECK(gap(foot.ankle, ankle) < 1e-9 && foot.degrees == 0 && foot.rise == 0);
    }
    CHECK(gap(groundFoot(ankle, ball, kSole, slope(25, 30), 0).ankle, ankle) == 0);
}

TEST_CASE("Pies en cuesta: la suela sigue el suelo y el pie conserva su altura sobre él") {
    for (const double degrees : {-34.0, -15.0, 15.0, 34.0}) {
        const double a = degrees * 3.14159265358979 / 180;
        for (const double lifted : {0.0, 9.0}) {
            // El suelo se midió 6 cm más atrás de donde está ahora el pie: no importa.
            const RigPoint ankle{20, -12, 8 + lifted}, ball{35, -12, 1 + lifted};
            const GroundedFoot foot = groundFoot(ankle, ball, kSole, slope(degrees, 29), 1);
            CHECK(std::abs(foot.rise - std::clamp(std::tan(a) * 35, -40.0, 40.0)) < 0.01);
            CHECK(std::abs(gap(foot.ankle, {35, -12, ball.z + foot.rise}) - gap(ankle, ball)) < 1e-9);
            // El tobillo queda igual de lejos del plano que en llano.
            const double above = (foot.ankle.z - ball.z - foot.rise) * std::cos(a) - (foot.ankle.x - 35) * std::sin(a);
            CHECK(std::abs(above - 7) < 0.01);
        }
    }
    // Cuesta de lado: el pie se ladea hacia fuera, no adelante.
    const GroundedFoot side = groundFoot({20, -12, 8}, {35, -12, 1}, kSole, {true, {35, -12, 0}, {0, -0.5, 0.866}}, 1);
    CHECK(std::abs(side.degrees - 30) < 0.1 && std::abs(side.ankle.x - 20) < 0.01 && side.ankle.y < -12 - 3);
}

TEST_CASE("Pies en cuesta: con medio peso el pie se adapta a medias y nunca se pasa del máximo") {
    const auto foot = [](double x, double degrees, double weight) { return groundFoot({x - 15, 0, 8}, {x, 0, 1}, kSole, slope(degrees, x), weight); };
    CHECK(foot(-20, 25, 1).rise < -9);
    CHECK(std::abs(foot(30, 25, 0.5).rise - foot(30, 25, 1).rise / 2) < 1e-9);
    CHECK(foot(-80, 40, 1).rise == -40);
}

TEST_CASE("Pies en cuesta: seguir el suelo no se retrasa en una cuesta lisa y suaviza un escalón") {
    // El pie avanza 12 cm en un fotograma por una cuesta de 34 grados.
    const GroundSpot moved = followGround(slope(34, 20), slope(34, 32), 0.2);
    CHECK(gap(moved.at, slope(34, 32).at) < 1e-9);
    CHECK(gap(moved.normal, slope(34, 32).normal) < 1e-9);
    const GroundSpot step = followGround({true, {0, 0, 0}, {0, 0, 1}}, {true, {5, 0, 20}, {0, 0, 1}}, 0.25);
    CHECK(std::abs(step.at.z - 5) < 1e-9);
    CHECK(!followGround(slope(10, 0), GroundSpot{}, 0.2).found);
    CHECK(std::abs(followGround(GroundSpot{}, {true, {0, 0, 7}, {0, 0, 1}}, 0.2).at.z - 7) < 1e-9);
}

TEST_CASE("Pies en el suelo: ni la suela ni la puntera se hunden, y una patada va como en la animación") {
    const GroundSpot floor{true, {0, 0, 0}, {0, 0, 1}};
    CHECK(std::abs(groundFoot({20, 0, 6}, {35, 0, -0.75}, kSole, floor, 1).rise - 1.5) < 1e-9);
    // Al caer de talón con la punta arriba, manda el talón.
    CHECK(std::abs(groundFoot({20, 0, 5}, {34, 0, 2}, {14, 0, -3.5}, floor, 1).rise - 3.5) < 1e-9);
    // Talón arriba con los dedos rectos: se doblan hasta que la punta toca el suelo.
    const double a = 40 * 3.14159265358979 / 180, size = 6;
    const RigPoint ball{35, 0, 0.75}, tip{35 + size * std::cos(a), 0, 0.75 - size * std::sin(a)};
    const double bend = toeBend(ball, tip) * 3.14159265358979 / 180;
    CHECK(std::abs(0.75 + size * std::sin(bend - a)) < 1e-6);
    CHECK(toeBend(ball, {41, 0, 0}) < 1);
    CHECK(toeBend({35, 0, 20}, {39, 0, 15}) == 0);
    // Patada a 90 cm de alto en plena cuesta.
    const GroundedFoot kick = groundFoot({60, 0, 92}, {70, 0, 90}, {56, 0, 85}, slope(34, 70), 1);
    CHECK(kick.rise == 0 && kick.degrees == 0);
}

TEST_CASE("Pies en cuesta: la cadera baja lo justo para que la pierna estirada llegue") {
    CHECK(hipReach({0, 0, 90}, {0, 0, 8}, 84) == 0);
    const double drop = hipReach({0, 0, 90}, {-40, 0, -5}, 84);
    CHECK(drop < 0 && std::abs(std::hypot(40.0, 90 + drop + 5) - 84) < 1e-9);
    CHECK(hipReach({0, 0, 90}, {-90, 0, 0}, 84) == 0);
}

TEST_CASE("Deslizarse en cuesta: tumbado con el suelo, pies y manos quedan como en llano") {
    for (const double degrees : {-40.0, -20.0, 20.0, 40.0}) {
        const GroundSpot ground = slope(degrees, 0);
        const GroundLean lean = leanOnGround(ground.normal, 1, 45);
        CHECK(std::abs(lean.degrees - std::abs(degrees)) < 1e-6);
        for (const double x : {-60.0, 57.0}) {  // Suelo bajo la mano de atrás y bajo el pie estirado
            const GroundSpot seen = seenFrom(lean, slope(degrees, x));
            CHECK(std::abs(seen.at.z) < 1e-6 && std::abs(seen.normal.z - 1) < 1e-6);
            const RigPoint ankle{60, -8, 9}, ball{74, -8, 2};
            CHECK(gap(groundFoot(ankle, ball, kSole, seen, 1).ankle, ankle) < 1e-6);
        }
    }
    // A medio tumbar, los pies ponen lo que falta; en llano o sin peso no hay giro.
    CHECK(std::abs(leanOnGround(slope(30, 0).normal, 0.5, 45).degrees - 15) < 1e-6);
    CHECK(leanOnGround({0, 0, 1}, 1, 45).degrees == 0 && leanOnGround(slope(30, 0).normal, 0, 45).degrees == 0);
    CHECK(leanOnGround(slope(60, 0).normal, 1, 45).degrees == 45);
}
