#include "forge/Death.h"

namespace forge {

void addMaterials(MaterialList& list, const std::string& id, int count) {
    if (count <= 0) return;
    for (MaterialStack& s : list) {
        if (s.id == id) {
            s.count += count;
            return;
        }
    }
    list.push_back({id, count});
}

void addMaterials(MaterialList& list, const MaterialList& other) {
    for (const MaterialStack& s : other) addMaterials(list, s.id, s.count);
}

int totalCount(const MaterialList& list) {
    int total = 0;
    for (const MaterialStack& s : list) total += s.count;
    return total;
}

int countOf(const MaterialList& list, const std::string& id) {
    int total = 0;
    for (const MaterialStack& s : list) {
        if (s.id == id) total += s.count;
    }
    return total;
}

int Expedition::available(const std::string& id) const {
    return countOf(carried_, id) + countOf(dungeonLoot_, id) + countOf(secured_, id);
}

bool Expedition::spend(const std::string& id, int count) {
    if (count <= 0) return true;
    if (available(id) < count) return false;
    for (MaterialList* list : {&carried_, &dungeonLoot_, &secured_}) {
        for (MaterialStack& s : *list) {
            if (s.id != id) continue;
            const int taken = s.count < count ? s.count : count;
            s.count -= taken;
            count -= taken;
        }
        std::erase_if(*list, [](const MaterialStack& s) { return s.count <= 0; });
    }
    return true;
}

bool Expedition::discard(const std::string& id, int count, bool fromDungeon) {
    MaterialList& list = fromDungeon ? dungeonLoot_ : carried_;
    if (count <= 0 || countOf(list, id) < count) return false;
    for (MaterialStack& s : list) {
        if (s.id != id) continue;
        const int taken = s.count < count ? s.count : count;
        s.count -= taken;
        count -= taken;
    }
    std::erase_if(list, [](const MaterialStack& s) { return s.count <= 0; });
    return true;
}

void Expedition::collect(const std::string& id, int count) {
    addMaterials(inDungeon_ ? dungeonLoot_ : carried_, id, count);
}

int Expedition::secure() {
    if (inDungeon_) return 0;  // Dentro de una mazmorra no hay puntos seguros: se asegura al salir
    const int moved = totalCount(carried_);
    addMaterials(secured_, carried_);
    carried_.clear();
    return moved;
}

DeathReport Expedition::die(const WorldPoint& where) {
    DeathReport r;
    if (inDungeon_) {
        attemptsLeft_ = attemptsLeft_ > 0 ? attemptsLeft_ - 1 : 0;
        r.attemptsLeft = attemptsLeft_;
        if (attemptsLeft_ == 0) {
            // Tercera muerte: se pierde lo que quedó dentro (lo que se llevaba encima y la bolsa de dentro),
            // se sale y la mazmorra desaparece. Una bolsa del mundo abierto sigue donde estaba.
            r.expelled = true;
            r.dungeonLootLost = totalCount(carried_) + totalCount(dungeonLoot_);
            if (bag_ && bag_->inDungeon) {
                r.dungeonLootLost += bag_->total();
                bag_.reset();
            }
            carried_.clear();
            dungeonLoot_.clear();
            inDungeon_ = false;
            bossDoor_ = false;
            r.respawn = RespawnPlace::SafePoint;
            return r;
        }
        r.respawn = bossDoor_ ? RespawnPlace::BossDoor : RespawnPlace::DungeonEntry;
        r.bossResets = true;
    }

    // La nueva bolsa reemplaza a la anterior, que se pierde (también si esta vez no se llevaba nada).
    if (bag_) {
        r.previousBagLost = true;
        r.previousBagMaterials = bag_->total();
        bag_.reset();
    }
    if (totalCount(carried_) + totalCount(dungeonLoot_) > 0) {
        RecoverableBag bag;
        bag.materials = carried_;
        bag.dungeonMaterials = dungeonLoot_;
        bag.location = where;
        bag.timeLeft = config_.bagLifetime;
        bag.inDungeon = inDungeon_;
        r.bagCreated = true;
        r.bagMaterials = bag.total();
        bag_ = bag;
    }
    carried_.clear();
    dungeonLoot_.clear();
    return r;
}

bool Expedition::tick(double playedSeconds) {
    if (!bag_ || playedSeconds <= 0) return false;
    bag_->timeLeft -= playedSeconds;
    if (bag_->timeLeft <= 0) {
        bag_.reset();
        return true;
    }
    return false;
}

int Expedition::recoverBag() {
    if (!bag_) return 0;
    const int total = bag_->total();
    addMaterials(carried_, bag_->materials);
    addMaterials(inDungeon_ ? dungeonLoot_ : carried_, bag_->dungeonMaterials);
    bag_.reset();
    return total;
}

void Expedition::setBagTimeLeft(double seconds) {
    if (bag_) bag_->timeLeft = seconds;
}

void Expedition::enterDungeon() {
    inDungeon_ = true;
    bossDoor_ = false;
    attemptsLeft_ = config_.dungeonAttempts;
    dungeonLoot_.clear();
}

void Expedition::reachBossDoor() {
    if (inDungeon_) bossDoor_ = true;
}

DungeonExitReport Expedition::exitDungeon() {
    DungeonExitReport r;
    if (!inDungeon_) return r;
    r.securedLoot = totalCount(dungeonLoot_);
    addMaterials(secured_, dungeonLoot_);
    dungeonLoot_.clear();
    if (bag_ && bag_->inDungeon) {
        r.bagLostWithDungeon = bag_->total();
        bag_.reset();
    }
    inDungeon_ = false;
    bossDoor_ = false;
    attemptsLeft_ = 0;
    return r;
}

ExpeditionState Expedition::snapshot() const {
    return {carried_, dungeonLoot_, secured_, bag_, inDungeon_, bossDoor_, attemptsLeft_};
}

void Expedition::restore(const ExpeditionState& state) {
    carried_ = state.carried;
    dungeonLoot_ = state.dungeonLoot;
    secured_ = state.secured;
    bag_ = state.bag;
    inDungeon_ = state.inDungeon;
    bossDoor_ = state.bossDoor;
    attemptsLeft_ = state.attemptsLeft;
}

} // namespace forge
