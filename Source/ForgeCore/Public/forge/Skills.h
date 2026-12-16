// Disciplinas y afinidades (GDD 1.1, 1.2 y 1.4.1).
// Cada una tiene su propio nivel y XP; no existe XP general.
#pragma once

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

SkillCategory categoryOf(Skill s);
const char* skillName(Skill s);
bool isAffinity(Skill s);

// Las 10 disciplinas jugables en MVP1 (Parte IV) más las dos afinidades.
bool isInMvp1(Skill s);

template <typename T>
using PerSkill = std::array<T, kSkillCount>;

} // namespace forge
