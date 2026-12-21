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
        for (int i = 0; i < abilities.config().slots; ++i) p.abilities[f][static_cast<std::size_t>(i)] = abilities.slotId(kFamilies[f], i);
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
        for (int i = 0; i < abilities.config().slots; ++i) abilities.unequip(weapon, i);
        for (int i = 0; i < abilities.config().slots; ++i) {
            const AbilityDef* def = findAbility(preset.abilities[f][static_cast<std::size_t>(i)]);
            if (def) abilities.equip(weapon, i, *def, level);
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
