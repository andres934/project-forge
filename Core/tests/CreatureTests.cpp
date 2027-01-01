#include "Test.h"

#include "forge/CreatureModel.h"

#include <algorithm>
#include <cmath>

using namespace forge;

namespace {
template <class Visit>
void eachVertex(CreatureKind kind, const CreaturePose& pose, const Visit& visit) {
    for (const CreaturePiece& p : buildCreature(kind)) {
        for (const ModelPoint& v : p.vertices) visit(p, creatureToWorld(kind, pose, p.bone, {v.x, v.y, v.z}));
    }
}
} // namespace

TEST_CASE("Criaturas: mallas bien formadas, colgadas de huesos que existen y con un peso razonable") {
    for (int k = 0; k < static_cast<int>(CreatureKind::Count); ++k) {
        const auto kind = static_cast<CreatureKind>(k);
        const auto& joints = creatureJoints(kind);
        std::size_t triangles = 0;
        for (const CreaturePiece& p : buildCreature(kind)) {
            const CreatureJoint& joint = joints[static_cast<std::size_t>(p.bone)];
            CHECK(joint.used && joints[static_cast<std::size_t>(joint.parent)].used);
            CHECK(static_cast<int>(joint.parent) < static_cast<int>(p.bone) || p.bone == CreatureBone::Body);
            CHECK(!p.vertices.empty() && p.normals.size() == p.vertices.size() && p.wear.size() == p.vertices.size() && p.triangles.size() % 3 == 0);
            triangles += p.triangles.size() / 3;
            bool ok = true;
            for (const int i : p.triangles) ok = ok && i >= 0 && static_cast<std::size_t>(i) < p.vertices.size();
            for (const ModelPoint& n : p.normals) ok = ok && std::abs(n.x * n.x + n.y * n.y + n.z * n.z - 1) < 1e-6;
            CHECK(ok);
        }
        CHECK(triangles > 1500 && triangles < (kind == CreatureKind::Larva ? 9000u : 30000u));  // Las larvas van de quince en quince
    }
}

TEST_CASE("Criaturas: pisan el suelo y en reposo no se mueve nada de su sitio") {
    for (int k = 0; k < static_cast<int>(CreatureKind::Count); ++k) {
        const auto kind = static_cast<CreatureKind>(k);
        double low = 100, moved = 0;
        const CreaturePose rest{};
        for (const CreaturePiece& p : buildCreature(kind)) {
            for (const ModelPoint& v : p.vertices) {
                const RigPoint r = creatureToWorld(kind, rest, p.bone, {v.x, v.y, v.z});
                low = std::min(low, r.z);
                moved = std::max(moved, std::abs(r.x - v.x) + std::abs(r.y - v.y) + std::abs(r.z - v.z));
            }
        }
        CHECK(std::abs(low) < 1.5);
        CHECK(moved < 1e-9);
    }
}

TEST_CASE("Criaturas: al correr las patas no se hunden y al morder la cabeza se adelanta") {
    for (int k = 0; k < static_cast<int>(CreatureKind::Count); ++k) {
        const auto kind = static_cast<CreatureKind>(k);
        double low = 100;
        for (int i = 0; i < 12; ++i) {
            CreatureState s;
            s.run = 1;
            s.gallop = i % 2 == 0;
            s.gait = i * 0.55;
            s.time = i * 0.1;
            eachVertex(kind, creaturePose(kind, s), [&](const CreaturePiece&, const RigPoint& r) { low = std::min(low, r.z); });
        }
        CHECK(low > -7);
        const CreatureBone head = kind == CreatureKind::Larva ? CreatureBone::Segment0 : CreatureBone::Neck;
        CreatureState bite;
        bite.lunge = 1;
        CHECK(creaturePose(kind, bite)[static_cast<std::size_t>(head)].x > 10);
    }
}

TEST_CASE("Criaturas: el ciervo llega a pastar y solo la larva lleva el violeta") {
    CreatureState s;
    s.graze = 1;
    double muzzle = 1000;
    eachVertex(CreatureKind::Deer, creaturePose(CreatureKind::Deer, s), [&](const CreaturePiece& p, const RigPoint& r) {
        if (p.bone == CreatureBone::Head && p.paint == CreaturePaint::Horn) muzzle = std::min(muzzle, r.z);
    });
    CHECK(muzzle > 0 && muzzle < 40);  // Alcanza la hierba alta sin meterse en el suelo
    for (int k = 0; k < static_cast<int>(CreatureKind::Count); ++k) {
        bool violet = false;
        for (const CreaturePiece& p : buildCreature(static_cast<CreatureKind>(k))) violet = violet || p.paint == CreaturePaint::Crystal || p.paint == CreaturePaint::Glow;
        CHECK(violet == (static_cast<CreatureKind>(k) == CreatureKind::Larva));
    }
}

TEST_CASE("Criaturas: se eligen por su nombre") {
    CreatureKind kind{};
    CHECK(parseCreatureKind("Jabali", kind) && kind == CreatureKind::Boar);
    CHECK(parseCreatureKind("larva", kind) && kind == CreatureKind::Larva);
    CHECK(!parseCreatureKind("", kind) && !parseCreatureKind("oso", kind));
}

TEST_CASE("Criaturas: encajar un golpe se ve, va hacia el lado contrario y no toca a las muertas") {
    for (const CreatureKind kind : {CreatureKind::Wolf, CreatureKind::Boar, CreatureKind::Deer, CreatureKind::Larva}) {
        const CreatureBone skull = kind == CreatureKind::Larva ? CreatureBone::Segment0 : CreatureBone::Head;
        const RigPoint rest = creatureJoints(kind)[static_cast<std::size_t>(skull)].at;
        const RigPoint nose{rest.x + 15, rest.y, rest.z};
        const auto at = [&](const CreatureState& s) { return creatureToWorld(kind, creaturePose(kind, s), skull, nose); };
        CreatureState calm, front, left, right;
        front.hurt = left.hurt = right.hurt = 1;
        left.hurtSide = -1;
        right.hurtSide = 1;
        CHECK(at(front).x < at(calm).x - 4);           // De frente, hacia atrás
        CHECK(at(front).z > at(calm).z + 2);           // …y la cabeza arriba
        CHECK((at(left).y - at(calm).y) * (at(right).y - at(calm).y) < 0);
        CHECK(std::abs(at(left).y - at(right).y) > 10);
        CreatureState dead = front, corpse;
        dead.fall = corpse.fall = 1;
        CHECK(std::abs(at(dead).x - at(corpse).x) < 1e-9 && std::abs(at(dead).z - at(corpse).z) < 1e-9);
        CreatureState dazed;
        dazed.dazed = 1;
        CHECK(at(dazed).z < at(calm).z - 1);
    }
}
