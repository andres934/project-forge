// Aspecto de la armadura del jugador (23 dic): una malla rígida por hueso, a la medida del maniquí en su pose de
// referencia, como la ropa de los enemigos. Hace juego con el guantelete «Articulado»: láminas solapadas, reborde claro y
// remaches. Bronce y acero comparten forma y cambian de color. La ligera (24 dic) es de cuero y tela con algo de bronce, sin
// apuntar a ningún estilo de combate, y la pesada cierra la mediana con placas. Solo aspecto: las cifras están en forge/Gear.h.
// Se dibuja fuera del motor con Core/tools/forge_armour.cpp. Formas y colores PROVISIONALES.
#pragma once

#include "forge/EnemyOutfit.h"
#include "forge/Export.h"
#include "forge/Gear.h"

#include <vector>

namespace forge {

// Metal son las láminas y Brass el reborde y los remaches; el resto, correas y acolchado.
FORGECORE_API OutfitLook armourLook(int tier, OutfitPaint paint, ArmourStyle style = ArmourStyle::Medium);
// Vacío si la ranura no es de armadura.
FORGECORE_API std::vector<OutfitPiece> buildArmour(GearSlot slot, ArmourStyle style = ArmourStyle::Medium);

} // namespace forge
