#include "forge/Enemy.h"

#include <algorithm>
#include <cctype>

namespace forge {

// ---------------------------------------------------------------- Director de combate

void AttackDirector::request(int enemyId, int cost) {
    if (holds(enemyId) || waiting(enemyId)) return;
    const int c = std::max(1, cost);
    if (queue_.empty() && (inUse() + c <= capacity_ || holders_.empty())) {
        holders_.push_back({enemyId, c});
    } else {
        queue_.push_back({enemyId, c});
    }
}

void AttackDirector::release(int enemyId) {
    auto byId = [enemyId](const Entry& e) { return e.id == enemyId; };
    holders_.erase(std::remove_if(holders_.begin(), holders_.end(), byId), holders_.end());
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), byId), queue_.end());
}

void AttackDirector::update() {
    // Por orden de llegada; si el primero no cabe, espera (nadie se le cuela). Un enemigo que cuesta más
    // que toda la capacidad entra solo cuando no ataca nadie.
    while (!queue_.empty()) {
        const Entry next = queue_.front();
        if (inUse() + next.cost > capacity_ && !holders_.empty()) break;
        if (capacity_ <= 0) break;
        holders_.push_back(next);
        queue_.erase(queue_.begin());
    }
}

bool AttackDirector::holds(int enemyId) const {
    return std::any_of(holders_.begin(), holders_.end(), [enemyId](const Entry& e) { return e.id == enemyId; });
}

bool AttackDirector::waiting(int enemyId) const {
    return std::any_of(queue_.begin(), queue_.end(), [enemyId](const Entry& e) { return e.id == enemyId; });
}

int AttackDirector::inUse() const {
    int total = 0;
    for (const Entry& e : holders_) total += e.cost;
    return total;
}

// ---------------------------------------------------------------- Enemigo

const char* enemyModeName(EnemyMode mode) {
    switch (mode) {
    case EnemyMode::Idle: return "en_puesto";
    case EnemyMode::Alert: return "alerta";
    case EnemyMode::Chase: return "persigue";
    case EnemyMode::Circle: return "rodea";
    case EnemyMode::Attack: return "ataca";
    case EnemyMode::Recover: return "se_recupera";
    case EnemyMode::Staggered: return "tambaleo";
    case EnemyMode::Broken: return "ruptura";
    case EnemyMode::Return: return "vuelve";
    case EnemyMode::Dead: return "muerto";
    }
    return "?";
}

EnemyBrain::EnemyBrain(EnemyConfig config, std::uint64_t seed)
    : config_(std::move(config)), rng_(seed), health_(config_.maxHealth), break_(config_.breakConfig) {}

void EnemyBrain::enter(EnemyMode mode) {
    mode_ = mode;
    modeTime_ = 0;
    if (mode != EnemyMode::Attack) phaseTelegraph_ = false;
}

bool EnemyBrain::inCombat() const {
    switch (mode_) {
    case EnemyMode::Alert:
    case EnemyMode::Chase:
    case EnemyMode::Circle:
    case EnemyMode::Attack:
    case EnemyMode::Recover:
    case EnemyMode::Staggered:
    case EnemyMode::Broken:
        return true;
    default:
        return false;
    }
}

const StrikeKindConfig& EnemyBrain::kindConfig(char kind) const {
    if (kind == 'R') return config_.fast;
    if (kind == 'I') return config_.unblockable;
    return config_.normal;
}

char EnemyBrain::currentKind() const {
    if (mode_ != EnemyMode::Attack || strikeIndex_ >= combo_.size()) return 'N';
    const char k = static_cast<char>(std::toupper(static_cast<unsigned char>(combo_[strikeIndex_])));
    return (k == 'R' || k == 'I') ? k : 'N';
}

double EnemyBrain::telegraphFraction() const {
    if (!telegraphing()) return 0;
    return std::clamp(phaseTime_ / std::max(0.05, kindConfig(currentKind()).telegraph), 0.0, 1.0);
}

double EnemyBrain::telegraphLeft() const {
    if (!telegraphing()) return 0;
    return std::max(0.0, kindConfig(currentKind()).telegraph - phaseTime_);
}

void EnemyBrain::startCombo() {
    combo_ = config_.combos.empty() ? std::string("N")
                                    : config_.combos[static_cast<std::size_t>(rng_.range(0, static_cast<int>(config_.combos.size()) - 1))];
    if (combo_.empty()) combo_ = "N";
    enter(EnemyMode::Attack);
    strikeIndex_ = 0;
    phaseTelegraph_ = true;
    phaseTime_ = 0;
}

EnemyCommand EnemyBrain::tick(double dt, const EnemyPerception& p, bool hasToken) {
    EnemyCommand cmd;
    break_.tick(dt);
    modeTime_ += dt;
    sinceCombat_ += dt;
    staggerImmuneLeft_ = std::max(0.0, staggerImmuneLeft_ - dt);
    tokenCooldown_ = std::max(0.0, tokenCooldown_ - dt);

    if (mode_ == EnemyMode::Dead) {
        cmd.mode = mode_;
        return cmd;
    }

    const bool perceives = p.targetValid && (p.seen || p.heard);
    sincePerceived_ = perceives ? 0.0 : sincePerceived_ + dt;

    // Recuperación fuera de combate, nunca instantánea (2.5, 1.5.4).
    if (sinceCombat_ >= config_.outOfCombatDelay && health_ < config_.maxHealth) {
        health_ = std::min(config_.maxHealth, health_ + config_.maxHealth * config_.regenFraction * dt);
    }

    // Ruptura: vulnerable mientras dure la ventana.
    if (break_.vulnerable()) {
        if (mode_ != EnemyMode::Broken) enter(EnemyMode::Broken);
    } else if (mode_ == EnemyMode::Broken) {
        enter(EnemyMode::Circle);
        tokenCooldown_ = config_.recoverTime;
    }

    // Pierde al jugador: muerto o sin verlo ni oírlo un rato.
    if (mode_ != EnemyMode::Idle && mode_ != EnemyMode::Return) {
        if (!p.targetValid) {
            enter(EnemyMode::Return);
        } else if (inCombat() && mode_ != EnemyMode::Broken && mode_ != EnemyMode::Staggered &&
                   sincePerceived_ > config_.loseTime) {
            enter(EnemyMode::Return);
        }
    }

    switch (mode_) {
    case EnemyMode::Idle:
        if (perceives) {
            enter(EnemyMode::Alert);
            broadcast_ = true;
        }
        break;
    case EnemyMode::Return:
        cmd.move = EnemyMove::ReturnHome;
        if (perceives) {
            enter(EnemyMode::Alert);
            broadcast_ = true;
        } else if (p.distanceHome <= config_.homeReached) {
            enter(EnemyMode::Idle);
        }
        break;
    case EnemyMode::Alert:
        cmd.move = EnemyMove::Hold;
        sinceCombat_ = 0;
        if (modeTime_ >= config_.alertTime) enter(EnemyMode::Chase);
        break;
    case EnemyMode::Chase:
    case EnemyMode::Circle: {
        sinceCombat_ = 0;
        cmd.wantsToken = tokenCooldown_ <= 0;
        const bool token = hasToken && cmd.wantsToken;
        if (token) {
            tokenHeldTime_ += dt;
            cmd.move = EnemyMove::Engage;
            if (p.distance <= config_.attackRange) {
                tokenHeldTime_ = 0;
                startCombo();
                cmd.move = EnemyMove::Hold;
            } else if (tokenHeldTime_ > config_.approachTimeout) {
                // No llega: devuelve la ficha para que ataque otro.
                tokenHeldTime_ = 0;
                tokenCooldown_ = config_.recoverTime;
                cmd.wantsToken = false;
            }
        } else {
            tokenHeldTime_ = 0;
            if (mode_ == EnemyMode::Chase) {
                cmd.move = EnemyMove::Approach;
                if (p.distance <= config_.engageRange) enter(EnemyMode::Circle);
            } else {
                cmd.move = EnemyMove::Circle;
                if (p.distance > config_.engageRange * 1.5) enter(EnemyMode::Chase);
            }
        }
        break;
    }
    case EnemyMode::Attack:
        sinceCombat_ = 0;
        cmd.wantsToken = true;
        cmd.move = EnemyMove::Hold;
        phaseTime_ += dt;
        if (phaseTelegraph_) {
            const char kind = currentKind();
            const StrikeKindConfig& k = kindConfig(kind);
            if (phaseTime_ >= k.telegraph) {
                cmd.strike = true;
                cmd.strikeSpec = {kind, k.damage, k.impact, kind == 'I'};
                phaseTelegraph_ = false;
                phaseTime_ = 0;
                ++strikeIndex_;
            }
        } else if (phaseTime_ >= config_.strikeGap) {
            if (strikeIndex_ < combo_.size()) {
                phaseTelegraph_ = true;
                phaseTime_ = 0;
            } else {
                enter(EnemyMode::Recover);
                tokenCooldown_ = config_.recoverTime;
                cmd.wantsToken = false;
            }
        }
        break;
    case EnemyMode::Recover:
        sinceCombat_ = 0;
        cmd.move = EnemyMove::Circle;
        if (modeTime_ >= config_.recoverTime) enter(EnemyMode::Circle);
        break;
    case EnemyMode::Staggered:
        sinceCombat_ = 0;
        staggerLeft_ -= dt;
        if (staggerLeft_ <= 0) {
            enter(EnemyMode::Circle);
            tokenCooldown_ = config_.recoverTime * 0.5;
        }
        break;
    case EnemyMode::Broken:
    case EnemyMode::Dead:
        break;
    }

    cmd.justAlerted = broadcast_;
    broadcast_ = false;
    cmd.mode = mode_;
    return cmd;
}

EnemyHitReaction EnemyBrain::receiveHit(double damage, double impact, bool finisher) {
    EnemyHitReaction r;
    if (mode_ == EnemyMode::Dead) return r;
    const bool wasCalm = mode_ == EnemyMode::Idle || mode_ == EnemyMode::Return;
    sinceCombat_ = 0;
    sincePerceived_ = 0;  // Sabe de dónde viene el golpe

    r.damage = std::min(health_, std::max(0.0, damage));
    health_ -= r.damage;
    if (finisher) {
        break_.consumeVulnerability();
    } else {
        r.brokeGuard = break_.addImpact(impact);
    }
    if (health_ <= 0) {
        health_ = 0;
        enter(EnemyMode::Dead);
        r.died = true;
        return r;
    }
    if (r.brokeGuard) {
        enter(EnemyMode::Broken);
        return r;
    }
    if (wasCalm) {
        enter(EnemyMode::Alert);
        broadcast_ = true;
    }
    // Tambaleo si el impacto supera su estabilidad; los imparables no se interrumpen (hiperarmadura).
    const bool unstoppable = mode_ == EnemyMode::Attack && currentKind() == 'I';
    if (!finisher && mode_ != EnemyMode::Broken && !unstoppable && staggerImmuneLeft_ <= 0 && impact >= config_.stability) {
        staggerLeft_ = config_.staggerSeconds;
        staggerImmuneLeft_ = config_.staggerSeconds + config_.staggerImmunity;
        enter(EnemyMode::Staggered);
        r.staggered = true;
    }
    return r;
}

void EnemyBrain::receiveParry(double breakImpact) {
    if (mode_ == EnemyMode::Dead) return;
    sinceCombat_ = 0;
    sincePerceived_ = 0;
    if (break_.addImpact(breakImpact)) {
        enter(EnemyMode::Broken);
        return;
    }
    staggerLeft_ = config_.parriedStun;
    enter(EnemyMode::Staggered);
}

void EnemyBrain::alert() {
    if (mode_ == EnemyMode::Idle || mode_ == EnemyMode::Return) {
        enter(EnemyMode::Alert);
        sincePerceived_ = 0;
    }
}

void EnemyBrain::forgetTarget() {
    if (mode_ == EnemyMode::Dead) return;
    sincePerceived_ = 1e9;
    if (mode_ != EnemyMode::Idle) enter(EnemyMode::Return);
}

void EnemyBrain::reset() {
    health_ = config_.maxHealth;
    break_ = BreakMeter(config_.breakConfig);
    sinceCombat_ = 1e9;
    sincePerceived_ = 1e9;
    staggerLeft_ = staggerImmuneLeft_ = tokenHeldTime_ = tokenCooldown_ = 0;
    broadcast_ = false;
    enter(EnemyMode::Idle);
}

} // namespace forge
