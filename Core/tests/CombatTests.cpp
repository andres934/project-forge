#include "Test.h"

#include "forge/Combat.h"
#include "forge/Metrics.h"

#include <cmath>

using namespace forge;

TEST_CASE("El combo de guanteletes avanza y se reinicia tras una pausa") {
    const WeaponMoveset m = gauntletMoveset();
    ComboTracker combo(&m);
    CHECK(combo.nextLight().id == "punetazo_rapido");
    CHECK(combo.nextLight().id == "directo_al_cuerpo");
    combo.tick(0.5);
    CHECK(combo.nextLight().id == "gancho");
    combo.tick(m.comboResetTime + 0.01);
    CHECK(combo.nextLight().id == "punetazo_rapido");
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
    const AttackAction punch = gauntletMoveset().combo[0];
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
    const HitOutcome out = resolvePlayerHit(gauntletMoveset().combo[0], ctx, rng);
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
