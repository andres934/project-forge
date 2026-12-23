#include "forge/Village.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {
constexpr double kPi = 3.14159265358979323846;

double wrap(double a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}
} // namespace

Hen::Hen(std::uint64_t seed, const HenConfig& config) : config_(config), rng_(seed) {
    yaw_ = wanted_ = pick(-kPi, kPi);
    left_ = pick(0.0, config_.pauseMax);  // Que no empiecen todas a la vez
}

void Hen::choose() {
    if (rng_.chance(config_.peckChance)) {
        state_ = State::Peck;
        pecks_ = rng_.range(1, 4);
        left_ = config_.peckSeconds;
        return;
    }
    // Cuanto más lejos está de su sitio, más tira hacia él.
    const double away = std::hypot(x_, y_);
    const double home = std::atan2(-y_, -x_);
    const double freedom = kPi * (1.0 - std::min(1.0, away / std::max(0.01, config_.roam)));
    wanted_ = wrap((away > 0.05 ? home : yaw_) + pick(-1.0, 1.0) * std::max(0.35, freedom));
    length_ = pick(config_.stepMin, config_.stepMax);
    state_ = State::Turn;
}

void Hen::update(double seconds) {
    const double dt = std::clamp(seconds, 0.0, 0.1);
    switch (state_) {
    case State::Idle:
        left_ -= dt;
        if (left_ <= 0) choose();
        break;
    case State::Peck:
        left_ -= dt;
        if (left_ <= 0) {
            if (--pecks_ > 0) {
                left_ = config_.peckSeconds;
            } else {
                state_ = State::Idle;
                left_ = pick(config_.pauseMin, config_.pauseMax);
            }
        }
        break;
    case State::Turn: {
        const double d = wrap(wanted_ - yaw_), step = config_.turnSpeed * dt;
        yaw_ = wrap(yaw_ + std::clamp(d, -step, step));
        if (std::abs(d) <= step) {
            state_ = State::Walk;
            walked_ = 0;
        }
        break;
    }
    case State::Walk: {
        const double step = config_.speed * dt;
        const double nx = x_ + std::cos(yaw_) * step, ny = y_ + std::sin(yaw_) * step;
        const bool leaves = std::hypot(nx, ny) > config_.roam;
        if (!leaves) {
            x_ = nx;
            y_ = ny;
            walked_ += step;
        }
        if (leaves || walked_ >= length_) {
            state_ = State::Idle;
            left_ = pick(config_.pauseMin, config_.pauseMax) * 0.5;
        }
        break;
    }
    }
}

double Hen::neck() const {
    if (state_ != State::Peck) return 0;
    const double s = std::sin(kPi * std::clamp(left_ / config_.peckSeconds, 0.0, 1.0));
    return s * s;
}

double Hen::stride() const { return state_ == State::Walk ? std::sin(walked_ / 0.09 * kPi) : 0; }

AmbientClock::AmbientClock(std::uint64_t seed, double minGap, double maxGap)
    : rng_(seed), min_(std::max(0.05, minGap)), max_(std::max(min_, maxGap)), left_(0) {
    left_ = min_ * rng_.unit();
}

bool AmbientClock::update(double seconds) {
    left_ -= std::max(0.0, seconds);
    if (left_ > 0) return false;
    left_ = min_ + (max_ - min_) * rng_.unit();
    return true;
}

const WorkDef* villagerWork(VillagerRole role) {
    // El golpe del martillo cae en 0,6 de CA_Forjar; la sierra muerde en las cuatro idas de CA_Serrar (craft_anims.py).
    static const std::vector<WorkDef> works = {
        {VillagerRole::Smith, WorkTool::Hammer, "yunque_golpe", {0.6}, 4, 7, 2.5, 5.0},
        {VillagerRole::Carpenter, WorkTool::Saw, "sierra", {0.0, 0.25, 0.5, 0.75}, 1, 3, 2.5, 6.0},
    };
    for (const WorkDef& w : works) {
        if (w.role == role) return &w;
    }
    return nullptr;
}

WorkRoutine::WorkRoutine(const WorkDef& def, std::uint64_t seed, double calmSeconds, double cycleSeconds)
    : def_(def), rng_(seed), calmNeeded_(std::max(0.0, calmSeconds)), cycle_(std::max(0.1, cycleSeconds)) {}

void WorkRoutine::startSeries() {
    state_ = WorkState::Working;
    time_ = 0;
    left_ = rng_.range(def_.seriesMin, def_.seriesMax);
}

int WorkRoutine::update(double seconds, bool disturbed, bool arrived) {
    const double dt = std::max(0.0, seconds);
    if (disturbed) {
        calm_ = 0;
        if (atWorkSpot()) {
            state_ = WorkState::Returning;
            return 0;  // «arrived» era del puesto de trabajo, no de su sitio de atender
        }
    }
    switch (state_) {
    case WorkState::Attending:
        if (!disturbed && (calm_ += dt) >= calmNeeded_) state_ = WorkState::Going;
        break;
    case WorkState::Returning:
        if (arrived) state_ = WorkState::Attending;
        break;
    case WorkState::Going:
        if (arrived) startSeries();
        break;
    case WorkState::Resting:
        rest_ -= dt;
        if (rest_ <= 0) startSeries();
        break;
    case WorkState::Working: {
        const double before = time_;
        time_ += dt;
        int touches = 0;
        for (const double c : def_.contacts) {
            const double at = c * cycle_;
            if ((at >= before && at < time_) || (at + cycle_ >= before && at + cycle_ < time_ && left_ > 1)) ++touches;
        }
        if (time_ >= cycle_) {
            time_ = std::fmod(time_, cycle_);
            if (--left_ <= 0) {
                state_ = WorkState::Resting;
                time_ = 0;
                rest_ = def_.restMin + (def_.restMax - def_.restMin) * rng_.unit();
            }
        }
        return touches;
    }
    }
    return 0;
}

} // namespace forge
