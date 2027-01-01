#include "Test.h"

#include "forge/Combat.h"
#include "forge/Weapons.h"
#include "forge/Metrics.h"

#include <cmath>

using namespace forge;

TEST_CASE("El combo de guanteletes avanza y se reinicia tras una pausa") {
    const WeaponMoveset m = gauntletMoveset();
    ComboTracker combo(&m);
    CHECK(combo.nextLight().id == "relampago_uno");
    CHECK(combo.nextLight().id == "relampago_dos");
    combo.tick(0.5);
    CHECK(combo.nextLight().id == "relampago_tres");
    combo.tick(m.comboResetTime + 0.01);
    CHECK(combo.nextLight().id == "relampago_uno");
}

TEST_CASE("El combo Relámpago corre sin parones, hace un silencio y por segundo pega como el anterior") {
    const WeaponMoveset m = gauntletMoveset();
    const auto perSecond = [](const std::vector<AttackAction>& combo, double lastFreeze) {
        double damage = 0, time = lastFreeze;
        for (const AttackAction& a : combo) {
            damage += a.damageMultiplier;
            time += (a.windup + (a.chain >= 0 ? a.chain : a.recovery * 0.3)) * 1.4 + a.hitstop;
        }
        return damage / time;
    };
    CHECK(std::abs(perSecond(m.combo, 0) / perSecond(needleCombo(), 0.03) - 1) < 0.06);
    for (const AttackAction& a : m.combo) CHECK(a.chain > 0 && a.chain < a.recovery);
    // De puño a puño, unos 0,12 s; antes del último, al menos medio segundo.
    for (std::size_t i = 1; i < 3; ++i) CHECK((m.combo[i - 1].chain + m.combo[i].windup) * 1.4 < 0.13);
    CHECK(m.combo.back().windup * 1.4 > 0.5);
    Weapon fast = makeGauntlets();
    fast.speed = 2;
    CHECK(std::abs(applyWeapon(m.combo[0], fast).chain - m.combo[0].chain / 2) < 1e-9);
    CHECK(applyWeapon(needleCombo()[0], fast).chain < 0);
    // Con un clic cada 0,5 s la pose aún espera (la vuelta a la guardia son los últimos 16 fotogramas).
    CHECK(std::abs(applyWeapon(m.combo[0], fast).settle - m.combo[0].settle / 2) < 1e-9);
    for (std::size_t i = 0; i + 1 < m.combo.size(); ++i) {
        const AttackAction& a = m.combo[i];
        CHECK((a.windup + a.recovery + a.settle) * 1.4 - 16 / 60.0 > 0.5);
        CHECK((a.windup + a.recovery + a.settle) * 1.4 < m.comboResetTime * 1.4);
    }
}

TEST_CASE("El combo vuelve a empezar tras el ultimo golpe") {
    const WeaponMoveset m = gauntletMoveset();
    ComboTracker combo(&m);
    for (std::size_t i = 0; i < m.combo.size(); ++i) combo.nextLight();
    CHECK(combo.step() == 0);
}

TEST_CASE("El golpe cargado escala con el tiempo de carga") {
    const WeaponMoveset m = gauntletMoveset();
    CHECK(chargeFraction(m.charge, 0.2) == 0.0);
    const AttackAction low = chargedAction(m, m.charge.minHold + 0.01);
    const AttackAction full = chargedAction(m, 5.0);
    CHECK(full.damageMultiplier > low.damageMultiplier);
    CHECK(std::abs(full.damageMultiplier - m.charge.damageAtFull) < 1e-9);
    CHECK(full.impact > low.impact);
    CHECK(full.powerCoef > full.technicalCoef);  // El cargado entrena sobre todo Fuerza
}

TEST_CASE("La ruptura se llena con impacto y deja vulnerable") {
    BreakMeter b;
    CHECK(!b.addImpact(60));
    CHECK(b.addImpact(50));
    CHECK(b.vulnerable());
    CHECK(!b.addImpact(100));  // Mientras esta rota no acumula
    b.tick(b.config().vulnerableSeconds + 0.1);
    CHECK(!b.vulnerable());
    CHECK(b.value() == 0);
}

TEST_CASE("La ruptura se vacia si no se golpea") {
    BreakMeter b;
    b.addImpact(50);
    b.tick(1.0);
    CHECK(b.value() == 50);  // Aun dentro de la pausa
    b.tick(1.0);
    CHECK(b.value() < 50);
}

TEST_CASE("Los enemigos resistentes rompen mas despacio") {
    BreakConfig elite;
    elite.resistance = 2.0;
    BreakMeter normal;
    BreakMeter tough(elite);
    normal.addImpact(40);
    tough.addImpact(40);
    CHECK(tough.value() == normal.value() / 2);
}

TEST_CASE("El remate es critico por ejecucion y no se acumula con el estadistico") {
    Random rng(3);
    const AttackAction punch = needleCombo()[0];
    HitContext ctx;
    ctx.baseDamage = 100;
    ctx.statCritChance = 1.0;  // Siempre critico estadistico
    ctx.targetVulnerable = true;
    const HitOutcome finisher = resolvePlayerHit(punch, ctx, rng);
    CHECK(finisher.finisher && finisher.critical);
    // 100 * 0,8 * 1,5 (un solo critico) * 1,4 (remate)
    CHECK(std::abs(finisher.damage - 100 * 0.8 * 1.5 * 1.4) < 1e-9);
}

TEST_CASE("El dano efectivo no cuenta lo que sobra de la vida del enemigo") {
    Random rng(3);
    HitContext ctx;
    ctx.baseDamage = 100;
    ctx.statCritChance = 0;
    ctx.targetHealth = 30;
    const HitOutcome out = resolvePlayerHit(needleCombo()[0], ctx, rng);
    CHECK(out.damage == 80);
    CHECK(out.effectiveDamage == 30);
}

TEST_CASE("Las metricas se exportan a CSV y JSON") {
    MetricsLog log;
    log.setSessionInfo("0.3.0", "x1");
    MetricEvent& e = log.add(1.5, "golpe");
    e.tags.push_back({"accion", "gancho"});
    e.values.push_back({"dano", 42});
    e.values.push_back({"impacto", 20});
    log.add(2.0, "esquiva");
    CHECK(log.count("golpe") == 1);
    CHECK(log.sum("golpe", "dano") == 42);
    const std::string csv = log.toCsv();
    CHECK(csv.find("1.5,golpe,accion=gancho,dano,42") != std::string::npos);
    const std::string json = log.toJson();
    CHECK(json.find("\"tipo\":\"golpe\",\"accion\":\"gancho\",\"dano\":42") != std::string::npos);
    log.setEnabled(false);
    log.add(3.0, "golpe");
    CHECK(log.count("golpe") == 1);
}

TEST_CASE("Solo remata el combo: una habilidad saca al enemigo de la ruptura sin daño extra") {
    const AttackAction a = gauntletMoveset().combo[0];
    const auto roll = [&](bool broken, bool canFinish, bool own) {
        Random rng(5);
        HitContext ctx;
        ctx.baseDamage = 100;
        ctx.targetVulnerable = broken;
        ctx.canFinish = canFinish;
        ctx.ownBreak = own;
        return resolvePlayerHit(a, ctx, rng);
    };
    const HitOutcome combo = roll(true, true, false), ability = roll(true, false, false), fresh = roll(false, false, false);
    CHECK(combo.finisher && !combo.releases && combo.critical);
    CHECK(!ability.finisher && ability.releases && !ability.critical);
    CHECK(ability.damage == fresh.damage && combo.damage > ability.damage);  // Lo mismo que a un enemigo entero
    CHECK(!fresh.releases);
    // Los golpes siguientes de la habilidad que lo ha roto ni rematan ni le quitan el aturdimiento.
    const HitOutcome same = roll(true, false, true);
    CHECK(!same.finisher && !same.releases);
}

TEST_CASE("Combo: deshacer el último golpe pedido repite el mismo") {
    const WeaponMoveset m = gauntletMoveset();
    ComboTracker combo;
    combo.setMoveset(&m);
    const std::string first = combo.nextLight().id;
    combo.undo();
    CHECK(combo.step() == 0 && combo.nextLight().id == first);
    for (std::size_t i = 1; i < m.combo.size(); ++i) combo.nextLight();
    CHECK(combo.step() == 0);
    combo.undo();
    CHECK(combo.nextLight().id == m.combo.back().id);
}
