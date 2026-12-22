#include "Test.h"

#include "forge/GauntletModel.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace forge;

namespace {
// Mano con el dorso hacia +z; mirror la convierte en la otra.
HandJoints hand(double mirror) {
    HandJoints j;
    j.elbow = {-27, 0, 0};
    const double y[4] = {3.1, 1.0, -1.1, -3.0};
    for (std::size_t i = 0; i < 4; ++i) {
        j.fingers[i] = {ModelPoint{8.5, y[i] * mirror, 0}, ModelPoint{12.5, y[i] * mirror, -0.6}, ModelPoint{15.2, y[i] * mirror, -1.4}};
    }
    j.thumb = {ModelPoint{2.2, 2.4 * mirror, -0.8}, ModelPoint{5.4, 4.8 * mirror, -1.6}, ModelPoint{8.0, 5.8 * mirror, -2.2}};
    return j;
}
} // namespace

TEST_CASE("Guantelete: hay piezas para todos los huesos y las mallas estan bien formadas") {
    for (double mirror : {1.0, -1.0}) {
        std::set<int> bones;
        std::size_t triangles = 0;
        for (const GauntletPiece& p : buildArticulatedGauntlet(hand(mirror))) {
            bones.insert(p.bone);
            CHECK(!p.vertices.empty() && p.normals.size() == p.vertices.size() && p.wear.size() == p.vertices.size());
            CHECK(p.triangles.size() % 3 == 0);
            triangles += p.triangles.size() / 3;
            bool ok = true;
            for (std::size_t t = 0; t < p.triangles.size(); t += 3) {
                const ModelPoint a = p.vertices[static_cast<std::size_t>(p.triangles[t])], b = p.vertices[static_cast<std::size_t>(p.triangles[t + 1])],
                                 c = p.vertices[static_cast<std::size_t>(p.triangles[t + 2])], n = p.normals[static_cast<std::size_t>(p.triangles[t])];
                const ModelPoint u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
                const double facing = (u.y * v.z - u.z * v.y) * n.x + (u.z * v.x - u.x * v.z) * n.y + (u.x * v.y - u.y * v.x) * n.z;
                ok = ok && std::isfinite(facing) && facing > -1e-3;
            }
            for (const ModelPoint& n : p.normals) ok = ok && std::abs(n.x * n.x + n.y * n.y + n.z * n.z - 1) < 1e-6;
            CHECK(ok);
        }
        CHECK(static_cast<int>(bones.size()) == kGauntletBones);
        CHECK(triangles > 1000 && triangles < 15000);
    }
}

TEST_CASE("Guantelete: la izquierda es el espejo de la derecha y el metal va por el dorso") {
    const auto right = buildArticulatedGauntlet(hand(1)), left = buildArticulatedGauntlet(hand(-1));
    CHECK(right.size() == left.size());
    double highest = -100, lowest = 100, back = 100;
    double rightSide = 0, leftSide = 0;
    for (std::size_t i = 0; i < right.size(); ++i) {
        CHECK(right[i].vertices.size() == left[i].vertices.size());
        for (const ModelPoint& p : right[i].vertices) {
            rightSide = std::max(rightSide, p.y);
            back = std::min(back, p.x);
            if (right[i].bone == kGauntletHand) { highest = std::max(highest, p.z); lowest = std::min(lowest, p.z); }
        }
        for (const ModelPoint& p : left[i].vertices) leftSide = std::min(leftSide, p.y);
    }
    CHECK(std::abs(rightSide + leftSide) < 1e-6);
    CHECK(highest > 2 && lowest > -2.5);  // La palma queda libre
    CHECK(back > -16 && back < -13);      // El puño no llega al codo
}
