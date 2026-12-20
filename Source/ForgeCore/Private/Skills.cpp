#include "forge/Skills.h"

#include <cstring>

namespace forge {

SkillCategory categoryOf(Skill s) {
    switch (s) {
        case Skill::Attack:
        case Skill::Strength:
        case Skill::Defence:
        case Skill::Archery:
        case Skill::Magic: return SkillCategory::Combat;
        case Skill::Agility:
        case Skill::Endurance:
        case Skill::Vitality: return SkillCategory::Physical;
        case Skill::Mining:
        case Skill::Woodcutting:
        case Skill::Fishing:
        case Skill::Herbalism:
        case Skill::Skinning: return SkillCategory::Gathering;
        case Skill::Smithing:
        case Skill::Carpentry:
        case Skill::Crafting:
        case Skill::Alchemy:
        case Skill::Cooking:
        case Skill::Enchanting: return SkillCategory::Crafting;
        default: return SkillCategory::Affinity;
    }
}

const char* skillName(Skill s) {
    switch (s) {
        case Skill::Attack: return "Ataque";
        case Skill::Strength: return "Fuerza";
        case Skill::Defence: return "Defensa";
        case Skill::Archery: return "Arqueria";
        case Skill::Magic: return "Magia";
        case Skill::Agility: return "Agilidad";
        case Skill::Endurance: return "Resistencia";
        case Skill::Vitality: return "Vitalidad";
        case Skill::Mining: return "Mineria";
        case Skill::Woodcutting: return "Tala";
        case Skill::Fishing: return "Pesca";
        case Skill::Herbalism: return "Herboristeria";
        case Skill::Skinning: return "Desuello";
        case Skill::Smithing: return "Herreria";
        case Skill::Carpentry: return "Carpinteria";
        case Skill::Crafting: return "Artesania";
        case Skill::Alchemy: return "Alquimia";
        case Skill::Cooking: return "Cocina";
        case Skill::Enchanting: return "Encantamiento";
        case Skill::AffinityGauntlets: return "Afinidad guanteletes";
        case Skill::AffinitySword: return "Afinidad espada";
        case Skill::Count: break;
    }
    return "?";
}

const char* skillKey(Skill s) {
    switch (s) {
        case Skill::Attack: return "ataque";
        case Skill::Strength: return "fuerza";
        case Skill::Defence: return "defensa";
        case Skill::Archery: return "arqueria";
        case Skill::Magic: return "magia";
        case Skill::Agility: return "agilidad";
        case Skill::Endurance: return "resistencia";
        case Skill::Vitality: return "vitalidad";
        case Skill::Mining: return "mineria";
        case Skill::Woodcutting: return "tala";
        case Skill::Fishing: return "pesca";
        case Skill::Herbalism: return "herboristeria";
        case Skill::Skinning: return "desuello";
        case Skill::Smithing: return "herreria";
        case Skill::Carpentry: return "carpinteria";
        case Skill::Crafting: return "artesania";
        case Skill::Alchemy: return "alquimia";
        case Skill::Cooking: return "cocina";
        case Skill::Enchanting: return "encantamiento";
        case Skill::AffinityGauntlets: return "afinidad_guanteletes";
        case Skill::AffinitySword: return "afinidad_espada";
        case Skill::Count: break;
    }
    return "?";
}

Skill skillFromKey(const char* key) {
    for (std::size_t i = 0; i < kSkillCount; ++i) {
        const Skill s = static_cast<Skill>(i);
        if (std::strcmp(skillKey(s), key) == 0) return s;
    }
    return Skill::Count;
}

bool isAffinity(Skill s) { return categoryOf(s) == SkillCategory::Affinity; }

bool isInMvp1(Skill s) {
    switch (s) {
        case Skill::Attack:
        case Skill::Strength:
        case Skill::Defence:
        case Skill::Agility:
        case Skill::Endurance:
        case Skill::Vitality:
        case Skill::Mining:
        case Skill::Woodcutting:
        case Skill::Smithing:
        case Skill::Carpentry:
        case Skill::AffinityGauntlets:
        case Skill::AffinitySword: return true;
        default: return false;
    }
}

} // namespace forge
