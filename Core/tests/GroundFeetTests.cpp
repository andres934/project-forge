#include "Test.h"

#include "forge/GroundFeet.h"

#include <algorithm>
#include <cmath>

using namespace forge;

namespace {
double gap(const RigPoint& a, const RigPoint& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
// Cuesta de grados que sube hacia delante, con su punto de altura 0 bajo la cadera.
GroundSpot slope(double degrees, double x) {
    const double a = degrees * 3.14159265358979 / 180;
    return {true, {x, 0, std::tan(a) * x}, {-std::sin(a), 0, std::cos(a)}};
}
} // namespace

TEST_CASE("Pies en cuesta: en llano, sin suelo o sin peso no cambia nada") {
    const RigPoint ankle{20, -12, 8}, ball{35, -12, 1};
    for (const GroundSpot& spot : {GroundSpot{true, {30, -12, 0}, {0, 0, 1}}, GroundSpot{}}) {
        const GroundedFoot foot = groundFoot(ankle, ball, spot, 1);
        CHECK(gap(foot.ankle, ankle) < 1e-9 && foot.degrees == 0 && foot.rise == 0);
    }
    CHECK(gap(groundFoot(ankle, ball, slope(25, 30), 0).ankle, ankle) == 0);
}

TEST_CASE("Pies en cuesta: la suela sigue el suelo y el pie conserva su altura sobre él") {
    for (const double degrees : {-34.0, -15.0, 15.0, 34.0}) {
        const double a = degrees * 3.14159265358979 / 180;
        for (const double lifted : {0.0, 9.0}) {
            // El suelo se midió 6 cm más atrás de donde está ahora el pie: no importa.
            const RigPoint ankle{20, -12, 8 + lifted}, ball{35, -12, 1 + lifted};
            const GroundedFoot foot = groundFoot(ankle, ball, slope(degrees, 29), 1);
            CHECK(std::abs(foot.rise - std::clamp(std::tan(a) * 35, -30.0, 30.0)) < 0.01);
            CHECK(std::abs(gap(foot.ankle, {35, -12, ball.z + foot.rise}) - gap(ankle, ball)) < 1e-9);
            // El tobillo queda igual de lejos del plano que en llano.
            const double above = (foot.ankle.z - ball.z - foot.rise) * std::cos(a) - (foot.ankle.x - 35) * std::sin(a);
            CHECK(std::abs(above - 7) < 0.01);
        }
    }
    // Cuesta de lado: el pie se ladea hacia fuera, no adelante.
    const GroundedFoot side = groundFoot({20, -12, 8}, {35, -12, 1}, {true, {35, -12, 0}, {0, -0.5, 0.866}}, 1);
    CHECK(std::abs(side.degrees - 30) < 0.1 && std::abs(side.ankle.x - 20) < 0.01 && side.ankle.y < -12 - 3);
}

TEST_CASE("Pies en cuesta: la cadera baja lo que pide el pie de abajo, nunca sube y no se pasa") {
    const auto foot = [](double x, double degrees) { return groundFoot({x - 15, 0, 8}, {x, 0, 1}, slope(degrees, x), 1); };
    const GroundedFoot front = foot(30, 25), back = foot(-20, 25);
    CHECK(std::abs(groundHip(front, back) - back.rise) < 1e-9 && back.rise < -9);
    CHECK(groundHip(front, front) == 0);
    CHECK(groundHip(foot(30, 40), foot(-80, 40)) >= -24);
    CHECK(std::abs(groundFoot({15, 0, 8}, {30, 0, 1}, slope(25, 30), 0.5).rise - front.rise / 2) < 1e-9);
}
