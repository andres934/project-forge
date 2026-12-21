// Plantel del hito 8: temperamentos, tiradores, cargas, élites, campamentos y botín.
#include "Test.h"

#include "forge/Camp.h"
#include "forge/Enemy.h"
#include "forge/Loot.h"

using namespace forge;

namespace {

EnemyPerception at(double distance, double targetFromHome = 500) {
    EnemyPerception p;
    p.distance = distance;
    p.seen = true;
    p.distanceHome = 0;
    p.targetDistanceHome = targetFromHome;
    return p;
}

EnemyCommand run(EnemyBrain& b, double seconds, const EnemyPerception& p, bool token, int* strikes = nullptr) {
    EnemyCommand last;
    for (double t = 0; t < seconds; t += 0.05) {
        last = b.tick(0.05, p, token);
        if (strikes && last.strike) ++*strikes;
    }
    return last;
}

} // namespace

// ---- Temperamentos ----

TEST_CASE("Territorial: ignora al jugador fuera de su terreno y lo ataca dentro") {
    EnemyConfig cfg;
    cfg.temperament = Temperament::Territorial;
    cfg.territoryRadius = 1000;
    EnemyBrain b(cfg);
    run(b, 1.0, at(800, 1500), false);
    CHECK(b.mode() == EnemyMode::Idle);
    run(b, 0.1, at(800, 700), false);
    CHECK(b.mode() == EnemyMode::Alert);
}

TEST_CASE("Territorial: deja de perseguir cuando el jugador sale lejos de su terreno") {
    EnemyConfig cfg;
    cfg.temperament = Temperament::Territorial;
    cfg.territoryRadius = 1000;
    cfg.territoryLeash = 1.4;
    cfg.loseTime = 1.0;
    EnemyBrain b(cfg);
    run(b, 1.0, at(600, 600), false);
    CHECK(b.inCombat());
    run(b, 0.5, at(600, 1300), false);  // Dentro del margen: sigue
    CHECK(b.inCombat());
    EnemyPerception away = at(900, 1600);
    away.distanceHome = 800;  // Lo ha seguido lejos de su puesto
    run(b, 1.5, away, false);  // Fuera: lo da por perdido
    CHECK(b.mode() == EnemyMode::Return);
}

TEST_CASE("Territorial: si le pegas fuera de su terreno, se defiende igual") {
    EnemyConfig cfg;
    cfg.temperament = Temperament::Territorial;
    cfg.territoryRadius = 500;
    EnemyBrain b(cfg);
    b.receiveHit(5, 5, false);
    CHECK(b.inCombat());
}

TEST_CASE("Huidizo: al ver al jugador o recibir un golpe huye y nunca ataca") {
    EnemyConfig cfg;
    cfg.temperament = Temperament::Skittish;
    cfg.fleeSeconds = 2.0;
    EnemyBrain b(cfg);
    int strikes = 0;
    EnemyCommand c = run(b, 2.0, at(300), true, &strikes);
    CHECK(b.mode() == EnemyMode::Flee);
    CHECK(c.move == EnemyMove::Flee);
    CHECK(!c.wantsToken);
    CHECK(strikes == 0);
    // Deja de verlo: sigue huyendo un poco y luego vuelve tranquilo.
    EnemyPerception gone;
    gone.distance = 5000;
    gone.distanceHome = 3000;
    run(b, 1.0, gone, false);
    CHECK(b.mode() == EnemyMode::Flee);
    run(b, 1.5, gone, false);
    CHECK(b.mode() == EnemyMode::Return);

    EnemyBrain hit(cfg);
    const EnemyHitReaction r = hit.receiveHit(10, 50, false);
    CHECK(!r.staggered);
    CHECK(hit.mode() == EnemyMode::Flee);
}

// ---- Tirador ----

TEST_CASE("Tirador: lanza desde lejos y sus golpes salen como proyectiles") {
    EnemyConfig cfg;
    cfg.ranged = true;
    cfg.attackRange = 1600;
    cfg.engageRange = 1200;
    cfg.retreatRange = 500;
    cfg.combos = {"N"};
    EnemyBrain b(cfg);
    run(b, 1.0, at(1200), false);
    b.tick(0.05, at(1200), true);
    CHECK(b.mode() == EnemyMode::Attack);
    EnemyCommand c;
    for (int i = 0; i < 40 && !c.strike; ++i) c = b.tick(0.05, at(1200), true);
    CHECK(c.strike);
    CHECK(c.strikeSpec.ranged);
}

TEST_CASE("Tirador: si el jugador se le echa encima retrocede en vez de lanzar") {
    EnemyConfig cfg;
    cfg.ranged = true;
    cfg.attackRange = 1600;
    cfg.engageRange = 1200;
    cfg.retreatRange = 500;
    EnemyBrain b(cfg);
    run(b, 1.0, at(1200), false);
    const EnemyCommand c = b.tick(0.05, at(300), true);
    CHECK(c.move == EnemyMove::Retreat);
    CHECK(b.mode() != EnemyMode::Attack);
}

// ---- Carga ----

TEST_CASE("Carga: aviso, embestida imparable durante chargeSeconds y luego recuperación") {
    EnemyConfig cfg;
    cfg.combos = {"C"};
    cfg.attackRange = 900;
    cfg.charge = {0.6, 30, 70};
    cfg.chargeSeconds = 0.8;
    EnemyBrain b(cfg);
    run(b, 1.0, at(800), false);
    b.tick(0.05, at(800), true);
    CHECK(b.currentKind() == 'C');
    EnemyCommand c;
    for (int i = 0; i < 40 && !c.strike; ++i) c = b.tick(0.05, at(800), true);
    CHECK(c.strike);
    CHECK(c.strikeSpec.charge);
    CHECK(c.strikeSpec.unblockable);
    CHECK(c.move == EnemyMove::Charge);
    CHECK(b.charging());
    // Durante la embestida un golpe fuerte no la para.
    const EnemyHitReaction r = b.receiveHit(5, 60, false);
    CHECK(!r.staggered);
    c = run(b, 0.6, at(300), true);
    CHECK(c.move == EnemyMove::Charge);
    run(b, 0.6, at(300), true);
    CHECK(!b.charging());
}

// ---- Élites ----

TEST_CASE("Élite: más vida, ruptura más grande, más fichas y más nivel") {
    EnemyConfig base;
    base.maxHealth = 100;
    base.breakConfig.maximum = 80;
    base.level = 3;
    EliteConfig e;
    const EnemyConfig c = makeElite(base, {}, e);
    CHECK(c.maxHealth == 100 * e.healthMultiplier);
    CHECK(c.breakConfig.maximum == 80 * e.breakMultiplier);
    CHECK(c.tokenCost == e.tokenCost);
    CHECK(c.level == 3 + e.levelBonus);
}

TEST_CASE("Élite acorazado: recibe menos daño y la ruptura sube más despacio") {
    EnemyConfig base;
    base.maxHealth = 100;
    const EnemyConfig c = makeElite(base, {EliteTrait::Armored});
    EnemyBrain b(c);
    const EnemyHitReaction r = b.receiveHit(10, 0, false);
    CHECK(r.damage < 10);
    CHECK(c.breakConfig.resistance > 1.0);
}

TEST_CASE("Élite frenético: avisos más cortos y un golpe más por combo") {
    EnemyConfig base;
    base.combos = {"NN", "R"};
    const EnemyConfig c = makeElite(base, {EliteTrait::Frenzied});
    CHECK(c.normal.telegraph < base.normal.telegraph);
    CHECK(c.combos[0] == "NNN");
    CHECK(c.combos[1] == "RR");
}

TEST_CASE("Élite inamovible: más estable y parte de sus golpes pasan a imparables") {
    EnemyConfig base;
    base.combos = {"NNNNNNNNNN"};
    EliteConfig e;
    e.immovableUnblockableChance = 1.0;
    const EnemyConfig c = makeElite(base, {EliteTrait::Immovable}, e);
    CHECK(c.stability > base.stability);
    EnemyBrain b(c);
    run(b, 1.0, at(150), false);
    b.tick(0.05, at(150), true);
    CHECK(b.currentKind() == 'I');
}

TEST_CASE("Élite vengativo: tras varios golpes seguidos contraataca sin esperar ficha ni tambalearse") {
    EnemyConfig base;
    base.stability = 10;
    EliteConfig e;
    e.vengefulHits = 3;
    EnemyBrain b(makeElite(base, {EliteTrait::Vengeful}, e));
    run(b, 1.0, at(150), false);
    b.receiveHit(1, 5, false);
    b.tick(0.05, at(150), false);
    b.receiveHit(1, 5, false);
    b.tick(0.05, at(150), false);
    const EnemyHitReaction r = b.receiveHit(1, 50, false);
    CHECK(!r.staggered);
    b.tick(0.05, at(150), false);
    CHECK(b.mode() == EnemyMode::Attack);
}

TEST_CASE("Caudillo: los aliados animados vuelven antes a atacar") {
    EnemyConfig cfg;
    cfg.recoverTime = 2.0;
    cfg.combos = {"R"};
    auto attacksIn = [&](bool rallied) {
        EnemyBrain b(cfg);
        b.setRallied(rallied, 0.5);
        run(b, 1.0, at(150), false);
        int strikes = 0;
        run(b, 8.0, at(150), true, &strikes);
        return strikes;
    };
    CHECK(attacksIn(true) > attacksIn(false));
    const EnemyConfig w = makeElite(cfg, {EliteTrait::Warlord});
    CHECK(w.warlord);
}

TEST_CASE("Élite: los nombres de los rasgos se leen en español, con o sin tilde") {
    EliteTrait t;
    CHECK(parseEliteTrait("Frenetico", t) && t == EliteTrait::Frenzied);
    CHECK(parseEliteTrait("frenético", t) && t == EliteTrait::Frenzied);
    CHECK(parseEliteTrait("Caudillo", t) && t == EliteTrait::Warlord);
    CHECK(!parseEliteTrait("Volador", t));
}

// ---- Campamentos ----

TEST_CASE("Campamento: empieza ocupado y no se reocupa antes de tiempo ni a la vista") {
    CampConfig cfg;
    cfg.members = 4;
    cfg.respawnSeconds = 60;
    cfg.minPlayerDistance = 3000;
    SpawnCamp camp(cfg);
    CHECK(camp.alive() == 4);
    camp.memberDied();
    camp.memberDied();
    CHECK(camp.alive() == 2);
    CHECK(camp.tick(30, 5000, false) == CampEvent::None);
    CHECK(camp.tick(40, 1000, false) == CampEvent::None);  // Ya toca, pero el jugador está cerca
    CHECK(camp.tick(1, 5000, true) == CampEvent::None);    // Lejos, pero lo está viendo
    CHECK(camp.tick(1, 5000, false) == CampEvent::RespawnDead);
    CHECK(camp.alive() == 4);
    CHECK(camp.tick(100, 5000, false) == CampEvent::None);  // Nada pendiente
}

TEST_CASE("Campamento: el tiempo cuenta desde la primera baja") {
    CampConfig cfg;
    cfg.respawnSeconds = 60;
    SpawnCamp camp(cfg);
    camp.memberDied();
    camp.tick(50, 5000, false);
    camp.memberDied();  // Una segunda baja no reinicia el reloj
    CHECK(camp.respawnLeft() <= 10.0 + 1e-9);
    CHECK(camp.tick(11, 5000, false) == CampEvent::RespawnDead);
}

TEST_CASE("Oleadas: duermen hasta que llega el jugador y sacan una oleada tras otra") {
    CampConfig cfg;
    cfg.members = 3;
    cfg.waves = 2;
    cfg.waveDelay = 5;
    cfg.activationRadius = 2000;
    cfg.respawnSeconds = 100;
    cfg.minPlayerDistance = 3000;
    SpawnCamp camp(cfg);
    CHECK(camp.alive() == 0);
    CHECK(camp.tick(1, 5000, false) == CampEvent::None);
    CHECK(camp.tick(1, 1500, true) == CampEvent::SpawnWave);
    CHECK(camp.wave() == 1);
    for (int i = 0; i < 3; ++i) camp.memberDied();
    CHECK(camp.tick(3, 1500, true) == CampEvent::None);
    CHECK(camp.tick(3, 1500, true) == CampEvent::SpawnWave);
    CHECK(camp.wave() == 2);
    for (int i = 0; i < 3; ++i) camp.memberDied();
    CHECK(camp.tick(1, 1500, true) == CampEvent::None);
    CHECK(camp.resting());
    CHECK(camp.tick(200, 1500, true) == CampEvent::None);  // Descansa: con el jugador cerca no se rearma
    camp.tick(1, 5000, false);
    CHECK(!camp.resting());
    CHECK(camp.tick(1, 1500, true) == CampEvent::SpawnWave);
}

// ---- Botín ----

TEST_CASE("Botín: lee las piezas de equipo con cantidades y probabilidades") {
    EquipmentLoot e;
    CHECK(parseEquipmentLoot("Guanteletes grandes de bronce = Restos de bronce:2-3:1 ; Guanteletes grandes de bronce:1:5%", e));
    CHECK(e.piece == "Guanteletes grandes de bronce");
    CHECK(e.drops.size() == 2);
    CHECK(e.drops[0].item == "Restos de bronce");
    CHECK(e.drops[0].minCount == 2 && e.drops[0].maxCount == 3);
    CHECK(e.drops[1].chance > 0.049 && e.drops[1].chance < 0.051);
    CHECK(parseEquipmentLoot("Esquirla de anomalia", e));  // Sin pieza ni cifras: 1 seguro
    CHECK(e.drops[0].minCount == 1 && e.drops[0].chance == 1.0);
    CHECK(!parseEquipmentLoot("Nada = ", e));
}

TEST_CASE("Botín: depende del equipo que lleva y junta lo repetido") {
    std::vector<EquipmentLoot> kit(2);
    parseEquipmentLoot("Espada = Restos de bronce:1:1 ; Espada de bronce:1:0", kit[0]);
    parseEquipmentLoot("Peto = Restos de bronce:2:1 ; Cuero curtido:1:1", kit[1]);
    Random rng(5);
    const std::vector<LootItem> loot = rollLoot(kit, rng, false);
    CHECK(loot.size() == 2);
    CHECK(loot[0].item == "Restos de bronce" && loot[0].count == 3);
    CHECK(loot[1].item == "Cuero curtido");
}

TEST_CASE("Botín: los élites sueltan con más probabilidad y algo más") {
    std::vector<EquipmentLoot> kit(1);
    parseEquipmentLoot("Espada = Espada de bronce:1:0.3", kit[0]);
    int normal = 0, elite = 0;
    Random a(11), b(11);
    for (int i = 0; i < 2000; ++i) {
        for (const LootItem& l : rollLoot(kit, a, false)) normal += l.count;
        for (const LootItem& l : rollLoot(kit, b, true)) elite += l.count;
    }
    CHECK(normal > 450 && normal < 750);  // ~30 %
    CHECK(elite > normal * 2);            // ~60 % × 2 unidades
}
