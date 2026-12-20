#include "forge/Inventory.h"

#include <algorithm>

namespace forge {

const char* stackStateName(StackState s) {
    switch (s) {
        case StackState::Unsecured: return "sin asegurar";
        case StackState::Dungeon: return "botin de mazmorra";
        case StackState::Secured: return "a salvo";
    }
    return "?";
}

std::vector<InventoryStack> inventoryStacks(const Expedition& e, const InventoryConfig& cfg) {
    std::vector<InventoryStack> out;
    const int perStack = std::max(1, cfg.maxStack);
    auto addList = [&](const MaterialList& list, StackState state) {
        for (const MaterialStack& m : list) {
            int left = m.count;
            while (left > 0) {
                const int n = std::min(left, perStack);
                out.push_back({m.id, n, state, false});
                left -= n;
            }
        }
    };
    addList(e.carried(), StackState::Unsecured);
    addList(e.dungeonLoot(), StackState::Dungeon);
    addList(e.secured(), StackState::Secured);
    for (std::size_t i = 0; i < out.size(); ++i) out[i].overflow = static_cast<int>(i) >= cfg.slots;
    return out;
}

} // namespace forge
