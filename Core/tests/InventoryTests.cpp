#include "Test.h"

#include "forge/Abilities.h"
#include "forge/Inventory.h"
#include "forge/Presets.h"

using namespace forge;

namespace {
struct Pack {
    Expedition materials;
    GearBag gear;
    Loadout loadout;
    Supplies supplies;
    Progression p{defaultProgressionConfig()};
    Belongings all{materials, gear, loadout, supplies};
    int blade() { return addGear(all, GearItem{0, "hoja_bronce"}); }
};
} // namespace

TEST_CASE("Inventario: las pilas se parten a 999 y lo asegurado esta en el almacen, sin limite") {
    Pack k;
    k.materials.collect("Restos de bronce", 3);
    k.materials.secure();
    k.materials.collect("Restos de bronce", 1200);
    const std::vector<InventoryEntry> s = inventoryEntries(k.all);
    CHECK(s.size() == 2);
    CHECK(s[0].state == StackState::Unsecured && s[0].count == 999);
    CHECK(s[1].count == 201);
    const std::vector<InventoryEntry> stored = storageEntries(k.all);
    CHECK(stored.size() == 1 && stored[0].state == StackState::Stored && stored[0].count == 3);
}

TEST_CASE("Inventario: lo puesto no ocupa espacio y lo que pasa del limite se marca sin perderse") {
    Pack k;
    InventoryConfig cfg;
    cfg.slots = 1;
    const int worn = k.blade();
    k.loadout[GearSlot::Blade] = worn;
    CHECK(usedSlots(k.all, cfg) == 0);
    k.materials.collect("a", 5);
    k.materials.collect("b", 5);
    const std::vector<InventoryEntry> s = inventoryEntries(k.all, cfg);
    CHECK(s.size() == 2 && !s[0].overflow && s[1].overflow);
}

TEST_CASE("Inventario: con los espacios llenos solo caben unidades en pilas a medias") {
    Pack k;
    InventoryConfig cfg;
    cfg.slots = 2;
    cfg.maxStack = 10;
    CHECK(materialRoom(k.all, "a", cfg) == 20);
    k.materials.collect("a", 7);
    CHECK(materialRoom(k.all, "a", cfg) == 13);
    k.materials.collect("b", 10);
    CHECK(materialRoom(k.all, "a", cfg) == 3);
    CHECK(materialRoom(k.all, "b", cfg) == 0);
    CHECK(materialRoom(k.all, "c", cfg) == 0);
}

TEST_CASE("Almacen: guardar y sacar equipo y suministros") {
    Pack k;
    InventoryConfig cfg;
    cfg.slots = 1;
    const int a = k.blade();
    k.loadout[GearSlot::Blade] = a;
    CHECK(storeGear(k.all, a) == MoveResult::Worn);
    k.loadout[GearSlot::Blade] = 0;
    CHECK(storeGear(k.all, a) == MoveResult::Ok);
    CHECK(equip(k.gear, k.loadout, a, k.p).block == EquipBlock::Stored);
    CHECK(addSupply(k.all, kMinorPotion, 3, cfg) == 3);
    CHECK(takeGear(k.all, a, cfg) == MoveResult::NoRoom);
    CHECK(storeSupply(k.all, kMinorPotion, 5) == MoveResult::NotFound);
    CHECK(storeSupply(k.all, kMinorPotion, 3) == MoveResult::Ok);
    CHECK(takeGear(k.all, a, cfg) == MoveResult::Ok);
    CHECK(takeSupply(k.all, kMinorPotion, 1, cfg) == MoveResult::NoRoom);
    CHECK(equip(k.gear, k.loadout, a, k.p).ok());
}

TEST_CASE("Botin: monedas, equipo de verdad, suministros y materiales van cada uno a su sitio") {
    Pack k;
    Random rng(3);
    const PickupResult r = pickUpLoot({{"Monedas", 5}, {"Espada de bronce", 2}, {kMinorPotion, 1}, {"Hueso", 2}, {"Armadura pesada de bronce", 1}},
                                      true, k.p, k.all, rng);
    CHECK(r.coins == 5);
    CHECK(r.gear.size() == 3);  // Hoja, empuñadura y una de las tres piezas de armadura
    CHECK(k.gear.find(r.gear[0])->def == "hoja_bronce" && k.gear.find(r.gear[1])->def == "empunadura_pino_una_mano");
    CHECK(isArmour(findGear(k.gear.find(r.gear[2])->def)->slot));
    CHECK(!k.gear.find(r.gear[0])->crafted);
    CHECK(countOf(k.supplies.carried, kMinorPotion) == 1);
    CHECK(countOf(k.materials.carried(), "Hueso") == 2 && totalCount(k.materials.carried()) == 2);
    CHECK(r.lost.empty() && !r.sentToStorage);
}

TEST_CASE("Botin: con el inventario lleno el equipo va al almacen y el material sobrante se queda") {
    Pack k;
    Random rng(3);
    InventoryConfig cfg;
    cfg.slots = 1;
    cfg.maxStack = 5;
    const PickupResult r = pickUpLoot({{"Hueso", 8}, {"Guanteletes grandes de bronce", 1}, {kMinorPotion, 1}}, false, k.p, k.all, rng, cfg);
    CHECK(countOf(r.materials, "Hueso") == 5 && countOf(r.lost, "Hueso") == 3);
    CHECK(r.sentToStorage && k.gear.find(r.gear[0])->stored);
    CHECK(countOf(k.supplies.stored, kMinorPotion) == 1);
}

TEST_CASE("Botin: el equipo de enemigos rara vez trae propiedades y el Unico es fijo al 0,01 % cerca de tu nivel") {
    Progression p{defaultProgressionConfig()};
    Random rng(11);
    int common = 0, unique = 0;
    const int n = 200000;
    for (int i = 0; i < n; ++i) {
        const Rarity r = rollGearDrop("Guanteletes grandes de bronce", false, p, rng).front().rarity;
        common += r == Rarity::Common;
        unique += r == Rarity::Unique;
    }
    CHECK(common > n * 0.94 && common < n * 0.96);
    CHECK(unique > 5 && unique < 40);
    GearDropConfig always;
    always.uniqueChance = 1;
    CHECK(rollGearDrop("Guanteletes grandes de bronce", false, p, rng, always).front().rarity == Rarity::Unique);
    p.restoreXp(Skill::Attack, 1e12, {});
    CHECK(rollGearDrop("Guanteletes grandes de bronce", false, p, rng, always).front().rarity != Rarity::Unique);
    CHECK(rollGearDrop("Hueso", false, p, rng).empty());
}

TEST_CASE("Conjuntos: guardan arma, armadura y habilidades, y piden que todo este en el inventario") {
    Pack k;
    AbilityBook book;
    PresetList list{};
    const int blade = k.blade();
    const int grip = addGear(k.all, GearItem{0, "empunadura_pino_una_mano"});
    k.loadout[GearSlot::Blade] = blade;
    k.loadout[GearSlot::Grip] = grip;
    const AbilityDef* core = nullptr;
    for (const AbilityDef* d : abilitiesOf(WeaponFamily::Sword)) {
        if (!core && isSlottable(*d) && AbilityBook::unlocked(*d, 1)) core = d;
    }
    CHECK(core && book.equip(WeaponFamily::Sword, 1, *core, 1));
    list[1] = makePreset(k.loadout, WeaponFamily::Sword, book);
    CHECK(inPreset(list, blade) && !inPreset(list, 99));
    CHECK(nextPreset(list, -1) == 1 && nextPreset(list, 1) == -1 && nextPreset(list, 2) == 1);

    k.loadout = Loadout{};
    book.unequip(WeaponFamily::Sword, 1);
    WeaponFamily family = WeaponFamily::Gauntlets;
    CHECK(storeGear(k.all, grip) == MoveResult::Ok);
    CHECK(checkPreset(list[1], k.gear, k.p).stored.size() == 1);
    CHECK(!applyPreset(list[1], k.gear, k.p, k.loadout, family, book) && k.loadout[GearSlot::Blade] == 0);
    CHECK(takeGear(k.all, grip) == MoveResult::Ok);
    CHECK(applyPreset(list[1], k.gear, k.p, k.loadout, family, book));
    CHECK(family == WeaponFamily::Sword && k.loadout.swordReady() && book.slotId(WeaponFamily::Sword, 1) == core->id);
    CHECK(checkPreset(list[0], k.gear, k.p).empty);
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
