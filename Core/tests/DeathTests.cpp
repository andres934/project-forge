#include "Test.h"

#include "forge/Death.h"

using namespace forge;

TEST_CASE("Muerte: lo recogido en la salida queda en una bolsa donde se murió") {
    Expedition e;
    e.collect("cobre", 3);
    e.collect("estano", 2);
    e.collect("cobre", 1);
    const DeathReport r = e.die({100, 200, 0});
    CHECK(r.bagCreated);
    CHECK(r.bagMaterials == 6);
    CHECK(r.respawn == RespawnPlace::SafePoint);
    CHECK(e.unsecuredCount() == 0);
    CHECK(e.bag().has_value());
    CHECK(e.bag()->location.y == 200);
    CHECK(e.bag()->timeLeft == 24.0 * 3600.0);
}

TEST_CASE("Muerte: lo asegurado en un punto seguro no se pierde") {
    Expedition e;
    e.collect("cobre", 4);
    CHECK(e.secure() == 4);
    e.collect("estano", 1);
    const DeathReport r = e.die({});
    CHECK(r.bagMaterials == 1);
    CHECK(totalCount(e.secured()) == 4);
}

TEST_CASE("Muerte: sin nada encima no hay bolsa") {
    Expedition e;
    const DeathReport r = e.die({});
    CHECK(!r.bagCreated);
    CHECK(!e.bag().has_value());
}

TEST_CASE("Muerte: recuperar la bolsa devuelve los materiales, todavía sin asegurar") {
    Expedition e;
    e.collect("cobre", 5);
    e.die({});
    CHECK(e.recoverBag() == 5);
    CHECK(!e.bag().has_value());
    CHECK(e.unsecuredCount() == 5);
}

TEST_CASE("Muerte: volver a morir antes de recuperarla reemplaza la bolsa y la primera se pierde") {
    Expedition e;
    e.collect("cobre", 5);
    e.die({1, 0, 0});
    e.collect("estano", 2);
    const DeathReport r = e.die({2, 0, 0});
    CHECK(r.previousBagLost);
    CHECK(r.previousBagMaterials == 5);
    CHECK(e.bag()->total() == 2);
    CHECK(e.bag()->location.x == 2);
}

TEST_CASE("Muerte: la bolsa dura 24 horas de juego jugado") {
    Expedition e;
    e.collect("cobre", 1);
    e.die({});
    CHECK(!e.tick(23.0 * 3600.0));
    CHECK(e.bag().has_value());
    CHECK(e.tick(1.0 * 3600.0));
    CHECK(!e.bag().has_value());
}

TEST_CASE("Mazmorra: tres intentos; se reaparece en la entrada y luego en la puerta del jefe") {
    Expedition e;
    e.enterDungeon();
    CHECK(e.attemptsLeft() == 3);
    e.collect("lingote", 2);
    DeathReport r = e.die({});
    CHECK(r.respawn == RespawnPlace::DungeonEntry);
    CHECK(r.attemptsLeft == 2);
    CHECK(r.bagCreated);
    CHECK(e.bag()->inDungeon);
    CHECK(e.inDungeon());
    e.reachBossDoor();
    r = e.die({});
    CHECK(r.respawn == RespawnPlace::BossDoor);
    CHECK(r.bossResets);
    CHECK(r.attemptsLeft == 1);
}

TEST_CASE("Mazmorra: a la tercera muerte se pierde lo de dentro y se sale; la bolsa de fuera sigue") {
    Expedition e;
    e.collect("cobre", 3);
    e.die({});  // Bolsa en el mundo abierto
    e.enterDungeon();
    e.die({});  // Sin nada encima: no hay bolsa nueva, pero la anterior se reemplaza
    CHECK(!e.bag().has_value());

    Expedition f;
    f.collect("cobre", 3);
    f.die({});
    f.enterDungeon();
    f.collect("gema", 1);
    f.die({});
    f.collect("gema", 2);
    f.die({});
    f.collect("gema", 4);
    const DeathReport r = f.die({});
    CHECK(r.expelled);
    CHECK(r.dungeonLootLost == 4 + 2);  // Lo que llevaba y la bolsa de dentro
    CHECK(!f.inDungeon());
    CHECK(r.respawn == RespawnPlace::SafePoint);
    CHECK(f.unsecuredCount() == 0);
}

TEST_CASE("Mazmorra: el botón de salida asegura el botín; la bolsa de dentro desaparece con ella") {
    Expedition e;
    e.enterDungeon();
    e.collect("gema", 2);
    e.die({});
    e.collect("lingote", 3);
    const DungeonExitReport x = e.exitDungeon();
    CHECK(x.securedLoot == 3);
    CHECK(x.bagLostWithDungeon == 2);
    CHECK(!e.inDungeon());
    CHECK(totalCount(e.secured()) == 3);
}

TEST_CASE("Mazmorra: dentro no hay puntos seguros") {
    Expedition e;
    e.enterDungeon();
    e.collect("gema", 2);
    CHECK(e.secure() == 0);
    CHECK(e.unsecuredCount() == 2);
}
