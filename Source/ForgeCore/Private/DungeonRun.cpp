#include "forge/DungeonRun.h"

#include "forge/Inventory.h"

#include <algorithm>

namespace forge {

void DungeonRun::build() {
    built_ = buildDungeon(state_.seed, state_.level, cfg_.plan, cfg_.layout);
    bossDoorOpen_ = bossEngaged_ = false;
}

bool DungeonRun::enter() {
    if (!riftOpen()) return false;
    const std::uint64_t seed = state_.seed != 0 ? state_.seed : 1;
    const int total = state_.completedTotal;
    state_ = DungeonRunState{};
    state_.active = true;
    state_.seed = seed;
    state_.level = cfg_.level;
    state_.completedTotal = total;
    build();
    visit(0);
    return true;
}

void DungeonRun::leave() {
    if (!state_.active) return;
    DungeonRunState next;
    next.seed = Random(state_.seed).next();
    if (next.seed == 0) next.seed = 1;
    next.closedLeft = state_.completed ? cfg_.reopenSeconds : cfg_.abandonedSeconds;
    next.completedTotal = state_.completedTotal;
    state_ = next;
    built_ = BuiltDungeon{};
    bossDoorOpen_ = bossEngaged_ = false;
}

bool DungeonRun::tick(double playedSeconds) {
    if (playedSeconds <= 0) return false;
    if (state_.active) {
        state_.elapsed += playedSeconds;
        return false;
    }
    if (state_.closedLeft <= 0) return false;
    state_.closedLeft = std::max(0.0, state_.closedLeft - playedSeconds);
    return state_.closedLeft <= 0;
}

bool DungeonRun::hasEnemies(int room) const {
    return std::any_of(built_.layout.enemies.begin(), built_.layout.enemies.end(), [&](const EnemySpawn& e) { return e.room == room; });
}

int DungeonRun::bossRoom() const {
    const Room* boss = built_.plan.bossRoom();
    return boss ? boss->id : -1;
}

bool DungeonRun::visit(int room) {
    if (!state_.active || room < 0 || room >= static_cast<int>(built_.plan.rooms.size())) return false;
    if (!hasEnemies(room)) state_.cleared.insert(room);
    return state_.visited.insert(room).second;
}

bool DungeonRun::clearRoom(int room) {
    if (!state_.active || cleared(room)) return false;
    state_.cleared.insert(room);
    if (room != bossRoom()) return false;
    state_.completed = true;
    ++state_.completedTotal;
    bossEngaged_ = false;
    return true;
}

bool DungeonRun::passageOpen(int passage) const {
    if (passage < 0 || passage >= static_cast<int>(built_.layout.passages.size())) return false;
    const PlacedPassage& p = built_.layout.passages[static_cast<std::size_t>(passage)];
    if (p.boss) return state_.completed || (bossDoorOpen_ && !bossEngaged_);
    return cleared(p.from) || cleared(p.to);
}

bool DungeonRun::canOpenBossDoor() const {
    if (!state_.active || state_.completed || bossDoorOpen_ || bossEngaged_) return false;
    for (const PlacedPassage& p : built_.layout.passages) {
        if (p.boss) return cleared(p.from);
    }
    return false;
}

bool DungeonRun::chestAvailable(int room) const {
    if (!state_.active || state_.chests.count(room) > 0) return false;
    if (room == bossRoom() && !state_.completed) return false;
    return std::any_of(built_.layout.chests.begin(), built_.layout.chests.end(), [&](const ChestSpot& c) { return c.room == room; });
}

bool DungeonRun::openChest(int room) {
    if (!chestAvailable(room)) return false;
    state_.chests.insert(room);
    return true;
}

void DungeonRun::restore(const DungeonRunState& saved) {
    state_ = saved;
    built_ = BuiltDungeon{};
    bossDoorOpen_ = bossEngaged_ = false;
    if (!state_.active) return;
    if (state_.level <= 0) state_.level = cfg_.level;
    build();
}

// ---------------------------------------------------------------- Recompensas

namespace {

void add(std::vector<LootItem>& out, const std::string& item, int count) {
    for (LootItem& l : out) {
        if (l.item == item) {
            l.count += count;
            return;
        }
    }
    if (count > 0) out.push_back({item, count});
}

void rollDrops(std::vector<LootItem>& out, const std::vector<LootDrop>& drops, Random& rng) {
    for (const LootDrop& d : drops) {
        if (rng.chance(d.chance)) add(out, d.item, rng.range(d.minCount, d.maxCount));
    }
}

void rollOne(std::vector<LootItem>& out, const std::vector<std::string>& list, double chance, Random& rng) {
    // Se tira siempre, haya o no lista: así cambiar una lista no altera las demás tiradas.
    const bool hit = rng.chance(chance);
    const std::uint64_t pick = rng.next();
    if (hit && !list.empty()) add(out, list[static_cast<std::size_t>(pick % list.size())], 1);
}

} // namespace

std::vector<LootItem> rollDungeonReward(Random& rng, const CraftLog& known, const DungeonRewardConfig& cfg) {
    std::vector<LootItem> out;
    rollDrops(out, cfg.always, rng);
    rollOne(out, {"Nucleo de anomalia"}, cfg.coreChance, rng);
    rollOne(out, cfg.gear, cfg.gearChance, rng);
    rollOne(out, cfg.weapons, cfg.weaponChance, rng);
    std::vector<std::string> plans;
    for (const std::string& recipe : cfg.plans) {
        if (known.plans.count(recipe) == 0) plans.push_back(planItem(recipe));
    }
    rollOne(out, plans, cfg.planChance, rng);
    return out;
}

std::vector<LootItem> rollTreasureChest(Random& rng, const DungeonRewardConfig& cfg) {
    std::vector<LootItem> out;
    rollDrops(out, cfg.chest, rng);
    rollOne(out, cfg.gear, cfg.chestGearChance, rng);
    return out;
}

} // namespace forge
