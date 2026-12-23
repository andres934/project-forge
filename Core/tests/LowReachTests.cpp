#include "Test.h"

#include "forge/CreatureModel.h"
#include "forge/LowReach.h"

#include <algorithm>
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
    // De frente, a la cabeza de cada uno: contra el lobo el cuerpo se agacha menos de la mitad que contra la larva.
    const LowReach wolfHead = lowReach(0, 90, {}, 80), boarHead = lowReach(0, 110, {}, 66);
    CHECK(wolfHead.aim == 80 && wolfHead.drop < larva.drop * 0.5 && wolfHead.bend < larva.bend * 0.5);
    CHECK(boarHead.drop > wolfHead.drop + 4 && boarHead.drop < larva.drop - 8);
    // Lanzado al aire deja de estar bajo.
    LowReachConfig air;
    air.upMax = 0;
    CHECK(!lowReach(60, 128, air).active);
}

TEST_CASE("Cuesta abajo: cada golpe baja lo que baja el enemigo, y poco a poco") {
    const LowReach near = lowReach(-20, 160), far = lowReach(-60, 120);
    CHECK(near.active && far.active && far.bend > near.bend && far.drop > near.drop);
    CHECK(near.lower == 20 && far.lower == 60);
    CHECK(handAim(far, 150) == 90 && handAim(far, 110) == 50);  // A la cara y al estómago, como en llano
    CHECK(!lowReach(0, 180).active && !lowReach(30, 210).active);
    double before = 0;
    for (double down = 1.5; down <= 80; down += 1) {
        const LowReach r = lowReach(-down, 180 - down);
        CHECK(r.active && r.lower >= before && r.lower - before < 2 && r.bend <= 58);
        before = r.lower;
    }
    // Una larva más abajo que tus pies: el puño va a por ella y no se queda a la altura de tus tobillos.
    const LowReach larva = lowReach(-60, 8), flat = lowReach(0, 68);
    CHECK(larva.active && larva.aim < 8 && larva.aim > -60 && larva.lower == 0 && handAim(larva, 150) == larva.aim);
    CHECK(larva.bend > flat.bend && larva.hipMin < flat.hipMin);
    CHECK(std::abs(lowReach(0.01, 68).bend - lowReach(-0.01, 68).bend) < 0.1);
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

TEST_CASE("Animales largos: te plantas más lejos por el morro y la grupa que por el costado, sin saltos al rodearlos") {
    for (const CreatureKind kind : {CreatureKind::Wolf, CreatureKind::Boar, CreatureKind::Deer}) {
        const LongBody body = creatureBody(kind);
        // Las medidas son las del modelo: el morro queda a 80 cm de quien se planta a 120 de un enemigo normal.
        double nose = 0, tail = 0;
        for (const CreaturePiece& piece : buildCreature(kind)) {
            for (const ModelPoint& p : piece.vertices) {
                if (piece.bone == CreatureBone::Head || piece.bone == CreatureBone::Jaw) nose = std::max(nose, p.x);
                if (piece.bone == CreatureBone::Body) tail = std::max(tail, -p.x);
            }
        }
        CHECK(std::abs(nose - body.nose) < 6 && std::abs(tail - body.tail) < 6);
        CHECK(std::abs(120 + bodyOverhang(body, 200, 0) - body.nose - 80) < 0.1);
        CHECK(bodyOverhang(body, -200, 0) < bodyOverhang(body, 200, 0) && bodyOverhang(body, 0, 150) == 0);
        CHECK(bodyAim(body, 200, 0) == body.headZ && bodyAim(body, 0, 200) == body.flankZ && bodyAim(body, -200, 0) == body.flankZ);
        double before = bodyOverhang(body, 180, 0);
        for (int degree = 1; degree <= 180; ++degree) {
            const double a = degree * 3.14159265 / 180, now = bodyOverhang(body, 180 * std::cos(a), 180 * std::sin(a));
            CHECK(std::abs(now - before) < 2.5);
            before = now;
        }
    }
    CHECK(!creatureBody(CreatureKind::Larva).active() && bodyOverhang({}, 100, 0) == 0);
}

TEST_CASE("Golpes bajos: al agacharse el talón se levanta y la bola del pie no se mueve") {
    const RigPoint hip{0, 10, 90}, knee{12, 11, 50}, ankle{-20, 12, 9}, ball{-6, 16, 1};
    CHECK(footLift(hip, knee, ankle, ball, hip, 10).degrees == 0);
    double before = 0;
    for (double drop = 5; drop <= 34; drop += 1) {
        const FootLift lift = footLift(hip, knee, ankle, ball, {hip.x + drop * 0.35, hip.y, hip.z - drop}, 78);
        CHECK(std::abs(gap(lift.ankle, ball) - gap(ankle, ball)) < 0.01);
        CHECK(lift.degrees >= before && (drop == 5 || lift.degrees - before < 6));
        before = lift.degrees;
    }
    const FootLift low = footLift(hip, knee, ankle, ball, {11, 10, 58}, 78);
    CHECK(low.degrees > 10 && low.ankle.z > ankle.z + 3);
}

TEST_CASE("Golpes bajos: cuesta abajo te acercas más a los enemigos bajos y solo a ellos") {
    const LowReachConfig cfg;
    CHECK(lowCloser(0, 60) == 0);
    CHECK(lowCloser(40, 100) == 0);
    CHECK(lowCloser(-60, 120) == 0);
    double before = 0;
    for (double below = 1; below <= 120; below += 1) {
        const double now = lowCloser(-below, 60 - below);
        CHECK(now >= before);
        CHECK(now - before <= cfg.downClose + 1e-9);
        CHECK(now <= cfg.downCloseMax);
        before = now;
    }
    CHECK(before == cfg.downCloseMax);
    LowReachConfig off;
    off.downClose = 0;
    CHECK(lowCloser(-60, 0, off) == 0);
}

TEST_CASE("Golpes bajos: cuesta arriba el puño va a la altura del enemigo bajo, sin saltos y sin agacharse de más") {
    const LowReachConfig cfg;
    LowReach before = lowReach(0, 60, cfg);
    for (double up = 1; up <= 160; up += 1) {
        const LowReach now = lowReach(up, up + 60, cfg);
        CHECK(now.active);
        CHECK(now.aim >= before.aim);
        CHECK(now.aim - before.aim <= 1 + 1e-9);
        CHECK(now.aim <= cfg.usualFist + cfg.upMax);
        CHECK(now.drop <= before.drop + 1e-9);
        CHECK(now.bend <= before.bend + 1e-9);
        before = now;
    }
    CHECK(before.aim == cfg.usualFist + cfg.upMax);
    CHECK((before.drop == 0 && before.bend == 0 && before.shift == 0 && before.ankleAngle == 0));
    CHECK(lowReach(130, 200, cfg, -8).aim == 122);  // Morro más bajo que las patas
    CHECK(!lowReach(80, 260, cfg).active);  // A uno alto cuesta arriba se le da donde siempre
}

TEST_CASE("Animales en cuesta: el cuerpo gira con el suelo sin cambiar de tamaño ni dar saltos") {
    for (const CreatureKind kind : {CreatureKind::Wolf, CreatureKind::Boar, CreatureKind::Deer}) {
        const LongBody body = creatureBody(kind), flat = tiltedBody(body, 0);
        CHECK((flat.nose == body.nose && flat.tail == body.tail && flat.headZ == body.headZ && flat.flankZ == body.flankZ));
        const LongBody down = tiltedBody(body, -34), up = tiltedBody(body, 34);
        CHECK((down.nose > body.nose && down.headZ < body.headZ && up.nose < body.nose && up.headZ > body.headZ));
        CHECK(std::abs(std::hypot(down.nose, down.headZ) - std::hypot(body.nose, body.headZ)) < 0.01);
        LongBody before = tiltedBody(body, -45);
        for (double degrees = -44; degrees <= 45; degrees += 1) {
            const LongBody now = tiltedBody(body, degrees);
            CHECK((std::abs(now.nose - before.nose) < 3 && std::abs(now.headZ - before.headZ) < 3 && std::abs(now.tail - before.tail) < 3));
            CHECK((now.active() && now.half == body.half));
            before = now;
        }
    }
    CHECK(!tiltedBody({}, 30).active());
}
