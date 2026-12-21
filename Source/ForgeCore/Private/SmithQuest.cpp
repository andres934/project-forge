#include "forge/SmithQuest.h"

#include <algorithm>

namespace forge {

namespace {
bool hasPart(const GearBag& gear, GearSlot slot) {
    for (const GearItem& i : gear.items()) {
        const GearDef* d = findGear(i.def);
        if (d && d->slot == slot && i.crafted) return true;
    }
    return false;
}

int inputOf(const char* recipe, std::size_t i = 0) {
    const RecipeDef* r = findRecipe(recipe);
    return r && i < r->inputs.size() ? r->inputs[i].count : 0;
}

std::string count(int have, int need) { return " (" + std::to_string(std::min(have, need)) + "/" + std::to_string(need) + ")"; }
} // namespace

SmithProgress smithProgress(const SmithQuest& q, const Expedition& bag, const GearBag& gear) {
    if (q.finished) return {SmithStep::Done, ""};
    if (!q.accepted) return {SmithStep::Talk, "Habla con el herrero del pueblo"};
    if (q.combinedAt >= 0) return {SmithStep::Return, "Ensenale la espada al herrero"};

    const bool blade = hasPart(gear, GearSlot::Blade);
    const bool grip = hasPart(gear, GearSlot::Grip);
    const int needPlanks = inputOf("empunadura_pino_una_mano");
    const int planks = bag.available("Tablon de pino");
    const int logs = bag.available("Tronco de pino");
    if (!grip && planks < needPlanks && logs < 1) return {SmithStep::Wood, "Tala un pino y procesa el tronco"};
    if (!blade) {
        const int need = inputOf("hoja_bronce");
        const int ingots = bag.available("Lingote de bronce");
        if (ingots >= need) return {SmithStep::Blade, "Forja una hoja de bronce en el yunque"};
        const int copper = bag.available("Mineral de cobre");
        const int tin = bag.available("Mineral de estano");
        const int left = need - ingots;
        if (std::min(copper, tin) < left) {
            return {SmithStep::Ore, "Mina al pie de la montana: cobre" + count(copper, left) + " y estano" + count(tin, left)};
        }
        return {SmithStep::Smelt, "Funde bronce en el horno" + count(ingots, need)};
    }
    if (!grip) {
        if (planks < needPlanks) return {SmithStep::Planks, "Haz tablones de pino en el banco de carpintero"};
        return {SmithStep::Grip, "Haz una empunadura de pino en el banco de carpintero"};
    }
    return {SmithStep::Combine, "Combina hoja y empunadura en el menu (Tab, Equipo)"};
}

SmithTalk talkToSmith(SmithQuest& q, Expedition& bag, double playedSeconds, const SmithQuestConfig& cfg) {
    if (!q.accepted) {
        q.accepted = true;
        q.acceptedAt = playedSeconds;
        bag.store("Lingote de bronce", cfg.giftIngots);
        return SmithTalk::Accepted;
    }
    if (!q.finished && q.combinedAt >= 0) {
        q.finished = true;
        return SmithTalk::Finished;
    }
    return SmithTalk::Nothing;
}

bool noteSwordCombined(SmithQuest& q, const GearBag& gear, const Loadout& loadout, double playedSeconds) {
    if (!q.accepted || q.finished || q.combinedAt >= 0 || !loadout.swordReady()) return false;
    for (GearSlot s : {GearSlot::Blade, GearSlot::Grip}) {
        const GearItem* i = gear.find(loadout[s]);
        if (!i || !i->crafted) return false;
    }
    q.combinedAt = playedSeconds;
    return true;
}

} // namespace forge
