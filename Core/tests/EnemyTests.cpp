#include "Test.h"

#include "forge/Enemy.h"

#include <cmath>

using namespace forge;

namespace {

EnemyPerception near(double distance) {
    EnemyPerception p;
    p.distance = distance;
    p.seen = true;
    p.distanceHome = 500;
    return p;
}

EnemyPerception nothing(double home = 500) {
    EnemyPerception p;
    p.distance = 5000;
    p.distanceHome = home;
    return p;
}

// Avanza el cerebro en pasos pequeños y devuelve la última orden.
EnemyCommand run(EnemyBrain& b, double seconds, const EnemyPerception& p, bool token, int* strikes = nullptr) {
    EnemyCommand last;
    for (double t = 0; t < seconds; t += 0.05) {
        last = b.tick(0.05, p, token);
        if (strikes && last.strike) ++*strikes;
    }
    return last;
}

} // namespace

// ---- Director de combate ----

TEST_CASE("Director: no concede más fichas que su capacidad") {
    AttackDirector d(2);
    d.request(1);
    d.request(2);
    d.request(3);
    d.update();
    CHECK(d.holds(1));
    CHECK(d.holds(2));
    CHECK(!d.holds(3));
    CHECK(d.waiting(3));
    CHECK(d.inUse() == 2);
}

TEST_CASE("Director: al devolver una ficha la recibe el que más espera") {
    AttackDirector d(1);
    d.request(1);
    d.request(2);
    d.request(3);
    d.release(1);
    d.update();
    CHECK(d.holds(2));
    CHECK(!d.holds(3));
    d.release(2);
    d.update();
    CHECK(d.holds(3));
}

TEST_CASE("Director: pedir dos veces no duplica y un élite que cuesta 2 no pierde su turno") {
    AttackDirector d(2);
    d.request(1);
    d.request(1);
    CHECK(d.inUse() == 1);
    d.request(9, 2);  // Élite: no cabe todavía
    d.request(3);     // Llega después: no se le cuela
    d.update();
    CHECK(!d.holds(9));
    CHECK(!d.holds(3));
    d.release(1);
    d.update();
    CHECK(d.holds(9));
    CHECK(d.inUse() == 2);
}

TEST_CASE("Director: un enemigo que cuesta más que la capacidad ataca cuando no ataca nadie") {
    AttackDirector d(2);
    d.request(7, 3);
    d.update();
    CHECK(d.holds(7));
}

// ---- Cerebro del enemigo ----

TEST_CASE("Enemigo: detecta, reacciona y persigue hasta su radio de combate") {
    EnemyBrain b;
    EnemyCommand c = b.tick(0.05, near(1000), false);
    CHECK(b.mode() == EnemyMode::Alert);
    CHECK(c.justAlerted);
    c = run(b, 0.6, near(1000), false);
    CHECK(b.mode() == EnemyMode::Chase);
    CHECK(c.move == EnemyMove::Approach);
    CHECK(c.wantsToken);
    c = run(b, 0.1, near(400), false);
    CHECK(b.mode() == EnemyMode::Circle);
    CHECK(c.move == EnemyMove::Circle);
}

TEST_CASE("Enemigo: sin ficha rodea y no ataca nunca") {
    EnemyBrain b;
    run(b, 1.0, near(150), false);
    int strikes = 0;
    run(b, 10.0, near(150), false, &strikes);
    CHECK(strikes == 0);
    CHECK(b.mode() == EnemyMode::Circle);
}

TEST_CASE("Enemigo: con ficha se acerca, avisa y golpea; luego suelta la ficha") {
    EnemyConfig cfg;
    cfg.combos = {"RN"};
    EnemyBrain b(cfg);
    run(b, 1.0, near(400), false);
    EnemyCommand c = b.tick(0.05, near(400), true);
    CHECK(c.move == EnemyMove::Engage);
    c = b.tick(0.05, near(150), true);
    CHECK(b.mode() == EnemyMode::Attack);
    CHECK(b.telegraphing());
    CHECK(b.currentKind() == 'R');
    int strikes = 0;
    bool released = false;
    for (int i = 0; i < 60; ++i) {
        c = b.tick(0.05, near(150), true);
        if (c.strike) {
            ++strikes;
            CHECK(c.strikeSpec.damage > 0);
        }
        if (!c.wantsToken) {
            released = true;
            break;
        }
    }
    CHECK(strikes == 2);
    CHECK(released);
    CHECK(b.mode() == EnemyMode::Recover);
}

TEST_CASE("Enemigo: el imparable sale marcado como imparable") {
    EnemyConfig cfg;
    cfg.combos = {"I"};
    EnemyBrain b(cfg);
    run(b, 1.0, near(150), false);
    b.tick(0.05, near(150), true);
    CHECK(b.currentKind() == 'I');
    EnemyCommand c;
    for (int i = 0; i < 40 && !c.strike; ++i) c = b.tick(0.05, near(150), true);
    CHECK(c.strike);
    CHECK(c.strikeSpec.unblockable);
}

TEST_CASE("Enemigo: con ficha pero sin llegar a tiempo, la devuelve") {
    EnemyConfig cfg;
    cfg.approachTimeout = 1.0;
    EnemyBrain b(cfg);
    run(b, 1.0, near(400), false);
    bool gaveUp = false;
    for (int i = 0; i < 40; ++i) {
        if (!b.tick(0.05, near(400), true).wantsToken) gaveUp = true;
    }
    CHECK(gaveUp);
}

TEST_CASE("Enemigo: un golpe fuerte lo tambalea e interrumpe su aviso; un imparable no") {
    EnemyConfig cfg;
    cfg.stability = 25;
    cfg.combos = {"N"};
    EnemyBrain b(cfg);
    run(b, 1.0, near(150), false);
    b.tick(0.05, near(150), true);
    CHECK(b.telegraphing());
    EnemyHitReaction r = b.receiveHit(5, 30, false);
    CHECK(r.staggered);
    CHECK(b.mode() == EnemyMode::Staggered);
    // Inmune al tambaleo justo después.
    r = b.receiveHit(5, 30, false);
    CHECK(!r.staggered);

    EnemyConfig cfgI = cfg;
    cfgI.combos = {"I"};
    EnemyBrain bi(cfgI);
    run(bi, 1.0, near(150), false);
    bi.tick(0.05, near(150), true);
    r = bi.receiveHit(5, 80, false);
    CHECK(!r.staggered);
    CHECK(bi.mode() == EnemyMode::Attack);
}

TEST_CASE("Enemigo: los golpes débiles no lo tambalean") {
    EnemyConfig cfg;
    cfg.stability = 25;
    EnemyBrain b(cfg);
    run(b, 1.0, near(400), false);
    const EnemyHitReaction r = b.receiveHit(5, 12, false);
    CHECK(!r.staggered);
}

TEST_CASE("Enemigo: ruptura llena lo deja vulnerable y sin atacar; el remate la consume") {
    EnemyConfig cfg;
    cfg.breakConfig.maximum = 50;
    cfg.breakConfig.vulnerableSeconds = 2;
    EnemyBrain b(cfg);
    run(b, 1.0, near(150), false);
    const EnemyHitReaction r = b.receiveHit(5, 60, false);
    CHECK(r.brokeGuard);
    CHECK(b.mode() == EnemyMode::Broken);
    int strikes = 0;
    run(b, 1.0, near(150), true, &strikes);
    CHECK(strikes == 0);
    b.receiveHit(20, 0, true);
    CHECK(!b.breakMeter().vulnerable());
    b.tick(0.05, near(150), false);
    CHECK(b.mode() != EnemyMode::Broken);
}

TEST_CASE("Enemigo: el parry lo descoloca y llena la ruptura") {
    EnemyConfig cfg;
    cfg.breakConfig.maximum = 200;
    EnemyBrain b(cfg);
    run(b, 1.0, near(150), false);
    b.receiveParry(120);
    CHECK(b.mode() == EnemyMode::Staggered);
    CHECK(std::abs(b.breakMeter().value() - 120) < 1e-9);
    b.receiveParry(120);
    CHECK(b.mode() == EnemyMode::Broken);
}

TEST_CASE("Enemigo: muere al quedarse sin vida y ya no hace nada") {
    EnemyBrain b;
    run(b, 1.0, near(150), false);
    const EnemyHitReaction r = b.receiveHit(1000, 10, false);
    CHECK(r.died);
    CHECK(std::abs(r.damage - 120) < 1e-9);
    CHECK(!b.alive());
    const EnemyCommand c = b.tick(0.05, near(150), true);
    CHECK(!c.strike);
    CHECK(!c.wantsToken);
    b.reset();
    CHECK(b.alive());
    CHECK(b.health() == b.maxHealth());
}

TEST_CASE("Enemigo: si deja de ver y oír al jugador vuelve a su puesto y se cura poco a poco") {
    EnemyConfig cfg;
    cfg.loseTime = 3;
    cfg.outOfCombatDelay = 5;
    EnemyBrain b(cfg);
    run(b, 1.0, near(400), false);
    b.receiveHit(60, 5, false);
    run(b, 2.0, nothing(), false);
    CHECK(b.mode() != EnemyMode::Return);  // Aún lo busca
    run(b, 1.5, nothing(), false);
    CHECK(b.mode() == EnemyMode::Return);
    const double before = b.health();
    CHECK(before < b.maxHealth());
    run(b, 1.0, nothing(), false);
    CHECK(b.health() < b.maxHealth());  // Nada de curación instantánea
    run(b, 5.0, nothing(), false);
    CHECK(b.health() > before);  // Fuera de combate se recupera
    run(b, 0.1, nothing(50), false);
    CHECK(b.mode() == EnemyMode::Idle);
}

TEST_CASE("Enemigo: si el jugador muere deja de pelear") {
    EnemyBrain b;
    run(b, 1.0, near(150), false);
    EnemyPerception dead = near(150);
    dead.targetValid = false;
    const EnemyCommand c = b.tick(0.05, dead, true);
    CHECK(b.mode() == EnemyMode::Return);
    CHECK(!c.wantsToken);
}

TEST_CASE("Enemigo: un aviso de un aliado lo pone en alerta sin propagarse otra vez") {
    EnemyBrain b;
    b.alert();
    CHECK(b.mode() == EnemyMode::Alert);
    const EnemyCommand c = b.tick(0.05, nothing(), false);
    CHECK(!c.justAlerted);
}

TEST_CASE("Enemigo: si le pegan estando tranquilo avisa a los aliados") {
    EnemyBrain b;
    b.receiveHit(5, 5, false);
    CHECK(b.mode() == EnemyMode::Alert);
    const EnemyCommand c = b.tick(0.05, near(300), false);
    CHECK(c.justAlerted);
}

TEST_CASE("Enemigo: una habilidad lo saca de la ruptura sin rematarlo") {
    EnemyConfig c;
    c.maxHealth = 1000;
    EnemyBrain b(c, 1);
    b.receiveHit(1, 1e6, false);
    CHECK(b.breakMeter().vulnerable());
    b.receiveHit(1, 30, false, true);
    CHECK(!b.breakMeter().vulnerable());
}

TEST_CASE("Enemigo: el peso decide cuánto lo mueve un golpe") {
    EnemyConfig c;
    EnemyKnock last{1e9, 1e9};
    for (const double weight : {0.7, 1.0, 1.8, 2.5}) {
        c.weight = weight;
        EnemyBrain b(c, 1);
        const EnemyKnock k = b.receiveKnock(420, 260, true);
        CHECK(k.push < last.push && k.push > 0 && k.lift <= last.lift);
        CHECK(b.airborne() == (k.lift > 0));
        last = k;
    }
    CHECK(last.lift == 0);  // Al bruto un remate no lo levanta del suelo…
    EnemyBrain heavy(c, 1);
    CHECK(heavy.receiveKnock(0, 750).lift > 0);  // …pero una patada que lanza, un poco sí
}

TEST_CASE("Enemigo: en el aire no ataca y al caer tarda en recomponerse") {
    EnemyConfig c;
    c.combos = {"N"};
    EnemyPerception p;
    p.targetValid = p.seen = true;
    p.distance = 100;
    for (const bool knockdown : {false, true}) {
        EnemyBrain b(c, 1);
        for (int i = 0; i < 600 && !b.telegraphing(); ++i) b.tick(1.0 / 60, p, true);
        CHECK(b.telegraphing());
        b.receiveKnock(0, 400, knockdown);
        CHECK(b.airborne() && !b.telegraphing() && b.knockedDown() == knockdown);
        for (int i = 0; i < 60; ++i) CHECK(!b.tick(1.0 / 60, p, true).strike && !b.telegraphing());
        b.land();
        CHECK(!b.airborne() && b.grounded());
        double down = 0;
        while (b.grounded() && down < 5) b.tick(1.0 / 60, p, true), down += 1.0 / 60;
        CHECK(std::abs(down - (knockdown ? c.knockdownSeconds : c.landSeconds)) < 0.05);
        for (int i = 0; i < 600 && !b.telegraphing(); ++i) b.tick(1.0 / 60, p, true);
        CHECK(b.telegraphing());  // Vuelve a la pelea
    }
    // Sin aviso de aterrizaje tampoco se queda colgado.
    EnemyBrain lost(c, 1);
    lost.receiveKnock(0, 400);
    for (int i = 0; i < 400; ++i) lost.tick(1.0 / 60, p, true);
    CHECK(!lost.airborne() && !lost.grounded());
}

TEST_CASE("Enemigo: un ataque imparable no se corta lanzándolo") {
    EnemyConfig c;
    c.combos = {"I"};
    EnemyBrain b(c, 1);
    EnemyPerception p;
    p.targetValid = p.seen = true;
    p.distance = 100;
    for (int i = 0; i < 600 && !b.telegraphing(); ++i) b.tick(1.0 / 60, p, true);
    CHECK(b.telegraphing());
    const EnemyKnock k = b.receiveKnock(900, 750);
    CHECK(k.push == 0 && k.lift == 0 && b.telegraphing() && !b.airborne());
}
