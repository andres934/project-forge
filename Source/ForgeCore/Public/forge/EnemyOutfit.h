// Ropa de los saqueadores, estilo «Expoliadores» (Paola, 23 dic): se visten con trozos de ruina Káruvan robados.
// Hecha por código a la medida del maniquí en su pose de referencia (x izquierda del personaje, y hacia delante, z
// arriba, en cm). Cada pieza es rígida y cuelga de un hueso; el motor solo las coloca. Los brazos y las piernas son los
// del maniquí, teñidos. Se dibuja fuera del motor con Core/tools/forge_outfit.cpp. Medidas y colores PROVISIONALES.
#pragma once

#include "forge/Export.h"
#include "forge/ModelMesh.h"

#include <string>
#include <vector>

namespace forge {

enum class OutfitBone {
    Pelvis, Waist, Chest, Shoulders, Head,
    ThighLeft, ThighRight, CalfLeft, CalfRight, FootLeft, FootRight, ToeLeft, ToeRight, ForearmLeft, ForearmRight,
    UpperarmLeft, UpperarmRight, HandLeft, HandRight,
    ElbowLeft, ElbowRight,  // Solo la armadura del jugador
    Weapon,  // Sin hueso: x a lo largo del arma desde el pomo, y hacia el filo
    Count
};
FORGECORE_API const char* outfitBoneName(OutfitBone bone);  // Hueso del maniquí; vacío para el arma

enum class OutfitKind { Raider, Javelineer, Duelist, Wallbreaker, Warlord, Count };
// Por el nombre de la configuración: Saqueador, Lanzador, Duelista, Rompemuros, Caudillo. false si no existe.
FORGECORE_API bool parseOutfitKind(const std::string& name, OutfitKind& out);

enum class OutfitPaint { Hood, Tunic, Sack, Wrap, Leather, Stone, Rune, Metal, Brass, Skin, Shadow, Eye, Cape, Trim, Wood, Mask, Count };

struct OutfitLook {
    const char* name = "";     // Para cambiar el color desde la configuración
    unsigned rgb = 0xffffff;   // sRGB
    double roughness = 0.9;
    double glow = 0;           // 0 no brilla … 1
};
FORGECORE_API OutfitLook outfitLook(OutfitKind kind, OutfitPaint paint);

// Color de lo que se ve del maniquí (sRGB).
struct OutfitBody {
    unsigned arms = 0xa8765a, legs = 0x463a30;
};
FORGECORE_API OutfitBody outfitBody(OutfitKind kind);

struct OutfitPiece : ModelMesh {
    OutfitBone bone = OutfitBone::Chest;
    OutfitPaint paint = OutfitPaint::Hood;
};

// Saqueador raso: capucha, media máscara de estatua, manto, túnica, vendas, saco del botín y machete.
// Lanzador: ala ancha con pluma, pañuelo, capa y abanico de jabalinas. Duelista: máscara lisa, coleta, media capa y espada.
// Rompemuros: yelmo, losas de ruina y dos bloques por puños (sin arma). Caudillo: máscara dorada con cuernos y estandarte.
FORGECORE_API std::vector<OutfitPiece> buildOutfit(OutfitKind kind);

} // namespace forge
