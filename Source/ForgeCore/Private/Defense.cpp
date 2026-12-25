#include "forge/Defense.h"

#include <algorithm>

namespace forge {

const char* defenseResultName(DefenseResult r) {
    switch (r) {
        case DefenseResult::Hit: return "golpe_recibido";
        case DefenseResult::Blocked: return "bloqueo";
        case DefenseResult::PerfectBlock: return "bloqueo_perfecto";
        case DefenseResult::Parried: return "parry";
        case DefenseResult::Dodged: return "esquiva";
        case DefenseResult::PerfectDodge: return "esquiva_perfecta";
        case DefenseResult::Missed: return "fallo_enemigo";
    }
    return "?";
}

void DefenseState::pressBlock() {
    // Un toque abre la ventana perfecta salvo que se esté machacando el botón.
    perfectArmed_ = canDefend() && sinceBlockPress_ >= config_.perfectBlockRetapLockout;
    sinceBlockPress_ = 0;
    blockHeld_ = true;
}

bool DefenseState::pressParry() {
    if (!canDefend() || !parryUsed_) return false;
    sinceParry_ = 0;
    parryUsed_ = false;
    return true;
}

void DefenseState::startDodge(bool invulnerable, WeightClass weight) {
    sinceDodge_ = 0;
    dodgeWeight_ = weight;
    invulnerable_ = invulnerable;
}

void DefenseState::tick(double dt, bool invulnerable) {
    sinceBlockPress_ += dt;
    sinceParry_ += dt;
    sinceDodge_ += dt;
    parryRecoveryLeft_ = std::max(0.0, parryRecoveryLeft_ - dt);
    guardBrokenLeft_ = std::max(0.0, guardBrokenLeft_ - dt);
    counterLeft_ = std::max(0.0, counterLeft_ - dt);
    stanceLeft_ = std::max(0.0, stanceLeft_ - dt);
    invulnerable_ = invulnerable;
    if (!parryUsed_ && sinceParry_ > config_.parryWindow) {
        // Parry al aire: recuperación corta en la que no hay defensa (2.3).
        parryUsed_ = true;
        parryFailedFlag_ = true;
        parryRecoveryLeft_ = config_.parryFailRecovery;
    }
}

void DefenseState::holdCounter(double seconds) {
    if (counterLeft_ > 0) counterLeft_ = std::max(counterLeft_, seconds);
}

bool DefenseState::consumeCounter() {
    if (counterLeft_ <= 0) return false;
    counterLeft_ = 0;
    return true;
}

bool DefenseState::takeParryFailed() {
    const bool v = parryFailedFlag_;
    parryFailedFlag_ = false;
    return v;
}

DefenseOutcome DefenseState::resolve(const IncomingAttack& attack, Stamina& stamina, const Progression& progression,
                                     double defence, const WeaponProfile& guard, const AttributeConfig& attr,
                                     const ExperienceConfig& xp) {
    DefenseOutcome out;

    auto dodgeXp = [&](bool perfect) {
        DodgeEvent e;
        e.avoidedRealAttack = true;
        e.avoidedDamage = attack.damage;
        e.perfect = perfect;
        e.weight = dodgeWeight_;
        e.enemyLevel = attack.enemyLevel;
        return xpForDodge(progression, e, xp);
    };

    if (!attack.inReach) {
        // Falla por distancia: solo cuenta como esquiva si el jugador acaba de esquivar.
        if (sinceDodge_ <= config_.dodgeCredit) {
            out.result = DefenseResult::Dodged;
            out.xp = dodgeXp(false);
        } else {
            out.result = DefenseResult::Missed;
        }
        return out;
    }

    if (invulnerable_) {
        const bool perfect = sinceDodge_ <= config_.perfectDodgeWindow;
        out.result = perfect ? DefenseResult::PerfectDodge : DefenseResult::Dodged;
        out.xp = dodgeXp(perfect);
        if (perfect) {
            counterLeft_ = config_.counterWindow;
            counterFromDodge_ = true;
        }
        return out;
    }

    DefenceAction action = DefenceAction::Armour;
    if (!attack.unblockable && canDefend()) {
        if (stanceLeft_ > 0) {
            action = DefenceAction::Parry;
            out.fromStance = true;
        } else if (!parryUsed_ && sinceParry_ <= config_.parryWindow) {
            action = DefenceAction::Parry;
        } else if (perfectArmed_ && sinceBlockPress_ <= config_.perfectBlockWindow) {
            action = DefenceAction::PerfectBlock;
        } else if (blockHeld_) {
            action = DefenceAction::Block;
        }
    }

    out.hit = resolveIncomingHit(attack.damage, defence, attack.penetration, attack.enemyTier, action, guard, attr);

    switch (action) {
        case DefenceAction::Parry:
            if (!out.fromStance) parryUsed_ = true;
            out.result = DefenseResult::Parried;
            out.enemyBreakImpact = config_.parryBreakImpact;
            counterLeft_ = config_.counterWindow;
            counterFromDodge_ = false;
            break;
        case DefenceAction::PerfectBlock:
            perfectArmed_ = false;
            out.result = DefenseResult::PerfectBlock;
            break;
        case DefenceAction::Block: out.result = DefenseResult::Blocked; break;
        case DefenceAction::Armour: out.result = DefenseResult::Hit; break;
    }

    // Estamina del bloqueo; si no alcanza, la guardia se rompe y solo se bloquea la parte cubierta.
    if (out.hit.staminaCost > 0) {
        const double available = stamina.canAct() ? stamina.current() : 0.0;
        if (available >= out.hit.staminaCost) {
            stamina.trySpend(out.hit.staminaCost);
        } else {
            const double covered = out.hit.staminaCost > 0 ? available / out.hit.staminaCost : 0.0;
            if (available > 0) stamina.trySpend(available + 1.0);  // Gasta lo que queda y se agota
            out.hit.byBlock *= covered;
            out.hit.taken = out.hit.afterArmour - out.hit.byBlock;
            out.hit.staminaCost = available;
            out.guardBroken = true;
            guardBrokenLeft_ = config_.guardBreakSeconds;
            blockHeld_ = false;
        }
    }

    // Estabilidad (1.5.3): el impacto que atraviesa la defensa decide si el jugador se tambalea.
    if (out.result == DefenseResult::Hit) {
        out.staggered = attack.unblockable || attack.impact > config_.playerStability;
    } else if (out.result == DefenseResult::Blocked && !out.guardBroken) {
        out.staggered = attack.impact * (1.0 - std::clamp(guard.stability, 0.0, 1.0)) > config_.playerStability;
    }

    // XP (1.3.2): armadura y defensa activa por separado, sin contar dos veces lo mismo.
    auto append = [&out](const XpAwards& a) { out.xp.insert(out.xp.end(), a.begin(), a.end()); };
    if (out.hit.byArmour > 0) {
        append(xpForDefence(progression, {DefenceAction::Armour, out.hit.byArmour, attack.enemyLevel}, xp));
    }
    if (out.hit.byBlock > 0) {
        append(xpForDefence(progression, {action, out.hit.byBlock, attack.enemyLevel}, xp));
    }
    // Vitalidad solo con impacto soportado: no con parry ni bloqueo perfecto.
    if (out.result == DefenseResult::Hit || out.result == DefenseResult::Blocked) {
        const double mitigated = out.hit.byArmour + (out.result == DefenseResult::Blocked ? out.hit.byBlock : 0.0);
        append(xpForDamageTaken(progression, {out.hit.taken, mitigated, attack.enemyLevel}, xp));
    }
    return out;
}

} // namespace forge
