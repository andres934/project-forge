#include "forge/Weapons.h"

#include <algorithm>
#include <cctype>

namespace forge {

const char* familyName(WeaponFamily f) {
    switch (f) {
        case WeaponFamily::Gauntlets: return "guanteletes";
        case WeaponFamily::Sword: return "espada";
    }
    return "?";
}

const char* familyTitle(WeaponFamily f) {
    switch (f) {
        case WeaponFamily::Gauntlets: return "Guanteletes";
        case WeaponFamily::Sword: return "Espada";
    }
    return "?";
}

Skill affinityOf(WeaponFamily f) {
    return f == WeaponFamily::Sword ? Skill::AffinitySword : Skill::AffinityGauntlets;
}

const char* gripName(GripType g) {
    switch (g) {
        case GripType::OneHanded: return "una mano";
        case GripType::HandAndHalf: return "mano y media";
        case GripType::TwoHanded: return "dos manos";
    }
    return "?";
}

Weapon makeGauntlets(const GauntletConfig& cfg) {
    Weapon w;
    w.name = cfg.name;
    w.family = WeaponFamily::Gauntlets;
    w.profile.damage = cfg.damage;
    w.profile.strengthWeight = cfg.strengthWeight;
    w.profile.stability = cfg.stability;
    w.weight = cfg.weight;
    return w;
}

Weapon combineSword(const BladePart& blade, const GripPart& grip) {
    Weapon w;
    w.family = WeaponFamily::Sword;
    w.name = "Espada (" + blade.name + ", " + grip.name + ")";
    w.grip = grip.type;
    w.profile.damage = blade.damage * grip.damage;
    w.profile.strengthWeight = std::clamp(blade.strengthWeight, 0.0, 1.0);
    w.profile.stability = std::clamp(blade.stability + grip.stability, 0.0, 0.95);
    w.speed = std::max(0.1, grip.speed);
    w.impact = blade.impact * grip.impact;
    w.reach = blade.reach * grip.reach;
    w.parryWindow = grip.parryWindow;
    w.weight = blade.weight + grip.weight;
    w.bladeId = blade.id;
    w.gripId = grip.id;
    return w;
}

std::vector<BladePart> testBlades() {
    // Bronce (tier 1) y hierro (tier 2) del catálogo mínimo; valores ilustrativos.
    BladePart bronze{"hoja_bronce", "Hoja de bronce", 1, 13, 1.0, 1.0, 0.65, 1.0, 2.0};
    BladePart iron{"hoja_hierro", "Hoja de hierro", 2, 18, 1.1, 1.05, 0.7, 1.0, 2.4};
    return {bronze, iron};
}

std::vector<GripPart> testGrips() {
    // Una mano: rápida y ligera. Mano y media: equilibrada. Dos manos: lenta, contundente y estable.
    GripPart one{"empunadura_una_mano", "Empunadura de una mano", GripType::OneHanded, 1.08, 1.0, 0.95, 0.0, 0.0, 0.5, 1.0};
    GripPart half{"empunadura_mano_y_media", "Empunadura de mano y media", GripType::HandAndHalf, 1.0, 1.05, 1.05, 0.05, 0.02, 0.8, 1.05};
    GripPart two{"empunadura_dos_manos", "Empunadura de dos manos", GripType::TwoHanded, 0.88, 1.15, 1.25, 0.1, 0.03, 1.2, 1.12};
    return {one, half, two};
}

namespace {
std::string simplify(const std::string& in) {
    // Minúsculas sin espacios ni guiones bajos; las tildes en UTF-8 se dejan fuera (el usuario las puede omitir).
    std::string out;
    for (char c : in) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u >= 0x80 || c == ' ' || c == '_') continue;
        out.push_back(static_cast<char>(std::tolower(u)));
    }
    return out;
}

template <typename T>
const T* findPart(const std::vector<T>& parts, const std::string& query) {
    const std::string q = simplify(query);
    if (q.empty()) return nullptr;
    for (const T& p : parts) {
        if (p.id == query) return &p;
    }
    for (const T& p : parts) {
        if (simplify(p.id).find(q) != std::string::npos || simplify(p.name).find(q) != std::string::npos) return &p;
    }
    return nullptr;
}
} // namespace

const BladePart* findBlade(const std::vector<BladePart>& blades, const std::string& query) { return findPart(blades, query); }
const GripPart* findGrip(const std::vector<GripPart>& grips, const std::string& query) { return findPart(grips, query); }

const WeaponMoveset& movesetOf(WeaponFamily f) {
    static const WeaponMoveset gauntlets = gauntletMoveset();
    static const WeaponMoveset sword = swordMoveset();
    return f == WeaponFamily::Sword ? sword : gauntlets;
}

AttackAction applyWeapon(const AttackAction& action, const Weapon& weapon) {
    AttackAction a = action;
    const double speed = std::max(0.1, weapon.speed);
    a.windup /= speed;
    a.recovery /= speed;
    a.hitInterval /= speed;
    a.impact *= weapon.impact;
    a.reach *= weapon.reach;
    return a;
}

} // namespace forge
