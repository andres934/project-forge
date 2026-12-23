#include "forge/Stamina.h"

#include <algorithm>

namespace forge {

Stamina::Stamina(double max, double regenPerSecond, StaminaConfig config)
    : config_(config), max_(max), regen_(regenPerSecond), current_(max) {}

void Stamina::spend(double amount) {
    const double spent = std::min(amount, current_);
    current_ -= spent;
    spentPending_ += spent;
    sinceSpend_ = 0;
    if (current_ <= 0) {
        current_ = 0;
        exhausted_ = true;
    }
}

bool Stamina::trySpend(double amount) {
    if (!canAct() || amount < 0) return false;
    spend(amount);
    return true;
}

bool Stamina::drain(double perSecond, double dt) {
    if (!canAct()) return false;
    spend(perSecond * dt);
    return canAct();
}

void Stamina::tick(double dt, bool blocking) {
    sinceSpend_ += dt;
    if (sinceSpend_ < config_.regenDelay || current_ >= max_) return;
    double rate = regen_;
    if (exhausted_) rate *= config_.exhaustedRegenFactor;
    else if (blocking) rate *= config_.blockingRegenFactor;
    current_ = std::min(max_, current_ + rate * dt);
    if (exhausted_ && current_ >= max_) {
        exhausted_ = false;
        ++cyclesPending_;
    }
}

void Stamina::restore(double amount) {
    current_ = std::min(max_, current_ + std::max(0.0, amount));
    if (current_ >= max_) exhausted_ = false;
}

void Stamina::setLimits(double max, double regenPerSecond) {
    const double ratio = fraction();
    max_ = max;
    regen_ = regenPerSecond;
    current_ = ratio * max_;
}

double Stamina::takeSpent() {
    const double v = spentPending_;
    spentPending_ = 0;
    return v;
}

int Stamina::takeCompletedCycles() {
    const int v = cyclesPending_;
    cyclesPending_ = 0;
    return v;
}

} // namespace forge
