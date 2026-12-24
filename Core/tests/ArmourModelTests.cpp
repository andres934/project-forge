#include "Test.h"

#include "forge/ArmourModel.h"

#include <cmath>
#include <string>

using namespace forge;

namespace {
void checkModels(ArmourStyle style) {
    std::size_t total = 0;
    for (std::size_t s = 0; s < kGearSlotCount; ++s) {
        const std::vector<OutfitPiece> pieces = buildArmour(static_cast<GearSlot>(s), style);
        CHECK(pieces.empty() != isArmour(static_cast<GearSlot>(s)));
        for (const OutfitPiece& p : pieces) {
            CHECK(p.bone != OutfitBone::Weapon && p.bone != OutfitBone::HandLeft && p.bone != OutfitBone::HandRight);  // Las manos son del guantelete
            CHECK(!p.vertices.empty() && p.normals.size() == p.vertices.size() && p.wear.size() == p.vertices.size());
            bool ok = p.triangles.size() % 3 == 0;
            for (const int i : p.triangles) ok = ok && i >= 0 && static_cast<std::size_t>(i) < p.vertices.size();
            for (const ModelPoint& v : p.vertices) ok = ok && std::isfinite(v.x + v.y + v.z) && std::abs(v.x) < 60 && std::abs(v.y) < 35 && v.z > -1 && v.z < 192;
            for (const ModelPoint& n : p.normals) ok = ok && std::abs(n.x * n.x + n.y * n.y + n.z * n.z - 1) < 1e-6;
            CHECK(ok);
            total += p.triangles.size() / 3;
        }
    }
    CHECK(total > 5000 && total < 95000);  // Solo la lleva el jugador
}
} // namespace

TEST_CASE("Armadura: cada pieza tiene modelo, bien formado y con un peso razonable") {
    checkModels(ArmourStyle::Medium);
    checkModels(ArmourStyle::Light);
    checkModels(ArmourStyle::Heavy);
}

TEST_CASE("Armadura: las piezas dobles son simetricas y el metal cambia con el tier") {
    for (ArmourStyle style : {ArmourStyle::Medium, ArmourStyle::Light, ArmourStyle::Heavy}) for (GearSlot slot : {GearSlot::Shoulders, GearSlot::Arms, GearSlot::Legs}) {
        double left = 0, right = 0;
        for (const OutfitPiece& p : buildArmour(slot, style)) {
            for (const ModelPoint& v : p.vertices) {
                left = std::max(left, v.x);
                right = std::min(right, v.x);
            }
        }
        CHECK(left > 15 && std::abs(left + right) < 0.2);
    }
    CHECK(armourLook(1, OutfitPaint::Metal).rgb != armourLook(2, OutfitPaint::Metal).rgb);
    // Cada color de la ligera tiene su nombre: ninguno cae en el de reserva.
    for (std::size_t slot = 0; slot < kGearSlotCount; ++slot) {
        for (const OutfitPiece& p : buildArmour(static_cast<GearSlot>(slot), ArmourStyle::Light)) CHECK(std::string(armourLook(1, p.paint, ArmourStyle::Light).name) != "sombra");
    }
}
