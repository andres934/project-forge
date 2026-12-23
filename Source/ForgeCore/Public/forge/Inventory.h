// Inventario y almacén (GDD 3.2, hito 11): 40 espacios con pilas de hasta 999, sin peso, y almacén ilimitado en el
// pueblo. Ocupan espacio los materiales de la salida, el equipo que no llevas puesto y los suministros (pociones,
// alimentos y planos sin aprender). Las herramientas y las monedas van aparte.
// Los materiales pasan solos al almacén al llegar al pueblo (Expedition::secure) y se fabrica desde allí.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Death.h"
#include "forge/Gear.h"
#include "forge/Loot.h"
#include "forge/Presets.h"
#include "forge/Recovery.h"

#include <string>
#include <vector>

namespace forge {

struct InventoryConfig {
    int slots = 40;
    int maxStack = 999;
};

// ---- Suministros ----

// Objetos que no son materiales ni equipo. No se pierden al morir (2.6: solo se pierden los materiales de la salida).
struct Supplies {
    MaterialList carried;  // En el inventario
    MaterialList stored;   // En el almacén
};

enum class SupplyKind { Recovery, Plan };
struct SupplyDef {
    std::string id;    // El nombre visible en lo de recuperación; «Plano: <receta>» en los planos
    SupplyKind kind = SupplyKind::Recovery;
    std::string recipe;  // Solo planos
};
// Todo lo de forge/Recovery.h (pociones y alimentos) y un plano por cada receta que lo pide.
FORGECORE_API const std::vector<SupplyDef>& supplyCatalog();
FORGECORE_API const SupplyDef* findSupply(const std::string& id);
FORGECORE_API std::string planItem(const std::string& recipeId);  // Id del plano de una receta

// ---- Todo lo que tiene el personaje ----

struct Belongings {
    Expedition& materials;
    GearBag& gear;
    Loadout& loadout;
    Supplies& supplies;
};

enum class StackState {
    Unsecured,  // Material recogido en esta salida: va a la bolsa si mueres
    Dungeon,    // Botín de la mazmorra: se asegura al salir por el botón
    Kept,       // Equipo y suministros: no se pierden al morir
    Stored      // En el almacén del pueblo
};
FORGECORE_API const char* stackStateName(StackState s);

enum class EntryKind { Material, Gear, Supply };
struct InventoryEntry {
    EntryKind kind = EntryKind::Material;
    std::string id;  // Nombre del material o suministro, o id del equipo
    int uid = 0;     // Solo equipo
    int count = 0;
    StackState state = StackState::Unsecured;
    bool overflow = false;  // Por encima de los espacios (lo recuperado de la bolsa, por ejemplo): no se pierde
};

// Lo que ocupa el inventario, en orden: materiales en riesgo, suministros y equipo sin poner.
FORGECORE_API std::vector<InventoryEntry> inventoryEntries(const Belongings& b, const InventoryConfig& cfg = {});
FORGECORE_API std::vector<InventoryEntry> storageEntries(const Belongings& b, const InventoryConfig& cfg = {});
FORGECORE_API int usedSlots(const Belongings& b, const InventoryConfig& cfg = {});
// Unidades de un material o suministro que todavía caben en el inventario.
FORGECORE_API int materialRoom(const Belongings& b, const std::string& id, const InventoryConfig& cfg = {});
FORGECORE_API int supplyRoom(const Belongings& b, const std::string& id, const InventoryConfig& cfg = {});
FORGECORE_API bool gearRoom(const Belongings& b, const InventoryConfig& cfg = {});

// ---- Ordenar y filtrar (solo cambia lo que se ve) ----

enum class InventoryFilter { All, Materials, Gear, Recovery, Plans, Count };
enum class InventorySort { Kind, Name, Rarity, Amount, Count };
FORGECORE_API const char* inventoryFilterName(InventoryFilter f);
FORGECORE_API const char* inventorySortName(InventorySort s);
FORGECORE_API bool passesFilter(const InventoryEntry& e, InventoryFilter f);
// Nombre visible de una entrada (el del catálogo en el equipo).
FORGECORE_API std::string entryName(const InventoryEntry& e);
// Kind: materiales, suministros y equipo por ranura; Rarity: lo mejor primero, por rareza y calidad; Amount: las pilas
// más grandes primero. A igualdad decide el nombre y, si no, el orden de llegada.
FORGECORE_API std::vector<InventoryEntry> arrangeEntries(std::vector<InventoryEntry> entries, const GearBag& bag, InventoryFilter filter,
                                                         InventorySort sort);

// ---- Mover entre inventario y almacén (en el pueblo) ----

enum class MoveResult { Ok, NotFound, Worn, NoRoom, InPreset };
FORGECORE_API MoveResult storeGear(Belongings& b, int uid);
FORGECORE_API MoveResult takeGear(Belongings& b, int uid, const InventoryConfig& cfg = {});
FORGECORE_API MoveResult storeSupply(Belongings& b, const std::string& id, int count);
FORGECORE_API MoveResult takeSupply(Belongings& b, const std::string& id, int count, const InventoryConfig& cfg = {});

// ---- Quitarse y tirar (en cualquier sitio) ----

// La pieza vuelve al inventario y la ranura queda vacía; sin guanteletes se pelea con los puños desnudos.
FORGECORE_API MoveResult unequipGear(Belongings& b, GearSlot slot, const InventoryConfig& cfg = {});
// Tirar es definitivo. Ni lo puesto, ni lo que usa un conjunto guardado, ni nada del almacén.
FORGECORE_API MoveResult discardGear(Belongings& b, int uid, const PresetList& presets);
FORGECORE_API MoveResult discardStack(Belongings& b, const InventoryEntry& entry, int count);  // Material o suministro

// Añadir algo ya conseguido: si no cabe, va al almacén (el equipo y los suministros nunca se pierden por falta de sitio).
FORGECORE_API int addGear(Belongings& b, GearItem item, const InventoryConfig& cfg = {});  // Devuelve el uid
FORGECORE_API int addSupply(Belongings& b, const std::string& id, int count, const InventoryConfig& cfg = {});  // Cuántas quedaron en el inventario

// ---- Recoger el botín ----

struct PickupResult {
    int coins = 0;
    MaterialList materials;       // Recogidos
    MaterialList lost;            // No cabían: se quedan en el suelo
    MaterialList supplies;
    std::vector<int> gear;        // uid de cada pieza
    bool sentToStorage = false;   // Algo no cabía y ha ido al almacén
};
// Reparte lo que suelta un enemigo: monedas, equipo de verdad (3.8), suministros y materiales.
FORGECORE_API PickupResult pickUpLoot(const std::vector<LootItem>& loot, bool elite, const Progression& p, Belongings& b, Random& rng,
                                      const InventoryConfig& cfg = {}, const GearDropConfig& drops = {}, const GearConfig& gear = {});

} // namespace forge
