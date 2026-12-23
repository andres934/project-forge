#include "forge/Recovery.h"

#include <algorithm>

namespace forge {

const RecoveryDef* findRecovery(const std::string& id, const RecoveryConfig& cfg) {
    for (const RecoveryDef& d : cfg.items) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

bool isRecovery(const std::string& id) {
    static const RecoveryConfig catalog;
    return findRecovery(id, catalog) != nullptr;
}

bool wouldRecover(const RecoveryDef& def, double healthFraction, double staminaFraction) {
    return (def.health > 0 && healthFraction < 1.0) || (def.stamina > 0 && staminaFraction < 1.0);
}

RecoveryGain RecoveryState::consume(const RecoveryDef& def) {
    cooldown_[static_cast<std::size_t>(def.kind)] = std::max(0.0, def.cooldownSeconds);
    if (def.overSeconds <= 0) return {def.health, def.stamina};
    left_ = def.overSeconds;
    perSecond_ = {def.health / def.overSeconds, def.stamina / def.overSeconds};
    return {};
}

RecoveryGain RecoveryState::tick(double dt) {
    dt = std::max(0.0, dt);
    for (double& c : cooldown_) c = std::max(0.0, c - dt);
    const double step = std::min(dt, left_);
    left_ -= step;
    return {perSecond_.health * step, perSecond_.stamina * step};
}

} // namespace forge
