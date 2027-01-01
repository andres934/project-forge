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
    case EnemyMode::Flee: return "huye";
    case EnemyMode::Dead: return "muerto";
    }
    return "?";
}

const char* temperamentName(Temperament t) {
    switch (t) {
    case Temperament::Aggressive: return "agresivo";
    case Temperament::Territorial: return "territorial";
    case Temperament::Skittish: return "huidizo";
    }
    return "?";
}

double weightResponse(double weight) { return std::clamp(1.0 / std::max(0.1, weight), 0.25, 1.35); }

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
    if (kind == 'C') return config_.charge;
    return config_.normal;
}

double EnemyBrain::recoverTime() const {
    return config_.recoverTime * (rallied_ ? rallyScale_ : 1.0);
}

char EnemyBrain::currentKind() const {
    if (mode_ != EnemyMode::Attack || strikeIndex_ >= combo_.size()) return 'N';
    const char k = static_cast<char>(std::toupper(static_cast<unsigned char>(combo_[strikeIndex_])));
    return (k == 'R' || k == 'I' || k == 'C') ? k : 'N';
}

double EnemyBrain::telegraphFraction() const {
    if (!telegraphing()) return 0;
    return std::clamp(phaseTime_ / std::max(0.05, kindConfig(currentKind()).telegraph), 0.0, 1.0);
}

double EnemyBrain::telegraphLeft() const {
    if (!telegraphing()) return 0;
    return std::max(0.0, kindConfig(currentKind()).telegraph - phaseTime_);
}

void EnemyBrain::startCombo(const std::string* forced) {
    if (forced) {
        combo_ = *forced;
    } else {
        combo_ = config_.combos.empty() ? std::string("N")
                                        : config_.combos[static_cast<std::size_t>(rng_.range(0, static_cast<int>(config_.combos.size()) - 1))];
    }
    if (combo_.empty()) combo_ = "N";
    // Inamovible: algunos golpes normales pasan a imparables.
    if (config_.unblockableChance > 0) {
        for (char& c : combo_) {
            if ((c == 'N' || c == 'n') && rng_.chance(config_.unblockableChance)) c = 'I';
        }
    }
    chargeLeft_ = 0;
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
    sinceHit_ += dt;
    if (sinceHit_ > config_.vengefulWindow) hitStreak_ = 0;

    if (mode_ == EnemyMode::Dead) {
        cmd.mode = mode_;
        return cmd;
    }

    bool perceives = p.targetValid && (p.seen || p.heard);
    if (config_.temperament == Temperament::Territorial) {
        // Solo le importa el jugador dentro de su terreno; en combate lo deja ir al alejarse lo bastante.
        const double limit = config_.territoryRadius * (inCombat() ? config_.territoryLeash : 1.0);
        if (p.targetDistanceHome > limit) perceives = false;
    }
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
        tokenCooldown_ = recoverTime();
    }

    // Vengativo: tras encajar varios golpes seguidos contraataca al momento, sin esperar ficha.
    if (vengeance_ && !airborne_ && downLeft_ <= 0) {
        vengeance_ = false;
        if (mode_ != EnemyMode::Broken && mode_ != EnemyMode::Attack && p.targetValid) {
            startCombo(&config_.vengefulCombo);
        }
    }

    // En el aire o recomponiéndose tras caer: no decide nada.
    if (airborne_ || downLeft_ > 0) {
        if (airborne_) {
            airTime_ += dt;
            if (airTime_ > 3) land();  // Por si el motor no avisa de que ha caído
        } else {
            downLeft_ -= dt;
            if (downLeft_ <= 0) knockdown_ = false;
        }
        sinceCombat_ = 0;
        if (mode_ == EnemyMode::Staggered) staggerLeft_ -= dt;
        cmd.justAlerted = broadcast_;
        broadcast_ = false;
        cmd.mode = mode_;
        return cmd;
    }

    // Pierde al jugador: muerto o sin verlo ni oírlo un rato.
    if (mode_ != EnemyMode::Idle && mode_ != EnemyMode::Return && mode_ != EnemyMode::Flee) {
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
            enter(config_.temperament == Temperament::Skittish ? EnemyMode::Flee : EnemyMode::Alert);
            broadcast_ = true;
        }
        break;
    case EnemyMode::Return:
        cmd.move = EnemyMove::ReturnHome;
        if (perceives) {
            enter(config_.temperament == Temperament::Skittish ? EnemyMode::Flee : EnemyMode::Alert);
            broadcast_ = true;
        } else if (p.distanceHome <= config_.homeReached) {
            enter(EnemyMode::Idle);
        }
        break;
    case EnemyMode::Flee:
        // Huye mientras lo perciba y un poco más; luego vuelve tranquilo a su puesto.
        cmd.move = EnemyMove::Flee;
        if (sincePerceived_ > config_.fleeSeconds) enter(EnemyMode::Return);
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
        const bool tooClose = config_.retreatRange > 0 && p.distance < config_.retreatRange;
        if (token && !tooClose) {
            tokenHeldTime_ += dt;
            cmd.move = EnemyMove::Engage;
            if (p.distance <= config_.attackRange) {
                tokenHeldTime_ = 0;
                startCombo();
                cmd.move = EnemyMove::Hold;
            } else if (tokenHeldTime_ > config_.approachTimeout) {
                // No llega: devuelve la ficha para que ataque otro.
                tokenHeldTime_ = 0;
                tokenCooldown_ = recoverTime();
                cmd.wantsToken = false;
            }
        } else if (tooClose) {
            // Tirador: se aparta para recuperar la distancia antes de volver a lanzar.
            tokenHeldTime_ = 0;
            cmd.move = EnemyMove::Retreat;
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
                cmd.strikeSpec = {kind, k.damage, k.impact, kind == 'I' || kind == 'C', config_.ranged && kind != 'C', kind == 'C'};
                phaseTelegraph_ = false;
                phaseTime_ = 0;
                ++strikeIndex_;
                if (kind == 'C') {
                    chargeLeft_ = config_.chargeSeconds;
                    cmd.move = EnemyMove::Charge;
                }
            }
        } else if (chargeLeft_ > 0) {
            // Embestida en línea recta; el hueco entre golpes empieza al terminar.
            cmd.move = EnemyMove::Charge;
            chargeLeft_ -= dt;
            phaseTime_ = 0;
        } else if (phaseTime_ >= config_.strikeGap) {
            if (strikeIndex_ < combo_.size()) {
                phaseTelegraph_ = true;
                phaseTime_ = 0;
            } else {
                enter(EnemyMode::Recover);
                tokenCooldown_ = recoverTime();
                cmd.wantsToken = false;
            }
        }
        break;
    case EnemyMode::Recover:
        sinceCombat_ = 0;
        cmd.move = (config_.retreatRange > 0 && p.distance < config_.retreatRange) ? EnemyMove::Retreat : EnemyMove::Circle;
        if (modeTime_ >= recoverTime()) enter(EnemyMode::Circle);
        break;
    case EnemyMode::Staggered:
        sinceCombat_ = 0;
        staggerLeft_ -= dt;
        if (staggerLeft_ <= 0) {
            enter(EnemyMode::Circle);
            tokenCooldown_ = recoverTime() * 0.5;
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

EnemyHitReaction EnemyBrain::receiveHit(double damage, double impact, bool finisher, bool releases) {
    EnemyHitReaction r;
    if (mode_ == EnemyMode::Dead) return r;
    const bool wasCalm = mode_ == EnemyMode::Idle || mode_ == EnemyMode::Return;
    sinceCombat_ = 0;
    sincePerceived_ = 0;  // Sabe de dónde viene el golpe

    r.damage = std::min(health_, std::max(0.0, damage * config_.damageTaken));
    health_ -= r.damage;
    if (finisher || releases) {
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
    if (config_.temperament == Temperament::Skittish) {
        // La fauna huidiza no se defiende: sale corriendo.
        if (mode_ != EnemyMode::Flee) broadcast_ = true;
        enter(EnemyMode::Flee);
        return r;
    }
    if (wasCalm) {
        enter(EnemyMode::Alert);
        broadcast_ = true;
    }
    // Vengativo: cuenta la racha de golpes encajados con poco tiempo entre ellos.
    if (config_.vengefulHits > 0) {
        hitStreak_ = sinceHit_ <= config_.vengefulWindow ? hitStreak_ + 1 : 1;
        sinceHit_ = 0;
        if (hitStreak_ >= config_.vengefulHits && mode_ != EnemyMode::Attack) {
            hitStreak_ = 0;
            vengeance_ = true;
            return r;  // No se tambalea: responde
        }
    }
    // Tambaleo si el impacto supera su estabilidad; los imparables no se interrumpen (hiperarmadura).
    const bool unstoppable = mode_ == EnemyMode::Attack && (currentKind() == 'I' || currentKind() == 'C' || chargeLeft_ > 0);
    if (!finisher && mode_ != EnemyMode::Broken && !unstoppable && staggerImmuneLeft_ <= 0 && impact >= config_.stability) {
        staggerLeft_ = config_.staggerSeconds;
        staggerImmuneLeft_ = config_.staggerSeconds + config_.staggerImmunity;
        enter(EnemyMode::Staggered);
        r.staggered = true;
    }
    return r;
}

EnemyKnock EnemyBrain::receiveKnock(double push, double lift, bool knockdown) {
    const bool unstoppable = mode_ == EnemyMode::Attack && (currentKind() == 'I' || currentKind() == 'C' || chargeLeft_ > 0);
    if (unstoppable) return {};
    const double response = weightResponse(config_.weight);
    EnemyKnock out{push * response, lift * response};
    if (out.lift < config_.minLift) out.lift = 0;
    if (mode_ == EnemyMode::Dead || out.lift <= 0) return out;
    airborne_ = true;
    airTime_ = downLeft_ = 0;
    knockdown_ = knockdown;
    if (mode_ == EnemyMode::Attack) {
        enter(EnemyMode::Circle);
        tokenCooldown_ = recoverTime() * 0.5;
    }
    return out;
}

void EnemyBrain::land() {
    if (!airborne_) return;
    airborne_ = false;
    downLeft_ = knockdown_ ? config_.knockdownSeconds : config_.landSeconds;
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
        enter(config_.temperament == Temperament::Skittish ? EnemyMode::Flee : EnemyMode::Alert);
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
    staggerLeft_ = staggerImmuneLeft_ = tokenHeldTime_ = tokenCooldown_ = chargeLeft_ = 0;
    broadcast_ = vengeance_ = false;
    hitStreak_ = 0;
    sinceHit_ = 1e9;
    airborne_ = knockdown_ = false;
    airTime_ = downLeft_ = 0;
    enter(EnemyMode::Idle);
}

// ---------------------------------------------------------------- Élites

const char* eliteTraitName(EliteTrait trait) {
    switch (trait) {
    case EliteTrait::Armored: return "Acorazado";
    case EliteTrait::Frenzied: return "Frenetico";  // Sin tilde: la fuente del HUD es ASCII por ahora
    case EliteTrait::Immovable: return "Inamovible";
    case EliteTrait::Vengeful: return "Vengativo";
    case EliteTrait::Warlord: return "Caudillo";
    }
    return "?";
}

bool parseEliteTrait(const std::string& text, EliteTrait& out) {
    std::string t;
    for (char c : text) {
        if (c != ' ') t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    // Sin depender de la tilde: «frenetico» y «frenético» valen igual.
    if (t == "acorazado" || t == "armored") out = EliteTrait::Armored;
    else if (t == "frenetico" || t == "frenético" || t == "frenzied") out = EliteTrait::Frenzied;
    else if (t == "inamovible" || t == "immovable") out = EliteTrait::Immovable;
    else if (t == "vengativo" || t == "vengeful") out = EliteTrait::Vengeful;
    else if (t == "caudillo" || t == "warlord") out = EliteTrait::Warlord;
    else return false;
    return true;
}

EnemyConfig makeElite(EnemyConfig c, const std::vector<EliteTrait>& traits, const EliteConfig& e) {
    c.maxHealth *= e.healthMultiplier;
    c.breakConfig.maximum *= e.breakMultiplier;
    c.tokenCost = std::max(c.tokenCost, e.tokenCost);
    c.level += e.levelBonus;
    c.weight *= e.weightMultiplier;
    for (EliteTrait trait : traits) {
        switch (trait) {
        case EliteTrait::Armored:
            c.damageTaken *= e.armoredDamageTaken;
            c.breakConfig.resistance *= e.armoredBreakResistance;
            break;
        case EliteTrait::Frenzied:
            for (StrikeKindConfig* k : {&c.normal, &c.fast, &c.unblockable, &c.charge}) k->telegraph *= e.frenziedTelegraphScale;
            c.strikeGap *= e.frenziedGapScale;
            c.recoverTime *= e.frenziedRecoverScale;
            // Encadena un golpe más en cada combo (repite el último).
            for (std::string& combo : c.combos) {
                if (!combo.empty()) combo += combo.back();
            }
            break;
        case EliteTrait::Immovable:
            c.stability += e.immovableStabilityBonus;
            c.weight *= e.immovableWeight;
            c.unblockableChance = std::max(c.unblockableChance, e.immovableUnblockableChance);
            break;
        case EliteTrait::Vengeful:
            c.vengefulHits = e.vengefulHits;
            break;
        case EliteTrait::Warlord:
            c.warlord = true;
            c.warlordRallyScale = e.warlordRecoverScale;
            break;
        }
    }
    return c;
}

} // namespace forge
