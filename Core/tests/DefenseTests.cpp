#include "Test.h"

#include "forge/Combat.h"
#include "forge/Defense.h"
#include "forge/Experience.h"

#include <cmath>

using namespace forge;

namespace {

struct Rig {
    DefenseState def;
    Stamina stamina{100, 25};
    Progression prog{defaultProgressionConfig()};
    WeaponProfile guard;  // Estabilidad 0,6 (guanteletes)

    DefenseOutcome hit(const IncomingAttack& a) { return def.resolve(a, stamina, prog, 0.0, guard); }
};

double xpFor(const DefenseOutcome& o, Skill s) {
    double total = 0;
    for (const XpAward& a : o.xp) {
        if (a.skill == s) total += a.amount;
    }
    return total;
}

IncomingAttack attack(double damage = 20, double impact = 20) {
    IncomingAttack a;
    a.damage = damage;
    a.impact = impact;
    return a;
}

} // namespace

TEST_CASE("Sin defensa el golpe entra entero y da Vitalidad") {
    Rig r;
    const DefenseOutcome o = r.hit(attack());
    CHECK(o.result == DefenseResult::Hit);
    CHECK(std::abs(o.hit.taken - 20) < 1e-9);
    CHECK(xpFor(o, Skill::Vitality) > 0);
    CHECK(!o.staggered);  // Impacto 20 < estabilidad 35
}

TEST_CASE("Un golpe con mucho impacto hace tambalearse") {
    Rig r;
    CHECK(r.hit(attack(20, 60)).staggered);
}

TEST_CASE("Mantener el bloqueo mitiga segun la estabilidad y gasta estamina") {
    Rig r;
    r.def.pressBlock();
    r.def.tick(0.5, false);  // Fuera de la ventana perfecta
    const DefenseOutcome o = r.hit(attack(20));
    CHECK(o.result == DefenseResult::Blocked);
    CHECK(std::abs(o.hit.taken - 20 * 0.4) < 1e-9);
    CHECK(r.stamina.current() < 100);
    CHECK(xpFor(o, Skill::Defence) > 0);
    CHECK(xpFor(o, Skill::Vitality) > 0);
}

TEST_CASE("El toque sincronizado es bloqueo perfecto: todo mitigado y menos estamina") {
    Rig normal;
    normal.def.pressBlock();
    normal.def.tick(0.5, false);
    normal.hit(attack(40));
    const double normalCost = 100 - normal.stamina.current();

    Rig r;
    r.def.pressBlock();
    r.def.releaseBlock();  // Un toque basta
    r.def.tick(0.1, false);
    const DefenseOutcome o = r.hit(attack(40));
    CHECK(o.result == DefenseResult::PerfectBlock);
    CHECK(o.hit.taken == 0);
    CHECK(100 - r.stamina.current() < normalCost);
    CHECK(o.enemyBreakImpact == 0);  // La ruptura queda para el parry
    CHECK(xpFor(o, Skill::Vitality) == 0);
    CHECK(xpFor(o, Skill::Defence) > 0);
}

TEST_CASE("Machacar el boton de bloqueo no da bloqueos perfectos") {
    Rig r;
    r.def.pressBlock();
    r.def.tick(0.1, false);
    r.def.pressBlock();  // Segundo toque demasiado seguido
    r.def.tick(0.05, false);
    CHECK(r.hit(attack()).result == DefenseResult::Blocked);
}

TEST_CASE("El parry desvia, llena la ruptura enemiga y abre el contraataque") {
    Rig r;
    CHECK(r.def.pressParry());
    r.def.tick(0.1, false);
    const DefenseOutcome o = r.hit(attack(30));
    CHECK(o.result == DefenseResult::Parried);
    CHECK(o.hit.taken == 0);
    CHECK(o.enemyBreakImpact > 0);
    CHECK(r.def.counterReady());
    CHECK(r.def.consumeCounter());
    CHECK(!r.def.counterReady());
    // Coeficiente de parry (2) mayor que el de bloqueo perfecto (1,5)
    Rig p;
    p.def.pressBlock();
    p.def.tick(0.1, false);
    CHECK(xpFor(o, Skill::Defence) > xpFor(p.hit(attack(30)), Skill::Defence));
}

TEST_CASE("Un parry al aire deja una recuperacion sin defensa") {
    Rig r;
    CHECK(r.def.pressParry());
    r.def.tick(r.def.config().parryWindow + 0.01, false);
    CHECK(r.def.takeParryFailed());
    CHECK(!r.def.canDefend());
    CHECK(!r.def.pressParry());
    r.def.pressBlock();
    CHECK(r.hit(attack()).result == DefenseResult::Hit);
    r.def.tick(r.def.config().parryFailRecovery, false);
    CHECK(r.def.canDefend());
}

TEST_CASE("Los imparables no se bloquean ni se desvian") {
    Rig r;
    IncomingAttack a = attack(30, 10);
    a.unblockable = true;
    r.def.pressParry();
    r.def.pressBlock();
    const DefenseOutcome o = r.hit(a);
    CHECK(o.result == DefenseResult::Hit);
    CHECK(std::abs(o.hit.taken - 30) < 1e-9);
    CHECK(o.staggered);  // Ignoran el umbral de estabilidad
}

TEST_CASE("Los imparables se esquivan; la esquiva tardia es perfecta y abre contraataque") {
    Rig r;
    IncomingAttack a = attack(30);
    a.unblockable = true;
    r.def.startDodge(true);
    r.def.tick(0.05, true);
    const DefenseOutcome o = r.hit(a);
    CHECK(o.result == DefenseResult::PerfectDodge);
    CHECK(xpFor(o, Skill::Agility) > 0);
    CHECK(r.def.counterReady());

    Rig early;
    early.def.startDodge(true);
    early.def.tick(0.18, true);
    const DefenseOutcome e = early.hit(a);
    CHECK(e.result == DefenseResult::Dodged);
    CHECK(xpFor(e, Skill::Agility) < xpFor(o, Skill::Agility));
    CHECK(!early.def.counterReady());
}

TEST_CASE("Solo la esquiva perfecta marca el contraataque de acercamiento") {
    Rig r;
    r.def.startDodge(true);
    r.def.tick(0.05, true);
    r.hit(attack());
    CHECK(r.def.counterFromDodge());
    Rig p;
    p.def.pressParry();
    p.def.tick(0.05, false);
    p.hit(attack());
    CHECK(p.def.counterReady() && !p.def.counterFromDodge());
    CHECK(gauntletMoveset().counter.gapClose > 0);
}

TEST_CASE("Un golpe al aire solo da Agilidad si el jugador esquivo") {
    Rig r;
    IncomingAttack a = attack();
    a.inReach = false;
    CHECK(r.hit(a).result == DefenseResult::Missed);
    CHECK(r.hit(a).xp.empty());
    r.def.startDodge(false);
    r.def.tick(0.3, false);
    const DefenseOutcome o = r.hit(a);
    CHECK(o.result == DefenseResult::Dodged);
    CHECK(xpFor(o, Skill::Agility) > 0);
}

TEST_CASE("Agotar la estamina bloqueando rompe la guardia") {
    Rig r;
    r.stamina = Stamina(10, 25);
    r.def.pressBlock();
    r.def.tick(0.5, false);
    const DefenseOutcome o = r.hit(attack(100));
    CHECK(o.guardBroken);
    CHECK(r.stamina.exhausted());
    CHECK(o.hit.taken > 100 * 0.4);  // Solo se bloqueó la parte cubierta
    CHECK(!r.def.canDefend());
    CHECK(!r.def.blocking());
    r.def.tick(r.def.config().guardBreakSeconds + 0.01, false);
    CHECK(r.def.canDefend());
}

TEST_CASE("El contraataque es critico por ejecucion y no remate") {
    Random rng(5);
    HitContext ctx;
    ctx.baseDamage = 100;
    ctx.statCritChance = 0;
    ctx.counter = true;
    const HitOutcome o = resolvePlayerHit(needleCombo()[0], ctx, rng);
    CHECK(o.critical && o.counter && !o.finisher);
    CHECK(std::abs(o.damage - 100 * 0.8 * 1.5) < 1e-9);
}

TEST_CASE("Contraataque pulsado en el último momento: la ventana espera al puño, pero no se abre sola") {
    Rig r;
    r.def.holdCounter(1);
    CHECK(!r.def.counterReady());
    CHECK(r.def.pressParry());
    r.def.tick(0.1, false);
    r.hit(attack(30));
    r.def.tick(0.98, false);
    CHECK(r.def.counterReady());
    r.def.holdCounter(0.5);
    r.def.tick(0.3, false);
    CHECK(r.def.counterReady());
    CHECK(r.def.consumeCounter());
    CHECK(!r.def.counterReady());
}
