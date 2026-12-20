// Disciplinas y afinidades (GDD 1.1, 1.2 y 1.4.1).
// Cada una tiene su propio nivel y XP; no existe XP general.
#pragma once

#include "forge/Export.h"
#include <array>
#include <cstddef>

namespace forge {

enum class Skill {
    // Combate
    Attack,
    Strength,
    Defence,
    Archery,
    Magic,
    // Físicas
    Agility,
    Endurance,  // Resistencia
    Vitality,
    // Recolección
    Mining,
    Woodcutting,
    Fishing,
    Herbalism,
    Skinning,
    // Fabricación
    Smithing,  // Incluye fundición
    Carpentry,
    Crafting,  // Artesanía
    Alchemy,
    Cooking,
    Enchanting,
    // Afinidades por familia de arma (MVP1: guanteletes y espada convencional)
    AffinityGauntlets,
    AffinitySword,
    Count
};

constexpr std::size_t kSkillCount = static_cast<std::size_t>(Skill::Count);
constexpr std::size_t kDisciplineCount = 19;  // Sin afinidades (nivel total, 1.4.1)

enum class SkillCategory { Combat, Physical, Gathering, Crafting, Affinity };

constexpr std::size_t index(Skill s) { return static_cast<std::size_t>(s); }

FORGECORE_API SkillCategory categoryOf(Skill s);
FORGECORE_API const char* skillName(Skill s);
// Clave estable para guardados y archivos («ataque», «afinidad_guanteletes»): no cambia aunque cambie el nombre en pantalla.
FORGECORE_API const char* skillKey(Skill s);
// Skill::Count si la clave no existe.
FORGECORE_API Skill skillFromKey(const char* key);
FORGECORE_API bool isAffinity(Skill s);

// Las 10 disciplinas jugables en MVP1 (Parte IV) más las dos afinidades.
FORGECORE_API bool isInMvp1(Skill s);

template <typename T>
using PerSkill = std::array<T, kSkillCount>;

} // namespace forge
