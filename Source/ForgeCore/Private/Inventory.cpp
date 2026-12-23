#include "forge/Inventory.h"

#include "forge/Crafting.h"

#include <algorithm>
#include <array>

namespace forge {

// ---------------------------------------------------------------- Suministros

std::string planItem(const std::string& recipeId) {
    const RecipeDef* r = findRecipe(recipeId);
    return "Plano: " + (r ? r->name : recipeId);
}

const std::vector<SupplyDef>& supplyCatalog() {
    static const std::vector<SupplyDef> catalog = [] {
        std::vector<SupplyDef> c;
        for (const RecoveryDef& r : RecoveryConfig{}.items) c.push_back({r.id, SupplyKind::Recovery, ""});
        for (const RecipeDef& r : recipeCatalog()) {
            if (r.needsPlan) c.push_back({planItem(r.id), SupplyKind::Plan, r.id});
        }
        return c;
    }();
    return catalog;
}

const SupplyDef* findSupply(const std::string& id) {
    for (const SupplyDef& d : supplyCatalog()) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

// ---------------------------------------------------------------- Contenido

const char* stackStateName(StackState s) {
    switch (s) {
        case StackState::Unsecured: return "sin asegurar";
        case StackState::Dungeon: return "botin de mazmorra";
        case StackState::Kept: return "contigo";
        case StackState::Stored: return "en el almacen";
    }
    return "?";
}

namespace {

void addStacks(std::vector<InventoryEntry>& out, const MaterialList& list, EntryKind kind, StackState state, int perStack) {
    for (const MaterialStack& m : list) {
        for (int left = m.count; left > 0; left -= perStack) out.push_back({kind, m.id, 0, std::min(left, perStack), state, false});
    }
}

int stackSize(const InventoryConfig& cfg) { return std::max(1, cfg.maxStack); }

int roomIn(const Belongings& b, const MaterialList& list, const std::string& id, const InventoryConfig& cfg) {
    const int perStack = stackSize(cfg);
    const int partial = countOf(list, id) % perStack;
    const int free = std::max(0, cfg.slots - usedSlots(b, cfg));
    return free * perStack + (partial > 0 ? perStack - partial : 0);
}

bool removeFrom(MaterialList& list, const std::string& id, int count) {
    if (count <= 0 || countOf(list, id) < count) return false;
    for (MaterialStack& s : list) {
        if (s.id == id) s.count -= count;
    }
    std::erase_if(list, [](const MaterialStack& s) { return s.count <= 0; });
    return true;
}

} // namespace

std::vector<InventoryEntry> inventoryEntries(const Belongings& b, const InventoryConfig& cfg) {
    std::vector<InventoryEntry> out;
    addStacks(out, b.materials.carried(), EntryKind::Material, StackState::Unsecured, stackSize(cfg));
    addStacks(out, b.materials.dungeonLoot(), EntryKind::Material, StackState::Dungeon, stackSize(cfg));
    addStacks(out, b.supplies.carried, EntryKind::Supply, StackState::Kept, stackSize(cfg));
    for (const GearItem& g : b.gear.items()) {
        if (!g.stored && !b.loadout.wears(g.uid)) out.push_back({EntryKind::Gear, g.def, g.uid, 1, StackState::Kept, false});
    }
    for (std::size_t i = 0; i < out.size(); ++i) out[i].overflow = static_cast<int>(i) >= cfg.slots;
    return out;
}

std::vector<InventoryEntry> storageEntries(const Belongings& b, const InventoryConfig& cfg) {
    std::vector<InventoryEntry> out;
    addStacks(out, b.materials.secured(), EntryKind::Material, StackState::Stored, stackSize(cfg));
    addStacks(out, b.supplies.stored, EntryKind::Supply, StackState::Stored, stackSize(cfg));
    for (const GearItem& g : b.gear.items()) {
        if (g.stored) out.push_back({EntryKind::Gear, g.def, g.uid, 1, StackState::Stored, false});
    }
    return out;
}

int usedSlots(const Belongings& b, const InventoryConfig& cfg) { return static_cast<int>(inventoryEntries(b, cfg).size()); }

int materialRoom(const Belongings& b, const std::string& id, const InventoryConfig& cfg) {
    return roomIn(b, b.materials.inDungeon() ? b.materials.dungeonLoot() : b.materials.carried(), id, cfg);
}

int supplyRoom(const Belongings& b, const std::string& id, const InventoryConfig& cfg) { return roomIn(b, b.supplies.carried, id, cfg); }

bool gearRoom(const Belongings& b, const InventoryConfig& cfg) { return usedSlots(b, cfg) < cfg.slots; }

// ---------------------------------------------------------------- Ordenar y filtrar

const char* inventoryFilterName(InventoryFilter f) {
    switch (f) {
        case InventoryFilter::All: return "Todo";
        case InventoryFilter::Materials: return "Materiales";
        case InventoryFilter::Gear: return "Equipo";
        case InventoryFilter::Recovery: return "Curacion";
        case InventoryFilter::Plans: return "Planos";
        case InventoryFilter::Count: break;
    }
    return "?";
}

const char* inventorySortName(InventorySort s) {
    switch (s) {
        case InventorySort::Kind: return "tipo";
        case InventorySort::Name: return "nombre";
        case InventorySort::Rarity: return "rareza";
        case InventorySort::Amount: return "cantidad";
        case InventorySort::Count: break;
    }
    return "?";
}

bool passesFilter(const InventoryEntry& e, InventoryFilter f) {
    const SupplyDef* supply = e.kind == EntryKind::Supply ? findSupply(e.id) : nullptr;
    switch (f) {
        case InventoryFilter::Materials: return e.kind == EntryKind::Material;
        case InventoryFilter::Gear: return e.kind == EntryKind::Gear;
        case InventoryFilter::Recovery: return supply && supply->kind == SupplyKind::Recovery;
        case InventoryFilter::Plans: return supply && supply->kind == SupplyKind::Plan;
        case InventoryFilter::All:
        case InventoryFilter::Count: break;
    }
    return true;
}

std::string entryName(const InventoryEntry& e) {
    const GearDef* d = e.kind == EntryKind::Gear ? findGear(e.id) : nullptr;
    return d ? d->name : e.id;
}

std::vector<InventoryEntry> arrangeEntries(std::vector<InventoryEntry> entries, const GearBag& bag, InventoryFilter filter, InventorySort sort) {
    std::erase_if(entries, [&](const InventoryEntry& e) { return !passesFilter(e, filter); });
    // Clave de orden: cuanto menor, antes. Lo que no es equipo va detrás al ordenar por rareza.
    auto key = [&](const InventoryEntry& e) -> std::array<double, 2> {
        const GearItem* item = e.kind == EntryKind::Gear ? bag.find(e.uid) : nullptr;
        switch (sort) {
            case InventorySort::Kind: {
                const GearDef* d = item ? findGear(item->def) : nullptr;
                const double group = e.kind == EntryKind::Material ? 0 : e.kind == EntryKind::Supply ? 1 : 2;
                return {group, d ? static_cast<double>(d->slot) : 0.0};
            }
            case InventorySort::Rarity: return item ? std::array<double, 2>{-1.0 - static_cast<double>(item->rarity), -item->quality} : std::array<double, 2>{0, 0};
            case InventorySort::Amount: return {-static_cast<double>(e.count), 0};
            case InventorySort::Name:
            case InventorySort::Count: break;
        }
        return {0, 0};
    };
    std::stable_sort(entries.begin(), entries.end(), [&](const InventoryEntry& a, const InventoryEntry& b) {
        const std::array<double, 2> ka = key(a), kb = key(b);
        return ka != kb ? ka < kb : entryName(a) < entryName(b);
    });
    return entries;
}

// ---------------------------------------------------------------- Almacén

MoveResult storeGear(Belongings& b, int uid) {
    GearItem* item = b.gear.find(uid);
    if (!item || item->stored) return MoveResult::NotFound;
    if (b.loadout.wears(uid)) return MoveResult::Worn;
    item->stored = true;
    return MoveResult::Ok;
}

MoveResult takeGear(Belongings& b, int uid, const InventoryConfig& cfg) {
    GearItem* item = b.gear.find(uid);
    if (!item || !item->stored) return MoveResult::NotFound;
    if (!gearRoom(b, cfg)) return MoveResult::NoRoom;
    item->stored = false;
    return MoveResult::Ok;
}

MoveResult storeSupply(Belongings& b, const std::string& id, int count) {
    if (!removeFrom(b.supplies.carried, id, count)) return MoveResult::NotFound;
    addMaterials(b.supplies.stored, id, count);
    return MoveResult::Ok;
}

MoveResult takeSupply(Belongings& b, const std::string& id, int count, const InventoryConfig& cfg) {
    if (count <= 0 || countOf(b.supplies.stored, id) < count) return MoveResult::NotFound;
    count = std::min(count, supplyRoom(b, id, cfg));
    if (count <= 0) return MoveResult::NoRoom;
    removeFrom(b.supplies.stored, id, count);
    addMaterials(b.supplies.carried, id, count);
    return MoveResult::Ok;
}

MoveResult unequipGear(Belongings& b, GearSlot slot, const InventoryConfig& cfg) {
    if (slot >= GearSlot::Count || !b.gear.find(b.loadout[slot])) return MoveResult::NotFound;
    if (!gearRoom(b, cfg)) return MoveResult::NoRoom;
    b.loadout[slot] = 0;
    return MoveResult::Ok;
}

MoveResult discardGear(Belongings& b, int uid, const PresetList& presets) {
    const GearItem* item = b.gear.find(uid);
    if (!item || item->stored) return MoveResult::NotFound;
    if (b.loadout.wears(uid)) return MoveResult::Worn;
    if (inPreset(presets, uid)) return MoveResult::InPreset;
    b.gear.remove(uid);
    return MoveResult::Ok;
}

MoveResult discardStack(Belongings& b, const InventoryEntry& entry, int count) {
    if (entry.kind == EntryKind::Gear || entry.state == StackState::Stored) return MoveResult::NotFound;
    const bool done = entry.kind == EntryKind::Supply ? removeFrom(b.supplies.carried, entry.id, count)
                                                      : b.materials.discard(entry.id, count, entry.state == StackState::Dungeon);
    return done ? MoveResult::Ok : MoveResult::NotFound;
}

int addGear(Belongings& b, GearItem item, const InventoryConfig& cfg) {
    item.stored = !gearRoom(b, cfg);
    return b.gear.add(std::move(item));
}

int addSupply(Belongings& b, const std::string& id, int count, const InventoryConfig& cfg) {
    const int fits = std::clamp(supplyRoom(b, id, cfg), 0, std::max(0, count));
    addMaterials(b.supplies.carried, id, fits);
    addMaterials(b.supplies.stored, id, count - fits);
    return fits;
}

// ---------------------------------------------------------------- Botín

PickupResult pickUpLoot(const std::vector<LootItem>& loot, bool elite, const Progression& p, Belongings& b, Random& rng,
                        const InventoryConfig& cfg, const GearDropConfig& drops, const GearConfig& gear) {
    PickupResult out;
    for (const LootItem& l : loot) {
        if (l.count <= 0) continue;
        if (l.item == kCoinItem) {
            out.coins += l.count;
            continue;
        }
        // Una pieza entera del enemigo es una sola, aunque el élite suelte más cantidad de lo demás.
        const std::vector<GearItem> pieces = rollGearDrop(l.item, elite, p, rng, drops, gear);
        for (const GearItem& piece : pieces) {
            const int uid = addGear(b, piece, cfg);
            if (uid == 0) continue;
            out.gear.push_back(uid);
            out.sentToStorage = out.sentToStorage || b.gear.find(uid)->stored;
        }
        if (!pieces.empty()) continue;
        if (findSupply(l.item)) {
            out.sentToStorage = addSupply(b, l.item, l.count, cfg) < l.count || out.sentToStorage;
            addMaterials(out.supplies, l.item, l.count);
            continue;
        }
        const int fits = std::min(l.count, materialRoom(b, l.item, cfg));
        b.materials.collect(l.item, fits);
        addMaterials(out.materials, l.item, fits);
        addMaterials(out.lost, l.item, l.count - fits);
    }
    return out;
}

} // namespace forge
