#include "Test.h"

#include "forge/EnemyOutfit.h"

#include <cmath>
#include <cstring>
#include <set>

using namespace forge;

TEST_CASE("Ropa de los saqueadores: mallas bien formadas, con todos sus huesos y un peso razonable") {
    std::set<int> bones, paints;
    for (int kind = 0; kind < static_cast<int>(OutfitKind::Count); ++kind) {
    std::size_t triangles = 0;
    for (const OutfitPiece& p : buildOutfit(static_cast<OutfitKind>(kind))) {
        bones.insert(static_cast<int>(p.bone));
        paints.insert(static_cast<int>(p.paint));
        CHECK(!p.vertices.empty() && p.normals.size() == p.vertices.size() && p.wear.size() == p.vertices.size());
        CHECK(p.triangles.size() % 3 == 0);
        triangles += p.triangles.size() / 3;
        bool ok = true;
        for (const int i : p.triangles) ok = ok && i >= 0 && static_cast<std::size_t>(i) < p.vertices.size();
        for (const ModelPoint& v : p.vertices) ok = ok && std::isfinite(v.x + v.y + v.z);
        for (const ModelPoint& n : p.normals) ok = ok && std::abs(n.x * n.x + n.y * n.y + n.z * n.z - 1) < 1e-6;
        CHECK(ok);
    }
    CHECK(triangles > 3000 && triangles < 40000);  // Van en grupos de 4 a 6
    }
    CHECK(static_cast<int>(bones.size()) == static_cast<int>(OutfitBone::Count) - 2);  // Los codos son de la armadura
    CHECK(static_cast<int>(paints.size()) == static_cast<int>(OutfitPaint::Count));
}

TEST_CASE("Ropa del saqueador: cada cosa esta en su sitio") {
    CHECK(std::strcmp(outfitBoneName(OutfitBone::Head), "head") == 0);
    CHECK(std::strlen(outfitBoneName(OutfitBone::Weapon)) == 0);
    double soles = 100, blade = 0, sack = 0, mask = 0;
    for (const OutfitPiece& p : buildOutfit(OutfitKind::Raider)) {
        for (const ModelPoint& v : p.vertices) {
            if (p.bone == OutfitBone::FootLeft) soles = std::min(soles, v.z);
            if (p.paint == OutfitPaint::Metal) blade = std::max(blade, v.x);
            if (p.paint == OutfitPaint::Sack) sack = std::min(sack, v.y);
            if (p.paint == OutfitPaint::Stone && p.bone == OutfitBone::Head) mask = std::max(mask, v.y);
        }
    }
    CHECK(std::abs(soles) < 1);    // Pisa el suelo
    CHECK(blade > 70 && blade < 85);  // El alcance que se ve es el de siempre
    CHECK(sack < -30);             // A la espalda
    CHECK(mask > 14);              // Por delante de la cara
}

TEST_CASE("Ropa de los saqueadores: se elige por su nombre y el rompemuros no lleva arma") {
    OutfitKind kind{};
    CHECK(parseOutfitKind("Caudillo", kind) && kind == OutfitKind::Warlord);
    CHECK(parseOutfitKind("lanzador", kind) && kind == OutfitKind::Javelineer);
    CHECK(!parseOutfitKind("", kind) && !parseOutfitKind("jabali", kind));
    bool fists = false;
    for (const OutfitPiece& p : buildOutfit(OutfitKind::Wallbreaker)) {
        CHECK(p.bone != OutfitBone::Weapon);
        fists = fists || (p.bone == OutfitBone::HandRight && p.paint == OutfitPaint::Stone);
    }
    CHECK(fists);
    CHECK(outfitLook(OutfitKind::Duelist, OutfitPaint::Mask).rgb != outfitLook(OutfitKind::Warlord, OutfitPaint::Mask).rgb);
}
