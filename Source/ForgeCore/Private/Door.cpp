#include "forge/Door.h"

#include <algorithm>

namespace forge {

Door::Door(const DoorConfig& config) : config_(config) {
    if (config_.startsOpen) {
        state_ = DoorState::Open;
        fraction_ = 1.0;
    }
}

void Door::interact() {
    if (isOpenOrOpening()) {
        close();
    } else {
        open();
    }
}

void Door::open() {
    if (state_ == DoorState::Open) {
        openTime_ = 0.0;
        return;
    }
    state_ = DoorState::Opening;
}

void Door::close() {
    if (state_ == DoorState::Closed) {
        return;
    }
    state_ = DoorState::Closing;
}

void Door::update(double dt) {
    if (dt <= 0.0) {
        return;
    }
    const double speed = config_.openSeconds > 0.0 ? dt / config_.openSeconds : 1.0;
    switch (state_) {
        case DoorState::Opening:
            fraction_ = std::min(1.0, fraction_ + speed);
            if (fraction_ >= 1.0) {
                state_ = DoorState::Open;
                openTime_ = 0.0;
            }
            break;
        case DoorState::Closing:
            fraction_ = std::max(0.0, fraction_ - speed);
            if (fraction_ <= 0.0) {
                state_ = DoorState::Closed;
            }
            break;
        case DoorState::Open:
            if (config_.autoCloseSeconds > 0.0) {
                openTime_ += dt;
                if (openTime_ >= config_.autoCloseSeconds) {
                    state_ = DoorState::Closing;
                }
            }
            break;
        case DoorState::Closed:
            break;
    }
}

}  // namespace forge
