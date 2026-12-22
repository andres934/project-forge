// Ropa de los saqueadores, estilo «Expoliadores» (Paola, 23 dic): se visten con trozos de ruina Káruvan robados.
// Hecha por código a la medida del maniquí en su pose de referencia (x izquierda del personaje, y hacia delante, z
// arriba, en cm). Cada pieza es rígida y cuelga de un hueso; el motor solo las coloca. Los brazos y las piernas son los
// del maniquí, teñidos. Se dibuja fuera del motor con Core/tools/forge_outfit.cpp. Medidas y colores PROVISIONALES.
#pragma once

#include "forge/Export.h"
#include "forge/ModelMesh.h"

#include <vector>

namespace forge {

enum class OutfitBone {
    Pelvis, Waist, Chest, Shoulders, Head,
    ThighLeft, ThighRight, CalfLeft, CalfRight, FootLeft, FootRight, ToeLeft, ToeRight, ForearmLeft, ForearmRight,
    Weapon,  // Sin hueso: x a lo largo del arma desde el pomo, y hacia el filo
    Count
};
FORGECORE_API const char* outfitBoneName(OutfitBone bone);  // Hueso del maniquí; vacío para el arma

enum class OutfitPaint { Hood, Tunic, Sack, Wrap, Leather, Stone, Rune, Metal, Brass, Skin, Shadow, Eye, Count };

struct OutfitLook {
    const char* name = "";     // Para cambiar el color desde la configuración
    unsigned rgb = 0xffffff;   // sRGB
    double roughness = 0.9;
    double glow = 0;           // 0 no brilla … 1
};
FORGECORE_API const OutfitLook& outfitLook(OutfitPaint paint);

struct OutfitPiece : ModelMesh {
    OutfitBone bone = OutfitBone::Chest;
    OutfitPaint paint = OutfitPaint::Hood;
};

// Saqueador raso: capucha, media máscara de estatua, manto, túnica, vendas, saco del botín y machete.
FORGECORE_API std::vector<OutfitPiece> buildRaiderOutfit();

} // namespace forge
