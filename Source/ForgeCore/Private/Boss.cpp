#include "forge/Boss.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace forge {

const char* bossAttackName(BossAttack a) {
    switch (a) {
        case BossAttack::None: return "ninguno";
        case BossAttack::Claws: return "zarpazos";
        case BossAttack::Lunge: return "embestida";
        case BossAttack::Summon: return "invocar";
        case BossAttack::Slam: return "golpe_de_suelo";
        case BossAttack::Mixed: return "combo_mixto";
        case BossAttack::Leap: return "salto";
    }
    return "?";
}

const char* bossModeName(BossMode m) {
    switch (m) {
        case BossMode::Asleep: return "dormida";
        case BossMode::Roar: return "ruge";
        case BossMode::Stalk: return "acecha";
        case BossMode::Telegraph: return "avisa";
        case BossMode::Follow: return "encadena";
        case BossMode::Lunge: return "embiste";
        case BossMode::Leaping: return "salta";
        case BossMode::Stuck: return "clavada";
        case BossMode::Exposed: return "nucleo_expuesto";
        case BossMode::Stunned: return "descolocada";
        case BossMode::Broken: return "ruptura";
        case BossMode::Dead: return "muerta";
    }
    return "?";
}

bool parseBossAttack(char letter, BossAttack& out) {
    switch (std::toupper(static_cast<unsigned char>(letter))) {
        case 'Z': out = BossAttack::Claws; return true;
        case 'E': out = BossAttack::Lunge; return true;
        case 'I': out = BossAttack::Summon; return true;
        case 'S': out = BossAttack::Slam; return true;
        case 'M': out = BossAttack::Mixed; return true;
        case 'D': out = BossAttack::Leap; return true;
        default: return false;
    }
}

BossBrain::BossBrain(BossConfig config, std::uint64_t seed)
    : config_(std::move(config)), rng_(seed), health_(config_.maxHealth), break_(config_.breakConfig) {
    pattern_ = config_.phases[0].opener;
}

void BossBrain::enter(BossMode mode) {
    mode_ = mode;
    modeTime_ = 0;
}

void BossBrain::stalk(double wait) {
    attack_ = BossAttack::None;
    waitLeft_ = wait * phaseConfig().recoverScale;
    tokenWait_ = approachTime_ = 0;
    enter(BossMode::Stalk);
}

int BossBrain::phaseForHealth() const {
    const double share = health_ / std::max(1.0, config_.maxHealth);
    int phase = 1;
    for (int i = 1; i < 3; ++i) {
        if (share <= config_.phases[static_cast<std::size_t>(i)].from) phase = i + 1;
    }
    return phase;
}

bool BossBrain::canBeHurt() const {
    return mode_ != BossMode::Dead && mode_ != BossMode::Asleep && mode_ != BossMode::Roar && mode_ != BossMode::Leaping;
}

char BossBrain::strikeKind() const {
    if (strikeIndex_ >= combo_.size()) return 'N';
    const char k = static_cast<char>(std::toupper(static_cast<unsigned char>(combo_[strikeIndex_])));
    return k == 'R' || k == 'I' ? k : 'N';
}

const StrikeKindConfig& BossBrain::strikeConfig() const {
    switch (attack_) {
        case BossAttack::Lunge: return config_.lunge;
        case BossAttack::Slam: return config_.slam;
        case BossAttack::Leap: return config_.leap;
        default: break;
    }
    const char k = strikeKind();
    return k == 'R' ? config_.fast : (k == 'I' ? config_.unblockable : config_.normal);
}

double BossBrain::telegraphTotal() const {
    const double base = attack_ == BossAttack::Summon ? config_.summonTelegraph : strikeConfig().telegraph;
    return std::max(0.05, base * phaseConfig().telegraphScale);
}

bool BossBrain::currentUnblockable() const {
    switch (attack_) {
        case BossAttack::Lunge:
        case BossAttack::Slam:
        case BossAttack::Leap: return true;
        case BossAttack::Claws:
        case BossAttack::Mixed: return strikeKind() == 'I';
        default: return false;
    }
}

double BossBrain::telegraphFraction() const {
    return telegraphing() ? std::clamp(modeTime_ / telegraphTotal(), 0.0, 1.0) : 0.0;
}

double BossBrain::telegraphLeft() const {
    return telegraphing() ? std::max(0.0, telegraphTotal() - modeTime_) : 0.0;
}

EnemyStrike BossBrain::makeStrike(const StrikeKindConfig& k, char kind) const {
    EnemyStrike s;
    s.kind = kind;
    s.damage = k.damage;
    s.impact = k.impact;
    s.unblockable = currentUnblockable();
    s.charge = attack_ == BossAttack::Lunge;
    return s;
}

void BossBrain::chooseNext(int brood) {
    const BossPhaseConfig& phase = phaseConfig();
    // Un patrón mal escrito en la configuración no la deja parada: las letras desconocidas se saltan.
    for (int guard = 0; guard < 32 && next_ == BossAttack::None; ++guard) {
        if (patternIndex_ >= pattern_.size()) {
            pattern_ = phase.patterns.empty() ? std::string("Z")
                                              : phase.patterns[static_cast<std::size_t>(rng_.range(0, static_cast<int>(phase.patterns.size()) - 1))];
            patternIndex_ = 0;
            if (pattern_.empty()) continue;
        }
        parseBossAttack(pattern_[patternIndex_++], next_);
    }
    if (next_ == BossAttack::None) next_ = BossAttack::Claws;
    if (next_ == BossAttack::Summon && brood + config_.broodSize > config_.broodMax) next_ = BossAttack::Slam;
}

void BossBrain::beginAttack() {
    attack_ = next_;
    next_ = BossAttack::None;
    combo_.clear();
    strikeIndex_ = 0;
    if (attack_ == BossAttack::Claws || attack_ == BossAttack::Mixed) {
        const std::vector<std::string>& list = attack_ == BossAttack::Claws ? config_.clawCombos : config_.mixedCombos;
        combo_ = list.empty() ? std::string("NNN") : list[static_cast<std::size_t>(rng_.range(0, static_cast<int>(list.size()) - 1))];
        if (combo_.empty()) combo_ = "N";
    }
    enter(BossMode::Telegraph);
}

BossCommand BossBrain::tick(double dt, const BossPerception& p, bool hasToken) {
    BossCommand cmd;
    auto done = [&]() {
        cmd.mode = mode_;
        return cmd;
    };
    if (mode_ == BossMode::Dead) return done();
    break_.tick(dt);
    modeTime_ += dt;
    boostLeft_ = std::max(0.0, boostLeft_ - dt);

    if (mode_ == BossMode::Asleep) {
        if (p.engaged && p.targetValid) {
            enter(BossMode::Roar);
            cmd.event = BossEvent::Intro;
        }
        return done();
    }
    if (!p.targetValid && mode_ != BossMode::Leaping) {
        // Sin nadie a quien atacar se queda quieta; al reaparecer el jugador, el motor la reinicia.
        if (mode_ != BossMode::Stalk && mode_ != BossMode::Broken) stalk(config_.recoverTime);
        return done();
    }

    if (mode_ == BossMode::Broken && !break_.vulnerable()) stalk(config_.recoverTime);

    // Cambio de fase. Las ventanas de castigo ya ganadas, la embestida y el salto terminan antes.
    const bool interruptible = mode_ == BossMode::Stalk || mode_ == BossMode::Telegraph || mode_ == BossMode::Follow;
    if (interruptible && phaseForHealth() > phase_) {
        phase_ = phaseForHealth();
        attack_ = next_ = BossAttack::None;
        pattern_ = phaseConfig().opener;
        patternIndex_ = 0;
        enter(BossMode::Roar);
        cmd.event = BossEvent::PhaseChange;
        return done();
    }

    switch (mode_) {
        case BossMode::Roar:
            // El de entrada (fase 1) puede durar otra cosa que los de cambio de fase.
            cmd.move = BossMove::Hold;
            if (modeTime_ >= (phase_ == 1 ? config_.introSeconds : config_.roarSeconds)) stalk(0);
            break;

        case BossMode::Stalk: {
            waitLeft_ = std::max(0.0, waitLeft_ - dt);
            cmd.move = BossMove::Circle;
            if (waitLeft_ > 0) break;
            if (next_ == BossAttack::None) chooseNext(p.brood);
            cmd.wantsToken = true;
            tokenWait_ += dt;
            if (!hasToken && tokenWait_ < config_.tokenPatience) break;
            const bool combo = next_ == BossAttack::Claws || next_ == BossAttack::Mixed;
            const double range = combo ? config_.clawRange : (next_ == BossAttack::Slam ? config_.slamRange : 1e18);
            if (p.distance <= range) {
                beginAttack();
                cmd.move = BossMove::Hold;
                break;
            }
            cmd.move = BossMove::Approach;
            approachTime_ += dt;
            // Huir corriendo no sirve: si no la dejas llegar, embiste.
            if (approachTime_ >= config_.approachTimeout) next_ = BossAttack::Lunge;
            break;
        }

        case BossMode::Telegraph:
            cmd.wantsToken = true;
            cmd.move = attack_ == BossAttack::Claws || attack_ == BossAttack::Mixed ? BossMove::StepIn : BossMove::Hold;
            if (modeTime_ < telegraphTotal()) break;
            cmd.strike = makeStrike(strikeConfig(), attack_ == BossAttack::Lunge ? 'C' : (attack_ == BossAttack::Slam || attack_ == BossAttack::Leap ? 'I' : strikeKind()));
            switch (attack_) {
                case BossAttack::Lunge:
                    cmd.event = BossEvent::LungeStart;
                    cmd.move = BossMove::Lunge;
                    enter(BossMode::Lunge);
                    break;
                case BossAttack::Leap:
                    cmd.event = BossEvent::LeapStart;
                    cmd.move = BossMove::Leap;
                    enter(BossMode::Leaping);
                    break;
                case BossAttack::Summon:
                    cmd.event = BossEvent::Summon;
                    cmd.summon = std::max(0, std::min(config_.broodSize, config_.broodMax - p.brood));
                    enter(BossMode::Exposed);
                    break;
                case BossAttack::Slam:
                    cmd.event = BossEvent::Slam;
                    ++strikeIndex_;
                    enter(BossMode::Follow);
                    break;
                default:
                    cmd.event = BossEvent::Strike;
                    ++strikeIndex_;
                    enter(BossMode::Follow);
                    break;
            }
            break;

        case BossMode::Follow:
            cmd.wantsToken = true;
            cmd.move = BossMove::Hold;
            if (modeTime_ < config_.strikeGap * phaseConfig().recoverScale) break;
            if (strikeIndex_ < combo_.size()) {
                enter(BossMode::Telegraph);
            } else {
                stalk(config_.recoverTime);
            }
            break;

        case BossMode::Lunge:
            cmd.wantsToken = true;
            cmd.move = BossMove::Lunge;
            if (modeTime_ >= config_.lungeSeconds || p.blocked) {
                cmd.move = BossMove::Hold;
                enter(BossMode::Stuck);
            }
            break;

        case BossMode::Leaping:
            cmd.wantsToken = true;
            cmd.move = BossMove::Leap;
            if (modeTime_ >= config_.leapSeconds) {
                cmd.event = BossEvent::Land;
                cmd.strike = makeStrike(config_.leap, 'I');
                cmd.move = BossMove::Hold;
                boostLeft_ = config_.breakBoostSeconds;
                enter(BossMode::Stuck);
            }
            break;

        case BossMode::Stuck:
            // Suelta la ficha: mientras se la castiga, las larvas aprovechan para atacar.
            cmd.move = BossMove::Hold;
            if (modeTime_ >= (attack_ == BossAttack::Leap ? config_.leapStuckSeconds : config_.lungeStuckSeconds)) stalk(config_.recoverTime * 0.5);
            break;

        case BossMode::Exposed:
            cmd.move = BossMove::Hold;
            if (modeTime_ >= config_.exposedSeconds) stalk(config_.recoverTime * 0.5);
            break;

        case BossMode::Stunned:
            cmd.move = BossMove::Hold;
            if (modeTime_ >= config_.parriedStun) stalk(config_.recoverTime * 0.5);
            break;

        case BossMode::Broken:
        case BossMode::Asleep:
        case BossMode::Dead:
            break;
    }
    return done();
}

BossHitReaction BossBrain::receiveHit(double damage, double impact, bool finisher, bool releases) {
    BossHitReaction r;
    if (!canBeHurt()) return r;
    r.damage = std::min(health_, std::max(0.0, damage));
    health_ -= r.damage;
    if (finisher || releases) {
        break_.consumeVulnerability();
    } else {
        r.brokeGuard = break_.addImpact(impact * (breakBoosted() ? config_.breakBoost : 1.0));
    }
    if (health_ <= 0) {
        health_ = 0;
        attack_ = BossAttack::None;
        enter(BossMode::Dead);
        r.died = true;
    } else if (r.brokeGuard) {
        attack_ = BossAttack::None;
        enter(BossMode::Broken);
    }
    return r;
}

void BossBrain::receiveParry(double breakImpact) {
    if (!canBeHurt() || mode_ == BossMode::Broken) return;
    if (break_.addImpact(breakImpact * (breakBoosted() ? config_.breakBoost : 1.0))) {
        attack_ = BossAttack::None;
        enter(BossMode::Broken);
        return;
    }
    // Solo los zarpazos se desvían, y al hacerlo se corta el combo.
    if (mode_ == BossMode::Follow || mode_ == BossMode::Telegraph) {
        attack_ = BossAttack::None;
        enter(BossMode::Stunned);
    }
}

void BossBrain::reset() {
    health_ = config_.maxHealth;
    break_ = BreakMeter(config_.breakConfig);
    phase_ = 1;
    attack_ = next_ = BossAttack::None;
    pattern_ = config_.phases[0].opener;
    patternIndex_ = strikeIndex_ = 0;
    combo_.clear();
    waitLeft_ = tokenWait_ = approachTime_ = boostLeft_ = 0;
    enter(BossMode::Asleep);
}

void BossBrain::forcePhase(int phase) {
    if (mode_ == BossMode::Dead) return;
    const int want = std::clamp(phase, 1, 3);
    health_ = config_.maxHealth * config_.phases[static_cast<std::size_t>(want - 1)].from;
    if (want < phase_) phase_ = want;  // Hacia delante lo cambia el rugido de siempre
}

void BossBrain::forceAttack(BossAttack attack) {
    if (mode_ == BossMode::Dead || attack == BossAttack::None) return;
    next_ = attack;
    waitLeft_ = 0;
}

// ---------------------------------------------------------------- Onda

WaveContact ShockWave::tick(double dt, double distance, double feet) {
    radius_ = std::min(cfg_.maxRadius, radius_ + cfg_.speed * dt);
    if (resolved_) return WaveContact::None;
    const double inner = radius_ - cfg_.thickness - cfg_.speed * dt;  // Con el tramo recorrido: un tirón no la salta sola
    const double nearEdge = distance - cfg_.targetRadius, farEdge = distance + cfg_.targetRadius;
    if (nearEdge > radius_) return WaveContact::None;
    if (farEdge >= inner) {
        touched_ = true;
        if (feet < cfg_.clearHeight) {
            resolved_ = true;
            return WaveContact::Hit;
        }
        return WaveContact::None;
    }
    resolved_ = true;
    return touched_ ? WaveContact::Jumped : WaveContact::None;
}

// ---------------------------------------------------------------- Grietas

CrackField::CrackField(std::uint64_t seed, CrackConfig cfg) : cfg_(cfg) {
    Random rng(seed);
    const int count = std::max(0, cfg_.count);
    const double step = count > 0 ? 360.0 / count : 0.0;
    const double turn = rng.unit() * 360.0;
    for (int i = 0; i < count; ++i) {
        // Repartidas alrededor con algo de desorden: siempre queda sitio seguro entre dos.
        cracks_.push_back({turn + step * (i + 0.4 * (rng.unit() - 0.5)), cfg_.length * (0.8 + 0.4 * rng.unit())});
    }
}

bool CrackField::contains(double x, double y) const {
    for (const Crack& c : cracks_) {
        const double rad = c.yaw * 3.14159265358979323846 / 180.0;
        const double along = x * std::cos(rad) + y * std::sin(rad);
        const double side = -x * std::sin(rad) + y * std::cos(rad);
        if (along >= cfg_.startOffset && along <= cfg_.startOffset + c.length && std::fabs(side) <= cfg_.width / 2) return true;
    }
    return false;
}

bool CrackField::tick(double dt, double x, double y, double feet) {
    time_ += dt;
    sinceHurt_ += dt;
    if (warning() || finished() || feet >= cfg_.clearHeight || sinceHurt_ < cfg_.tickSeconds || !contains(x, y)) return false;
    sinceHurt_ = 0;
    return true;
}

} // namespace forge
