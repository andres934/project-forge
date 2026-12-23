#include "Test.h"

#include "forge/Abilities.h"
#include "forge/Inventory.h"
#include "forge/Presets.h"
#include "forge/Recovery.h"
#include "forge/Save.h"
#include "forge/Stamina.h"
#include "forge/Trade.h"

#include <cmath>

using namespace forge;

namespace {
bool near(double a, double b) { return std::abs(a - b) < 1e-9; }
const RecoveryDef& def(const char* id) {
    static const RecoveryConfig cfg;
    return *findRecovery(id, cfg);
}
struct Pack {
    Expedition materials;
    GearBag gear;
    Loadout loadout;
    Supplies supplies;
    Progression p{defaultProgressionConfig()};
    Belongings all{materials, gear, loadout, supplies};
};
} // namespace

TEST_CASE("Recuperacion: la pocion cura al momento y el alimento poco a poco, cada uno con su espera") {
    RecoveryState r;
    CHECK(near(r.consume(def(kMinorPotion)).health, 0.35) && !r.recovering());
    CHECK(!r.ready(RecoveryKind::Potion) && r.ready(RecoveryKind::Food));
    CHECK(near(r.consume(def(kTravelBread)).health, 0) && r.recovering());
    double health = 0;
    for (int i = 0; i < 1000; ++i) health += r.tick(0.02).health;
    CHECK(near(health, 0.30) && !r.recovering());
    CHECK(r.ready(RecoveryKind::Potion));
    r.consume(def(kTravelBread));
    r.stopEffect();
    CHECK(near(r.tick(1).health, 0));
}

TEST_CASE("Recuperacion: solo se toma si sirve de algo") {
    CHECK(!wouldRecover(def(kMinorPotion), 1.0, 0.2) && wouldRecover(def(kMinorPotion), 0.9, 1.0));
    CHECK(!wouldRecover(def(kDriedMeat), 0.2, 1.0) && wouldRecover(def(kDriedMeat), 1.0, 0.5));
}

TEST_CASE("Recuperacion: todo el catalogo es un suministro y lo vende el comerciante") {
    const TradeConfig trade;
    for (const RecoveryDef& d : RecoveryConfig{}.items) {
        CHECK(isRecovery(d.id) && findSupply(d.id) && findSupply(d.id)->kind == SupplyKind::Recovery);
        CHECK(findWare(d.id, trade) != nullptr);
    }
    CHECK(!isRecovery("Hueso"));
}

TEST_CASE("Estamina: un alimento la recupera y saca del agotamiento sin contar como ciclo") {
    Stamina s(100, 25);
    s.trySpend(100);
    CHECK(s.exhausted());
    s.restore(60);
    CHECK(s.exhausted() && near(s.current(), 60));
    s.restore(60);
    CHECK(!s.exhausted() && near(s.current(), 100) && s.takeCompletedCycles() == 0);
}

TEST_CASE("Accesos directos: un objeto ocupa el mismo sitio con las dos armas y no pierde la habilidad que habia") {
    AbilityBook book;
    CHECK(book.config().slots == 8);
    const AbilityDef& stab = *findAbility("estocada");
    CHECK(book.equip(WeaponFamily::Sword, 0, stab, 1));
    CHECK(!book.equipItem(0, "Hueso") && !book.equipItem(8, kMinorPotion));
    CHECK(book.equipItem(0, kMinorPotion));
    CHECK(book.slotItem(0) == kMinorPotion && book.slot(WeaponFamily::Sword, 0) == nullptr);
    CHECK(book.slotId(WeaponFamily::Gauntlets, 0) == book.slotId(WeaponFamily::Sword, 0));
    CHECK(book.slot(WeaponFamily::Sword, 1) == &stab);

    // Volver a ponerlo en otro sitio lo mueve; moverlo desde un arma lo mueve en las dos.
    CHECK(book.equipItem(7, kMinorPotion) && book.slotItem(0).empty() && book.slotItem(7) == kMinorPotion);
    CHECK(book.swapSlots(WeaponFamily::Sword, 7, 1));
    CHECK(book.slotItem(1) == kMinorPotion && book.slot(WeaponFamily::Sword, 7) == &stab);
    CHECK(book.slotId(WeaponFamily::Gauntlets, 1) == itemSlotId(kMinorPotion));

    // Otro objeto lo sustituye; una habilidad encima, también, y quitarlo lo quita de las dos.
    CHECK(book.equipItem(1, kTravelBread) && book.slotItem(1) == kTravelBread);
    CHECK(book.equip(WeaponFamily::Sword, 1, stab, 1));
    CHECK(book.slotItem(1).empty() && book.slotId(WeaponFamily::Gauntlets, 1).empty());
    book.equipItem(4, kTravelBread);
    book.unequip(WeaponFamily::Gauntlets, 4);
    CHECK(book.slotId(WeaponFamily::Sword, 4).empty());
}

TEST_CASE("Accesos directos: las habilidades nuevas solo entran solas en los cuatro primeros") {
    AbilityBook book;
    book.equipItem(1, kMinorPotion);
    book.autoEquip(WeaponFamily::Sword, 99);
    for (int i = 0; i < 4; ++i) CHECK(!book.slotId(WeaponFamily::Sword, i).empty());
    for (int i = 4; i < 8; ++i) CHECK(book.slotId(WeaponFamily::Sword, i).empty());
    CHECK(book.slotItem(1) == kMinorPotion && book.freeSlot(WeaponFamily::Sword) == 4);
}

TEST_CASE("Accesos directos: los objetos se guardan con la partida y los conjuntos no los mueven") {
    Pack k;
    AbilityBook book;
    const AbilityDef& stab = *findAbility("estocada");
    CHECK(book.equip(WeaponFamily::Sword, 0, stab, 1));
    const Preset preset = makePreset(k.loadout, WeaponFamily::Gauntlets, book);
    book.equipItem(0, kDriedMeat);
    book.equipItem(6, kMinorPotion);
    WeaponFamily family = WeaponFamily::Gauntlets;
    CHECK(applyPreset(preset, k.gear, k.p, k.loadout, family, book));
    CHECK(book.slotItem(0) == kDriedMeat && book.slotItem(6) == kMinorPotion);
    CHECK(book.slot(WeaponFamily::Sword, 1) == &stab);
    for (const auto& row : makePreset(k.loadout, family, book).abilities) {
        for (const std::string& id : row) CHECK(itemOfSlotId(id).empty());
    }

    SaveData save;
    for (int i = 0; i < 8; ++i) {
        save.abilitySlots[0][static_cast<std::size_t>(i)] = book.slotId(WeaponFamily::Gauntlets, i);
        save.abilitySlots[1][static_cast<std::size_t>(i)] = book.slotId(WeaponFamily::Sword, i);
    }
    const LoadResult loaded = parseSave(serializeSave(save));
    AbilityBook copy;
    CHECK(copy.restore({}, loaded.data.abilitySlots).empty());
    for (int i = 0; i < 8; ++i) CHECK(copy.slotId(WeaponFamily::Sword, i) == book.slotId(WeaponFamily::Sword, i));
    std::array<std::array<std::string, 8>, 2> old{};
    old[1][3] = "objeto:Pastel retirado";
    CHECK(copy.restore({}, old).size() == 1 && copy.slotItem(3).empty());
}

TEST_CASE("Inventario: quitarse una pieza la devuelve si hay sitio") {
    Pack k;
    InventoryConfig cfg;
    cfg.slots = 1;
    const int uid = addGear(k.all, GearBag::starterGauntlets(), cfg);
    CHECK(equip(k.gear, k.loadout, uid, k.p).ok());
    k.materials.collect("Hueso", 1);
    CHECK(unequipGear(k.all, GearSlot::Gauntlets, cfg) == MoveResult::NoRoom && k.loadout.wears(uid));
    k.materials.secure();
    CHECK(unequipGear(k.all, GearSlot::Gauntlets, cfg) == MoveResult::Ok && !k.loadout.wears(uid));
    CHECK(unequipGear(k.all, GearSlot::Gauntlets, cfg) == MoveResult::NotFound);
    CHECK(usedSlots(k.all, cfg) == 1);
    CHECK(buildWeapon(k.gear, k.loadout, WeaponFamily::Gauntlets).weight == 0);
}

TEST_CASE("Inventario: tirar no toca lo puesto, lo de un conjunto ni el almacen") {
    Pack k;
    AbilityBook book;
    PresetList presets{};
    const int uid = addGear(k.all, GearBag::starterGauntlets());
    k.loadout[GearSlot::Gauntlets] = uid;
    CHECK(discardGear(k.all, uid, presets) == MoveResult::Worn);
    presets[0] = makePreset(k.loadout, WeaponFamily::Gauntlets, book);
    k.loadout[GearSlot::Gauntlets] = 0;
    CHECK(discardGear(k.all, uid, presets) == MoveResult::InPreset);
    presets[0] = Preset{};
    storeGear(k.all, uid);
    CHECK(discardGear(k.all, uid, presets) == MoveResult::NotFound);
    takeGear(k.all, uid);
    CHECK(discardGear(k.all, uid, presets) == MoveResult::Ok && k.gear.find(uid) == nullptr);

    k.materials.collect("Hueso", 5);
    k.materials.secure();
    k.materials.collect("Hueso", 3);
    const InventoryEntry bones = inventoryEntries(k.all).front();
    CHECK(discardStack(k.all, bones, 4) == MoveResult::NotFound);
    CHECK(discardStack(k.all, bones, 3) == MoveResult::Ok);
    CHECK(k.materials.available("Hueso") == 5 && inventoryEntries(k.all).empty());
    addSupply(k.all, kMinorPotion, 2);
    CHECK(discardStack(k.all, inventoryEntries(k.all).front(), 1) == MoveResult::Ok);
    CHECK(countOf(k.supplies.carried, kMinorPotion) == 1);
}

TEST_CASE("Inventario: filtrar y ordenar solo cambia lo que se ve") {
    Pack k;
    k.materials.collect("Resina", 2);
    k.materials.collect("Hueso", 9);
    addSupply(k.all, kMinorPotion, 4);
    addSupply(k.all, planItem("corte_fino_pino"), 1);
    GearItem rare = GearBag::starterGauntlets();
    rare.rarity = Rarity::Rare;
    addGear(k.all, GearItem{0, "yelmo_bronce"});
    const int best = addGear(k.all, rare);
    const std::vector<InventoryEntry> all = inventoryEntries(k.all);
    auto view = [&](InventoryFilter f, InventorySort s) { return arrangeEntries(all, k.gear, f, s); };
    CHECK(view(InventoryFilter::All, InventorySort::Kind).size() == all.size());
    CHECK(view(InventoryFilter::All, InventorySort::Kind).front().id == "Hueso");
    CHECK(view(InventoryFilter::Gear, InventorySort::Kind).front().uid == best);  // Guanteletes antes que cabeza
    CHECK(view(InventoryFilter::All, InventorySort::Rarity).front().uid == best);
    CHECK(view(InventoryFilter::All, InventorySort::Amount).front().id == "Hueso");
    CHECK(view(InventoryFilter::Recovery, InventorySort::Name).size() == 1);
    CHECK(view(InventoryFilter::Materials, InventorySort::Name).size() == 2);
    for (const InventoryEntry& e : view(InventoryFilter::Plans, InventorySort::Name)) CHECK(findSupply(e.id)->kind == SupplyKind::Plan);
}
