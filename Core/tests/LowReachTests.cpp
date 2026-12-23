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

TEST_CASE("Golpes bajos: la cadera baja lo que puede sin sentarse en el suelo") {
    const LowReach larva = lowReach(0, 68);
    CHECK(std::abs(hipDrop(larva, 92) - larva.drop) < 1e-9);
    CHECK(hipDrop(larva, 72) < larva.drop && 72 - hipDrop(larva, 72) >= larva.hipMin - 1e-9);  // Ya venía agachado
    CHECK(hipDrop(larva, 40) == 0);
    CHECK(larva.shift > 0);
}

TEST_CASE("Golpes bajos: el puño baja a la altura pedida sin perder alcance y el de la guardia no se mueve") {
    const RigPoint shoulder{40, 10, 90}, fist{70, 5, 120};
    const RigPoint low = lowHand(shoulder, fist, 1, 78, 60, 56);
    CHECK(std::abs(low.z - 60) < 0.1 && std::abs(low.x - 78) < 0.1);
    // Demasiado lejos para el brazo: la altura se respeta y llega estirado.
    const RigPoint far = lowHand(shoulder, fist, 1, 200, 60, 56);
    CHECK(std::abs(far.z - 60) < 0.1 && gap(shoulder, far) < 56 && gap(shoulder, far) > 54);
    CHECK(gap(lowHand(shoulder, {55, 5, 110}, 0.3, 60, 60, 56), {55, 5, 110}) == 0);
    CHECK(gap(shoulder, lowHand(shoulder, fist, 1, 78, -200, 56)) < 56);
}

TEST_CASE("Golpes bajos: ni las piernas ni los brazos se estiran o se doblan al revés") {
    const RigPoint hip{0, 10, 95}, knee{6, 11, 52}, foot{-2, 12, 9};
    for (const double drop : {0.0, 10.0, 32.0}) {
        const RigPoint lower{4, 10, 95 - drop}, bent = bentJoint(hip, knee, foot, lower, foot);
        if (drop > 0) {
            CHECK(std::abs(gap(lower, bent) - gap(hip, knee)) < 0.1);
            CHECK(std::abs(gap(bent, foot) - gap(knee, foot)) < 0.1);
            CHECK(bent.x > knee.x);
        }
    }
    CHECK(gap(bentJoint(hip, knee, foot, hip, foot), knee) < 0.1);
    const RigPoint shoulder{0, 0, 100}, elbow{20, 4, 82}, hand{44, 0, 94}, goal{46, 0, 74}, joint = bentJoint(shoulder, elbow, hand, shoulder, goal);
    CHECK(std::abs(gap(shoulder, joint) - gap(shoulder, elbow)) < 0.1 && std::abs(gap(joint, goal) - gap(elbow, hand)) < 0.1);
    CHECK(joint.z < 87);  // El codo sigue por debajo de la línea hombro-mano
}
