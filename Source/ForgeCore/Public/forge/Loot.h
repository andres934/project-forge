// Botín de los enemigos según el equipo que llevan (GDD 3.8, hito 8). Cada pieza de equipo (espada, guanteletes,
// armadura…) suelta sus propios materiales y, a veces, la pieza entera; la fauna y las larvas sueltan lo suyo.
// Los élites tiran con más probabilidad y algo más de cantidad. Cifras PROVISIONALES y configurables.
//
// Formato de texto (DefaultGame.ini), una pieza por línea:
//   «Pieza = objeto:mín-máx:probabilidad ; objeto:cantidad:probabilidad ; …»
// p. ej. «Guanteletes grandes de bronce = Restos de bronce:2-3:1 ; Guanteletes grandes de bronce:1:0.05».
// La probabilidad va de 0 a 1 (también se acepta «5%»); si falta, es 1.
#pragma once

#include "forge/Export.h"
#include "forge/Random.h"

#include <string>
#include <vector>

namespace forge {

// Nombres del botín que no son materiales.
inline constexpr const char* kCoinItem = "Monedas";                       // Van directas a la bolsa de monedas (9.1)
inline constexpr const char* kMinorPotion = "Pocion de curacion menor";  // Nombre PROVISIONAL (9.4)

struct LootDrop {
    std::string item;
    int minCount = 1;
    int maxCount = 1;
    double chance = 1.0;
};

struct EquipmentLoot {
    std::string piece;  // Nombre visible de la pieza que lleva el enemigo
    std::vector<LootDrop> drops;
};

struct LootItem {
    std::string item;
    int count = 0;
};

struct LootConfig {
    double eliteChanceMultiplier = 2.0;  // Probabilidad ×2 (con tope en 1) para los élites
    int eliteExtraCount = 1;             // Y una unidad más de cada cosa que suelten
};

// Lee una línea «Pieza = drop ; drop». Devuelve false si no tiene ningún objeto válido.
FORGECORE_API bool parseEquipmentLoot(const std::string& line, EquipmentLoot& out);

// Tira el botín de todas las piezas. Junta las cantidades del mismo objeto y conserva el orden de aparición.
FORGECORE_API std::vector<LootItem> rollLoot(const std::vector<EquipmentLoot>& equipment, Random& rng, bool elite,
                                             const LootConfig& cfg = {});

} // namespace forge
