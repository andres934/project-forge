#include "forge/Combat.h"

#include <algorithm>

namespace forge {

namespace {
constexpr double kFrame = 1.0 / 60 / 1.4;  // Un fotograma de animación en segundos del núcleo (AttackTimeScale = 1,4)
}

std::vector<AttackAction> needleCombo() {
    // Coeficientes de XP de la tabla de 1.3.1; daño, impacto y tiempos ilustrativos.
    return {
        {"punetazo_rapido", "Punetazo rapido", 0.8, 12, 0.8, 0.35, 0.10, 0.18, 160, 55, 0.035, 0.20},
        // Aguja de brújula (aprobado por Paola el 20 dic): cara, estómago, cabeza y barbilla. Las patadas quedan
        // para las habilidades; el remate es un directo que sube en diagonal, más estrecho que la patada de antes.
        {"directo_al_cuerpo", "Directo al cuerpo", 0.9, 16, 0.8, 0.35, 0.10, 0.20, 170, 55, 0.035, 0.22},
        {"gancho", "Gancho", 1.1, 20, 1.0, 0.50, 0.14, 0.24, 170, 65, 0.050, 0.35},
        {"directo_diagonal", "Directo diagonal", 1.5, 32, 0.8, 0.80, 0.19, 0.40, 175, 60, 0.080, 0.60},
    };
}

WeaponMoveset gauntletMoveset() {
    WeaponMoveset m;
    // Por segundo hace el mismo daño que el combo anterior (±5 %), repartido hacia el último golpe. Los tiempos van con las
    // animaciones de Tools/Editor/combo_chains.py: si cambian aquí, cambian allí.
    m.combo = {
        {"relampago_uno", "Punos relampago", 0.55, 7, 0.8, 0.30, 8 * kFrame, 0.20, 160, 55, 0.012, 0.12},
        {"relampago_dos", "Punos relampago", 0.55, 7, 0.8, 0.30, 5 * kFrame, 0.20, 165, 55, 0.012, 0.14},
        {"relampago_tres", "Punos relampago", 0.60, 8, 0.8, 0.30, 5 * kFrame, 0.20, 165, 55, 0.012, 0.16},
        {"relampago_costado", "Gancho al costado", 1.1, 18, 1.0, 0.50, 8 * kFrame, 0.22, 165, 60, 0.045, 0.35},
        {"relampago_final", "Directo relampago", 2.5, 42, 0.8, 0.90, 32 * kFrame, 0.50, 175, 65, 0.150, 0.75},
    };
    const double chain[] = {2, 2, 2, 6, 20};  // Fotogramas entre el impacto y el golpe siguiente
    for (std::size_t i = 0; i < m.combo.size(); ++i) m.combo[i].chain = chain[i] * kFrame;
    // Con clics lentos la pose del golpe espera al siguiente en vez de volver a la guardia entre uno y otro.
    for (std::size_t i = 0; i + 1 < m.combo.size(); ++i) m.combo[i].settle = 25 * kFrame;
    m.combo.back().backstep = 45;
    // Mismo daño que un golpe del combo (el crítico por ejecución lo pone el contraataque) y coeficientes
    // de «contraataque perfecto» (1.3.1). Se lanza hasta 7 m hacia el objetivo.
    m.counter = {"uppercut_contraataque", "Uppercut (contraataque)", 1.0, 30, 1.5, 0.4, 0.20, 0.35, 190, 70, 0.070, 0.5, 700};
    m.charged = {"punetazo_cargado", "Puno plantado", 1.0, 45, 0.45, 1.5, 0.08, 0.45, 190, 70, 0.100, 1.0};
    return m;
}

AttackAction answerAction(bool fromDodge) {
    AttackAction a = fromDodge
        ? AttackAction{"uppercut_contraataque", "Gancho desde el suelo", 1.0, 30, 1.5, 0.4, 18 * kFrame, 30 * kFrame, 180, 70, 0.070, 0.6, 700}
        : AttackAction{"contragolpe_parry", "Contragolpe", 1.0, 30, 1.5, 0.4, 13 * kFrame, 28 * kFrame, 190, 70, 0.070, 0.6, 320};
    a.chain = (fromDodge ? 16 : 13) * kFrame;
    a.settle = 14 * kFrame;
    return a;
}

bool isAnswer(const std::string& action) { return action == "uppercut_contraataque" || action == "contragolpe_parry"; }

WeaponMoveset swordMoveset() {
    // Ilustrativo (1.5.2): la espada pega más por golpe que los guanteletes (50 frente a 40), algo más despacio
    // y con más impacto. Combo corte, revés, estocada y tajo descendente.
    WeaponMoveset m;
    m.combo = {
        {"tajo_horizontal", "Tajo horizontal", 1.0, 16, 0.9, 0.45, 0.14, 0.24, 290, 75, 0.040, 0.25},
        {"reves", "Reves", 1.05, 18, 0.9, 0.50, 0.14, 0.26, 290, 75, 0.040, 0.28},
        {"estocada_rapida", "Estocada rapida", 1.15, 14, 1.1, 0.35, 0.12, 0.26, 330, 45, 0.045, 0.25},
        {"tajo_descendente", "Tajo descendente", 1.6, 38, 0.7, 0.90, 0.24, 0.44, 300, 80, 0.085, 0.65},
    };
    m.combo[2].thrust = true;
    // Contraataque tras esquiva perfecta: acercamiento y contraestocada (coeficientes de contraataque perfecto).
    m.counter = {"contraestocada", "Contraestocada", 1.1, 32, 1.5, 0.4, 0.16, 0.32, 320, 55, 0.070, 0.5, 600};
    m.counter.thrust = true;
    m.charged = {"tajo_cargado", "Tajo cargado", 1.0, 55, 0.45, 1.5, 0.10, 0.50, 310, 85, 0.110, 1.0};
    m.charge.damageAtMin = 1.6;
    m.charge.damageAtFull = 2.8;
    m.charge.impactAtMin = 55;
    m.charge.impactAtFull = 105;
    m.comboResetTime = 1.0;
    return m;
}

const AttackAction& ComboTracker::nextLight() {
    const AttackAction& action = moveset_->combo[static_cast<std::size_t>(step_)];
    before_ = step_;
    step_ = (step_ + 1) % static_cast<int>(moveset_->combo.size());
    idle_ = 0;
    return action;
}

void ComboTracker::tick(double dt) {
    idle_ += dt;
    if (moveset_ && idle_ >= moveset_->comboResetTime) step_ = 0;
}

double chargeFraction(const ChargeConfig& c, double holdSeconds) {
    if (holdSeconds <= c.minHold) return 0.0;
    return std::clamp((holdSeconds - c.minHold) / std::max(1e-6, c.fullCharge - c.minHold), 0.0, 1.0);
}

AttackAction chargedAction(const WeaponMoveset& m, double holdSeconds) {
    const double t = chargeFraction(m.charge, holdSeconds);
    AttackAction a = m.charged;
    a.damageMultiplier = m.charge.damageAtMin + (m.charge.damageAtFull - m.charge.damageAtMin) * t;
    a.impact = m.charge.impactAtMin + (m.charge.impactAtFull - m.charge.impactAtMin) * t;
    a.hitstop = m.charged.hitstop * (0.6 + 0.4 * t);
    a.cameraShake = m.charged.cameraShake * (0.5 + 0.5 * t);
    return a;
}

bool BreakMeter::addImpact(double impact) {
    if (vulnerable()) return false;  // Ya rota: el impacto no acumula hasta que se recupere
    value_ = std::min(config_.maximum, value_ + std::max(0.0, impact) / std::max(0.01, config_.resistance));
    sinceImpact_ = 0;
    if (value_ >= config_.maximum) {
        vulnerableLeft_ = config_.vulnerableSeconds;
        return true;
    }
    return false;
}

void BreakMeter::tick(double dt) {
    sinceImpact_ += dt;
    if (vulnerableLeft_ > 0) {
        vulnerableLeft_ = std::max(0.0, vulnerableLeft_ - dt);
        if (vulnerableLeft_ == 0) value_ = 0;  // Se recompone con la barra vacía
        return;
    }
    if (sinceImpact_ >= config_.decayDelay) value_ = std::max(0.0, value_ - config_.decayPerSecond * dt);
}

void BreakMeter::consumeVulnerability() {
    vulnerableLeft_ = 0;
    value_ = 0;
}

HitOutcome resolvePlayerHit(const AttackAction& action, const HitContext& ctx, Random& rng, const AttributeConfig& attr) {
    HitOutcome out;
    out.impact = action.impact;
    const bool finisher = ctx.targetVulnerable && ctx.canFinish;
    const double raw = ctx.baseDamage * action.damageMultiplier * ctx.damageMultiplier;
    // Modelo C: remate, contraataque y punto débil son críticos por ejecución; fuera de ellos, crítico estadístico.
    // Nunca ambos en el mismo impacto.
    const CritResult crit = resolveCrit(raw, ctx.statCritChance, finisher || ctx.counter || ctx.weakPoint, rng, attr);
    out.critical = crit.critical;
    out.finisher = finisher;
    out.releases = ctx.targetVulnerable && !ctx.canFinish && !ctx.ownBreak;
    out.counter = ctx.counter && !finisher;
    out.weakPoint = ctx.weakPoint && !finisher;
    out.damage = crit.damage * (out.finisher ? ctx.finisherMultiplier : 1.0);
    out.effectiveDamage = std::min(out.damage, std::max(0.0, ctx.targetHealth));
    return out;
}

} // namespace forge
