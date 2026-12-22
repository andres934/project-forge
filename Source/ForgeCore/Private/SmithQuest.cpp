#include "forge/SmithQuest.h"

#include <algorithm>

namespace forge {

const std::vector<FirstWeapon>& firstWeapons() {
    static const std::vector<FirstWeapon> catalog = {
        {WeaponFamily::Gauntlets, "guanteletes_bronce", "", "unos guanteletes de bronce",
         "Una sola pieza de metal. Golpes rapidos y seguidos, muy cerca del enemigo.", "Ponte los guanteletes en el menu (Tab, Equipo)"},
        {WeaponFamily::Sword, "hoja_bronce", "empunadura_pino_una_mano", "una espada de bronce",
         "Dos piezas: hoja de metal y empunadura de madera. Mas alcance y mas dano por golpe.", "Combina hoja y empunadura en el menu (Tab, Equipo)"},
    };
    return catalog;
}

const FirstWeapon* findFirstWeapon(WeaponFamily family) {
    for (const FirstWeapon& w : firstWeapons()) {
        if (w.family == family) return &w;
    }
    return nullptr;
}

MaterialList firstWeaponCost(const FirstWeapon& w) {
    MaterialList cost;
    for (const std::string& id : {w.forged, w.carved}) {
        const RecipeDef* r = findRecipe(id);
        if (!r) continue;
        for (const MaterialStack& m : r->inputs) addMaterials(cost, m.id, m.count);
    }
    return cost;
}

namespace {
bool made(const GearBag& gear, const std::string& recipe) {
    const GearDef* wanted = findGear(recipe);
    if (!wanted) return true;  // Sin esa pieza
    for (const GearItem& i : gear.items()) {
        const GearDef* d = findGear(i.def);
        if (d && d->slot == wanted->slot && i.crafted) return true;
    }
    return false;
}

int inputOf(const std::string& recipe) {
    const RecipeDef* r = findRecipe(recipe);
    return r && !r->inputs.empty() ? r->inputs.front().count : 0;
}

std::string lower(std::string s) {
    if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') s[0] = static_cast<char>(s[0] - 'A' + 'a');
    return s;
}
std::string pieceName(const std::string& recipe) {
    const GearDef* d = findGear(recipe);
    return d ? lower(d->name) : recipe;
}

std::string count(int have, int need) { return " (" + std::to_string(std::min(have, need)) + "/" + std::to_string(need) + ")"; }
} // namespace

SmithProgress smithProgress(const SmithQuest& q, const Expedition& bag, const GearBag& gear) {
    if (q.finished) return {SmithStep::Done, ""};
    const FirstWeapon* w = findFirstWeapon(q.weapon);
    if (!q.accepted || !w) return {SmithStep::Talk, "Habla con el herrero y elige tu primera arma"};
    if (q.equippedAt >= 0) return {SmithStep::Return, "Ensenale tu arma al herrero"};

    const bool forged = made(gear, w->forged);
    const bool carved = made(gear, w->carved);
    const int needPlanks = inputOf(w->carved);
    const int planks = bag.available("Tablon de pino");
    if (!carved && planks < needPlanks && bag.available("Tronco de pino") < 1) return {SmithStep::Wood, "Tala un pino y procesa el tronco"};
    if (!forged) {
        const int need = inputOf(w->forged);
        const int ingots = bag.available("Lingote de bronce");
        if (ingots >= need) return {SmithStep::Forge, "Forja en el yunque: " + pieceName(w->forged)};
        const int copper = bag.available("Mineral de cobre");
        const int tin = bag.available("Mineral de estano");
        const int left = need - ingots;
        if (std::min(copper, tin) < left) {
            return {SmithStep::Ore, "Mina al pie de la montana: cobre" + count(copper, left) + " y estano" + count(tin, left)};
        }
        return {SmithStep::Smelt, "Funde bronce en el horno" + count(ingots, need)};
    }
    if (!carved) {
        if (planks < needPlanks) return {SmithStep::Planks, "Haz tablones de pino en el banco de carpintero"};
        return {SmithStep::Carve, "Talla en el banco de carpintero: " + pieceName(w->carved)};
    }
    return {SmithStep::Equip, w->equip};
}

SmithTalk talkToSmith(SmithQuest& q) {
    if (q.finished) return SmithTalk::Nothing;
    if (q.accepted && q.equippedAt >= 0) {
        q.finished = true;
        return SmithTalk::Finished;
    }
    return SmithTalk::Choose;
}

SmithChoice chooseFirstWeapon(SmithQuest& q, WeaponFamily family, Expedition& bag, double playedSeconds, const SmithQuestConfig& cfg) {
    if (q.finished || q.equippedAt >= 0 || !findFirstWeapon(family)) return SmithChoice::Nothing;
    if (q.accepted) {
        if (q.weapon == family) return SmithChoice::Nothing;
        q.weapon = family;
        return SmithChoice::Changed;
    }
    q.accepted = true;
    q.weapon = family;
    q.acceptedAt = playedSeconds;
    bag.store("Lingote de bronce", cfg.giftIngots);
    return SmithChoice::Accepted;
}

bool noteFirstWeapon(SmithQuest& q, const GearBag& gear, const Loadout& loadout, double playedSeconds) {
    const FirstWeapon* w = findFirstWeapon(q.weapon);
    if (!q.accepted || q.finished || q.equippedAt >= 0 || !w) return false;
    for (const std::string& id : {w->forged, w->carved}) {
        const GearDef* piece = findGear(id);
        if (!piece) continue;
        const GearItem* worn = gear.find(loadout[piece->slot]);
        if (!worn || !worn->crafted) return false;
    }
    q.equippedAt = playedSeconds;
    return true;
}

} // namespace forge
