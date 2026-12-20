#include "Test.h"

#include "forge/Abilities.h"
#include "forge/Inventory.h"

using namespace forge;

TEST_CASE("Inventario: lo que está en riesgo va primero y las pilas se parten a 999") {
    Expedition e;
    e.collect("Restos de bronce", 3);
    e.secure();
    e.collect("Restos de bronce", 1200);
    const std::vector<InventoryStack> s = inventoryStacks(e);
    CHECK(s.size() == 3);
    CHECK(s[0].state == StackState::Unsecured && s[0].count == 999);
    CHECK(s[1].state == StackState::Unsecured && s[1].count == 201);
    CHECK(s[2].state == StackState::Secured && s[2].count == 3);
}

TEST_CASE("Inventario: lo que no cabe en los espacios se marca") {
    Expedition e;
    e.collect("a", 5);
    e.collect("b", 5);
    InventoryConfig cfg;
    cfg.slots = 1;
    const std::vector<InventoryStack> s = inventoryStacks(e, cfg);
    CHECK(!s[0].overflow);
    CHECK(s[1].overflow);
}

TEST_CASE("Ranuras: mover una habilidad a otra ranura ocupada las intercambia") {
    AbilityBook book;
    const AbilityDef* a = findAbility("embestida");
    const AbilityDef* b = findAbility("rafaga");
    CHECK(a && b);
    CHECK(book.equip(WeaponFamily::Gauntlets, 0, *a, 99));
    CHECK(book.equip(WeaponFamily::Gauntlets, 2, *b, 99));
    CHECK(book.swapSlots(WeaponFamily::Gauntlets, 0, 2));
    CHECK(book.slotId(WeaponFamily::Gauntlets, 0) == "rafaga");
    CHECK(book.slotId(WeaponFamily::Gauntlets, 2) == "embestida");
    // A una vacía: se mueve.
    CHECK(book.swapSlots(WeaponFamily::Gauntlets, 2, 3));
    CHECK(book.slotId(WeaponFamily::Gauntlets, 2).empty());
    CHECK(book.slotId(WeaponFamily::Gauntlets, 3) == "embestida");
    CHECK(!book.swapSlots(WeaponFamily::Gauntlets, 0, 7));  // Fuera de las 4 ranuras
}
