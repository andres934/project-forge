#include "forge/Camp.h"

#include <algorithm>

namespace forge {

SpawnCamp::SpawnCamp(CampConfig config) : config_(config) {
    config_.members = std::max(1, config_.members);
    config_.waves = std::max(1, config_.waves);
    reset();
}

void SpawnCamp::reset() {
    wave_ = 0;
    resting_ = false;
    pending_ = false;
    sincePending_ = 0;
    waveWait_ = 0;
    // Un campamento normal empieza ocupado; uno de oleadas, dormido.
    alive_ = wavesMode() ? 0 : config_.members;
}

void SpawnCamp::memberDied() {
    if (alive_ <= 0) return;
    --alive_;
    if (!wavesMode() && !pending_) {
        pending_ = true;
        sincePending_ = 0;
    }
}

double SpawnCamp::respawnLeft() const {
    if (!pending_) return 0;
    return std::max(0.0, config_.respawnSeconds - sincePending_);
}

CampEvent SpawnCamp::tick(double dt, double playerDistance, bool campVisible) {
    if (!wavesMode()) {
        if (!pending_) return CampEvent::None;
        sincePending_ += dt;
        // Se reocupa tras el tiempo de juego, con el jugador lejos y sin que vea el campamento (5.1).
        if (sincePending_ >= config_.respawnSeconds && playerDistance >= config_.minPlayerDistance && !campVisible) {
            pending_ = false;
            alive_ = config_.members;
            return CampEvent::RespawnDead;
        }
        return CampEvent::None;
    }

    // ---- Por oleadas ----
    if (resting_) {
        sincePending_ += dt;
        if (sincePending_ >= config_.respawnSeconds && playerDistance >= config_.minPlayerDistance) {
            resting_ = false;
            pending_ = false;
            wave_ = 0;
        }
        return CampEvent::None;
    }
    if (wave_ == 0) {
        if (playerDistance <= config_.activationRadius) {
            wave_ = 1;
            alive_ = config_.members;
            return CampEvent::SpawnWave;
        }
        return CampEvent::None;
    }
    if (alive_ > 0) {
        waveWait_ = 0;
        return CampEvent::None;
    }
    // Oleada limpiada.
    if (wave_ >= config_.waves) {
        resting_ = true;
        pending_ = true;
        sincePending_ = 0;
        return CampEvent::None;
    }
    waveWait_ += dt;
    if (waveWait_ >= config_.waveDelay) {
        waveWait_ = 0;
        ++wave_;
        alive_ = config_.members;
        return CampEvent::SpawnWave;
    }
    return CampEvent::None;
}

} // namespace forge
