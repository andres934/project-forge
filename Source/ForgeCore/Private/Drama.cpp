#include "forge/Drama.h"

#include <algorithm>
#include <utility>

namespace forge {

namespace {
double smooth(double u) {
    u = std::clamp(u, 0.0, 1.0);
    return u * u * (3 - 2 * u);
}
double mix(double a, double b, double u) { return a + (b - a) * u; }
} // namespace

Beat beatOf(const BeatInput& in, const DramaConfig& cfg) {
    if (in.finisher) return Beat::Finisher;
    if (in.brokeGuard) return Beat::Break;
    if (in.counter && !in.channel && in.hits <= 1) return Beat::Counter;
    if (in.closing) return Beat::Accent;
    return !in.channel && in.hits <= 1 && in.impact >= cfg.accentImpact ? Beat::Accent : Beat::Tap;
}

Staging stagingFor(const BeatInput& in, const DramaConfig& cfg) {
    const Beat beat = beatOf(in, cfg);
    Staging s = stagingFor(beat, cfg);
    if (beat == Beat::Finisher) return s;
    const bool single = in.closing || (!in.channel && in.hits <= 1);
    const double impact = in.closing ? std::max(in.impact, cfg.closingImpact) : in.impact;
    if (single && impact >= cfg.accentImpact) {
        const double freeze = std::min(cfg.accentFreezeMax, cfg.accentFreeze + (impact - cfg.accentImpact) * cfg.accentFreezePerImpact);
        s.freeze = std::max(s.freeze, freeze);
        if (beat == Beat::Accent) {
            const double range = std::max(1e-6, cfg.accentFreezeMax - cfg.accentFreeze);
            const double grow = 1 + cfg.accentCamera * std::clamp((freeze - cfg.accentFreeze) / range, 0.0, 1.0);
            for (CameraKey& k : s.camera) k.pose = {k.pose.dolly * grow, k.pose.roll * grow};
        }
    }
    if (beat == Beat::Accent && in.closing) {
        s.slowScale = cfg.closingSlow;
        s.slowSeconds = s.freeze + cfg.closingSlowSeconds;
    }
    if (beat == Beat::Break && in.crowd) {
        s.slowScale = 1;
        s.slowSeconds = 0;
    }
    if (in.killed && single) s.freeze = std::max(s.freeze, cfg.killFreeze);
    return s;
}

Staging stagingFor(Beat beat, const DramaConfig& cfg) {
    Staging s;
    switch (beat) {
    case Beat::Tap:
        // Sin pausa añadida, solo la de la propia acción: pararse en cada puño corta el combo en trozos.
        s.ghosts = 1;
        break;
    case Beat::Accent:
        s.freeze = cfg.accentFreeze;
        s.ghosts = 3;
        s.camera = {{0.04, {-22, 1.6}}, {0.16, {-16, 1.2}}, {0.50, {0, 0}}};
        break;
    case Beat::Counter:
        s.freeze = cfg.counterFreeze;
        s.slowScale = cfg.counterSlow;
        s.slowSeconds = cfg.counterSlowSeconds;
        s.ghosts = 4;
        s.camera = {{0.05, {-38, 3.5}}, {0.30, {-34, 2.5}}, {0.75, {0, 0}}};
        break;
    case Beat::Break:
        s.freeze = cfg.breakFreeze;
        s.slowScale = cfg.breakSlow;
        s.slowSeconds = cfg.breakSlowSeconds;
        s.ghosts = 3;
        s.camera = {{0.05, {55, -2.5}}, {0.35, {48, -2}}, {0.80, {0, 0}}};  // Se acerca: ha quedado abierto
        break;
    case Beat::Finisher:
        s.freeze = cfg.finisherFreeze;
        s.slowScale = cfg.finisherSlow;
        s.slowSeconds = cfg.finisherSlowSeconds;
        s.impactFrame = cfg.impactFrame;
        s.throwSpeed = cfg.finisherThrow;
        s.throwLift = cfg.finisherLift;
        s.ghosts = 4;
        s.camera = {{0.05, {-55, 5}}, {0.55, {-70, 4}}, {1.20, {0, 0}}};  // Se abre de golpe para ver cómo sale volando
        break;
    }
    return s;
}

Staging dodgeStaging(const DramaConfig& cfg) {
    Staging s;
    s.slowScale = cfg.dodgeSlow;
    s.slowSeconds = cfg.dodgeSlowSeconds;
    s.camera = {{0.05, {38, -2}}, {0.30, {32, -1.5}}, {0.75, {0, 0}}};
    return s;
}

Staging parryStaging(const DramaConfig& cfg) {
    Staging s = dodgeStaging(cfg);
    s.freeze = cfg.parryFreeze;
    s.slowSeconds = cfg.parrySlowSeconds;
    s.camera = {{0.05, {46, 2.5}}, {0.28, {40, 2}}, {0.70, {0, 0}}};
    return s;
}

Staging counterHold(double windup, const DramaConfig& cfg) {
    Staging s;
    s.slowScale = cfg.dodgeSlow;
    // Lo que tarda en llegar el puño, en segundos reales, y un margen por si el enemigo recula.
    s.freeze = windup / std::max(0.05, cfg.dodgeSlow * dodgeOwnSpeed(cfg.dodgeSlow, cfg)) + 0.05;
    s.slowSeconds = s.freeze + 0.20;
    s.camera = {{s.freeze * 0.6, {72, -3}}, {s.freeze + 0.05, {72, -3}}, {s.freeze + 0.45, {0, 0}}};
    return s;
}

double counterApproach(double left, double windup, double room, double away, double dt, const DramaConfig& cfg) {
    if (left <= 0 || windup <= 0 || room <= 0 || 1 - left / windup < cfg.counterLeaveFrom) return 0;
    // Llega un fotograma antes: el del impacto ya no avanza, y repartiendo hasta él se quedaba unos cm corto y el puño no llegaba.
    return std::clamp(room / std::max({left - dt, dt, 1e-3}) + std::max(0.0, away), 0.0, cfg.counterDashSpeed);
}

double dodgeOwnSpeed(double speed, const DramaConfig& cfg) {
    speed = std::clamp(speed, 0.05, 1.0);
    return mix(1, 1 / speed, std::clamp(cfg.dodgeOwnPace, 0.0, 1.0));
}

double dodgeGray(double speed, const DramaConfig& cfg) {
    return std::clamp((1 - speed) / std::max(1e-3, 1 - cfg.dodgeSlow), 0.0, 1.0);
}

AttackAction finisherAction(const AttackAction& light, const DramaConfig& cfg) {
    AttackAction a = light;
    a.name = "Remate";
    a.damageMultiplier = std::max(a.damageMultiplier, cfg.finisherDamage);
    a.windup = cfg.finisherWindup;
    a.recovery = cfg.finisherRecovery;
    a.cameraShake = std::max(a.cameraShake, 0.6);
    a.chain = -1;
    a.settle = 0;
    a.backstep = 0;
    return a;
}

double stepStretch(double room, double steps, const DramaConfig& cfg) {
    if (steps <= 1) return 1;
    if (room <= 0) return 0;
    return room <= cfg.comboDash ? room / steps : std::min(1.0, room / steps);
}

double chaseSpeed(double left, double room, double away, double dt, const DramaConfig& cfg) {
    if (left <= 0 || room <= 0) return 0;
    return std::clamp(room / std::max({left, dt, 1e-3}) + std::max(0.0, away), 0.0, cfg.finisherDashSpeed);
}

double finisherApproach(double left, double windup, double room, double away, double dt, const DramaConfig& cfg, double backstep) {
    if (left <= 0 || windup <= 0) return 0;
    const double done = 1 - left / windup;
    if (backstep > 0 && done < cfg.finisherStepUntil) return -backstep / (cfg.finisherStepUntil * windup);
    if (room <= 0) return 0;
    const auto speed = [&](double seconds, double top) {
        return std::clamp(room / std::max({seconds, dt, 1e-3}) + std::max(0.0, away), 0.0, top);
    };
    if (backstep <= 0 && done < cfg.finisherStepUntil) return speed((cfg.finisherStepUntil - done) * windup, cfg.finisherStepSpeed);
    return done < cfg.finisherDashFrom ? 0 : chaseSpeed(left, room, away, dt, cfg);
}

std::vector<CameraKey> windupCamera(bool finisher, double windup) {
    const CameraPose close = finisher ? CameraPose{95, -3.5} : CameraPose{28, -1};
    return {{windup * 0.6, close}, {windup + 0.10, close}, {windup + 0.45, {0, 0}}};
}

double worldSpeed(const Staging& s, double t) {
    if (s.slowSeconds <= 0 || t < 0 || t >= s.slowSeconds) return 1;
    if (t <= s.freeze) return s.slowScale;
    // Al cubo: casi toda la cámara lenta va al principio y luego recupera deprisa.
    const double u = (t - s.freeze) / std::max(1e-6, s.slowSeconds - s.freeze);
    return mix(s.slowScale, 1, u * u * u);
}

void CameraTrack::play(std::vector<CameraKey> keys) {
    if (keys.empty()) return;
    keys_ = std::move(keys);
    from_ = now_;
    time_ = 0;
}

const CameraPose& CameraTrack::tick(double dt) {
    if (keys_.empty()) return now_;
    time_ += std::max(0.0, dt);
    CameraKey before{0, from_};
    for (const CameraKey& next : keys_) {
        if (time_ < next.t) {
            const double u = smooth((time_ - before.t) / std::max(1e-6, next.t - before.t));
            now_ = {mix(before.pose.dolly, next.pose.dolly, u), mix(before.pose.roll, next.pose.roll, u)};
            return now_;
        }
        before = next;
    }
    now_ = keys_.back().pose;
    keys_.clear();
    return now_;
}

void CameraTrack::reset() {
    keys_.clear();
    now_ = {};
    time_ = 0;
}

} // namespace forge
