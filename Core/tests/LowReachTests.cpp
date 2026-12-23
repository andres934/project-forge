#include "Test.h"

#include "forge/LowReach.h"

#include <cmath>

using namespace forge;

namespace {
double gap(const RigPoint& a, const RigPoint& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
} // namespace

TEST_CASE("Golpes bajos: solo cambian contra enemigos bajos, y más cuanto más bajos") {
    CHECK(!lowReach(0, 180).active && !lowReach(0, 120).active);  // Saqueador y ciervo
    const LowReach larva = lowReach(0, 68), wolf = lowReach(0, 90), boar = lowReach(0, 110);
    CHECK(larva.active && wolf.active && boar.active);
    CHECK(larva.drop >= wolf.drop && wolf.drop > boar.drop && larva.bend >= wolf.bend && wolf.bend > boar.bend);
    for (const LowReach& r : {larva, wolf, boar}) CHECK(r.drop <= 32 && r.bend <= 38 && r.aim > 0);
    CHECK(larva.aim < 68 && wolf.aim < 90);
    // Lanzado al aire deja de estar bajo.
    CHECK(!lowReach(60, 128).active);
}

TEST_CASE("Golpes bajos: el brazo estirado llega a la altura pedida y el de la guardia no se mueve") {
    const RigPoint shoulder{30, 10, 110}, fist{88, 5, 108};
    const double angle = armPitch(shoulder, fist, 1, 60) * 3.14159265358979323846 / 180;
    const double z = shoulder.z + (fist.x - shoulder.x) * std::sin(angle) + (fist.z - shoulder.z) * std::cos(angle);
    CHECK(angle < 0 && std::abs(z - 60) < 0.5);
    CHECK(armPitch(shoulder, {50, 5, 120}, 0.3, 60) == 0);
    CHECK(armPitch(shoulder, {80, 5, 50}, 1, 60) == 0);  // Ya está más bajo: no se sube
    CHECK(armPitch(shoulder, fist, 1, -200) >= -75);
}

TEST_CASE("Golpes bajos: al agacharse las piernas no se estiran ni se doblan al revés") {
    const RigPoint hip{0, 10, 95}, knee{6, 11, 52}, foot{-2, 12, 9};
    for (const double drop : {0.0, 10.0, 32.0}) {
        const RigPoint lower{-4, 10, 95 - drop}, bent = bentKnee(hip, knee, foot, lower);
        if (drop > 0) {
            CHECK(std::abs(gap(lower, bent) - gap(hip, knee)) < 0.1);
            CHECK(std::abs(gap(bent, foot) - gap(knee, foot)) < 0.1);
            CHECK(bent.x > knee.x);
        }
    }
    CHECK(gap(bentKnee(hip, knee, foot, hip), knee) < 0.1);
}
