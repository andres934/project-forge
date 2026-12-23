// Conjuntos guardados (GDD 3.4, hito 11): hasta 3, cada uno con el arma, la armadura y las habilidades activas (los objetos
// de los accesos directos no: se quedan donde están al cambiar). Lo que
// usa tiene que estar en el inventario, no en el almacén. Cambiar tarda un momento, sin pausa, y un golpe lo corta.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Abilities.h"
#include "forge/Gear.h"

#include <array>
#include <string>
#include <vector>

namespace forge {

constexpr std::size_t kPresetCount = 3;

struct Preset {
    bool used = false;
    WeaponFamily family = WeaponFamily::Gauntlets;
    Loadout loadout;
    std::array<std::array<std::string, 8>, 2> abilities{};  // Por familia de arma, como AbilityBook
};
using PresetList = std::array<Preset, kPresetCount>;

struct PresetConfig {
    double swapSeconds = 1.2;  // 1–1,5 s (3.4)
};

FORGECORE_API Preset makePreset(const Loadout& loadout, WeaponFamily family, const AbilityBook& abilities);
FORGECORE_API bool inPreset(const PresetList& presets, int uid);

struct PresetCheck {
    bool empty = false;
    std::vector<int> stored;   // uid de lo que está en el almacén
    std::vector<int> level;    // uid de lo que ya no puedes llevar
    int missing = 0;           // Piezas que ya no existen
    bool ok() const { return !empty && stored.empty() && level.empty() && missing == 0; }
};
FORGECORE_API PresetCheck checkPreset(const Preset& preset, const GearBag& gear, const Progression& p);

// Pone el equipo y las habilidades del conjunto. false (sin tocar nada) si checkPreset no lo permite.
FORGECORE_API bool applyPreset(const Preset& preset, const GearBag& gear, const Progression& p, Loadout& loadout, WeaponFamily& family,
                               AbilityBook& abilities);

// Siguiente conjunto usado después de current (para la tecla de cambio); -1 si no hay otro.
FORGECORE_API int nextPreset(const PresetList& presets, int current);

} // namespace forge
