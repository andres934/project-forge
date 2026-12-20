// Vista del inventario (GDD 3.2): espacios con pilas de materiales, sin peso. Hasta que llegue el inventario de
// verdad (hito 11) se arma con lo que lleva la salida (forge::Expedition): lo recogido sin asegurar, el botín de la
// mazmorra y lo asegurado en el pueblo (que hace de almacén). Cifras configurables (40 espacios y 999 por pila).
#pragma once

#include "forge/Death.h"

#include <string>
#include <vector>

namespace forge {

struct InventoryConfig {
    int slots = 40;
    int maxStack = 999;
};

enum class StackState {
    Unsecured,  // Recogido en esta salida: va a la bolsa si mueres
    Dungeon,    // Botín de la mazmorra: se asegura al salir por el botón
    Secured     // A salvo en el pueblo
};
FORGECORE_API const char* stackStateName(StackState s);

struct InventoryStack {
    std::string id;
    int count = 0;
    StackState state = StackState::Unsecured;
    bool overflow = false;  // No cabe en los espacios (aún no hay límite real: solo se marca)
};

// Pilas en orden: primero lo que está en riesgo (sin asegurar, mazmorra) y luego lo asegurado.
// Una cantidad mayor que maxStack ocupa varias pilas.
FORGECORE_API std::vector<InventoryStack> inventoryStacks(const Expedition& e, const InventoryConfig& cfg = {});

} // namespace forge
