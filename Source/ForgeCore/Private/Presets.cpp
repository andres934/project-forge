#include "forge/Presets.h"

namespace forge {

namespace {
constexpr WeaponFamily kFamilies[2] = {WeaponFamily::Gauntlets, WeaponFamily::Sword};
}

Preset makePreset(const Loadout& loadout, WeaponFamily family, const AbilityBook& abilities) {
    Preset p;
    p.used = true;
    p.family = family;
    p.loadout = loadout;
    for (std::size_t f = 0; f < 2; ++f) {
        for (int i = 0; i < kMaxSlots; ++i) {
            const std::string& id = abilities.slotId(kFamilies[f], i);
            if (itemOfSlotId(id).empty()) p.abilities[f][static_cast<std::size_t>(i)] = id;
        }
    }
    return p;
}

bool inPreset(const PresetList& presets, int uid) {
    for (const Preset& p : presets) {
        if (p.used && p.loadout.wears(uid)) return true;
    }
    return false;
}

PresetCheck checkPreset(const Preset& preset, const GearBag& gear, const Progression& p) {
    PresetCheck c;
    c.empty = !preset.used;
    for (int uid : preset.loadout.slots) {
        if (uid == 0) continue;
        const GearItem* item = gear.find(uid);
        if (!item) {
            ++c.missing;
            continue;
        }
        const EquipBlock block = checkEquip(*item, p).block;
        if (block == EquipBlock::Stored) c.stored.push_back(uid);
        else if (block == EquipBlock::Level) c.level.push_back(uid);
        else if (block == EquipBlock::Unknown) ++c.missing;
    }
    return c;
}

bool applyPreset(const Preset& preset, const GearBag& gear, const Progression& p, Loadout& loadout, WeaponFamily& family, AbilityBook& abilities) {
    if (!checkPreset(preset, gear, p).ok()) return false;
    loadout = preset.loadout;
    family = preset.family == WeaponFamily::Sword && !loadout.swordReady() ? WeaponFamily::Gauntlets : preset.family;
    for (std::size_t f = 0; f < 2; ++f) {
        const WeaponFamily weapon = kFamilies[f];
        const int level = p.level(affinityOf(weapon));
        abilities.clearAbilities(weapon);
        // Cada habilidad a su sitio; si ahora lo ocupa un objeto, después, al primero que quede libre.
        std::vector<const AbilityDef*> displaced;
        for (int i = 0; i < kMaxSlots; ++i) {
            const AbilityDef* def = findAbility(preset.abilities[f][static_cast<std::size_t>(i)]);
            if (!def) continue;
            if (abilities.slotItem(i).empty()) abilities.equip(weapon, i, *def, level);
            else displaced.push_back(def);
        }
        for (const AbilityDef* def : displaced) {
            const int free = abilities.freeSlot(weapon);
            if (free >= 0) abilities.equip(weapon, free, *def, level);
        }
    }
    return true;
}

int nextPreset(const PresetList& presets, int current) {
    const int count = static_cast<int>(kPresetCount);
    for (int step = 1; step <= count; ++step) {
        const int i = ((current < 0 ? -1 : current) + step) % count;
        if (i != current && presets[static_cast<std::size_t>(i)].used) return i;
    }
    return -1;
}

} // namespace forge
