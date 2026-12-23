// Jefe de la mazmorra (GDD 2.7 y 5.5, hito 14): fases, patrones, ventanas de castigo, onda, grietas y cuerpo.
#include "Test.h"

#include "forge/Boss.h"
#include "forge/BossRig.h"
#include "forge/DungeonLayout.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

using namespace forge;

namespace {

constexpr double kStep = 1.0 / 60;

BossPerception near(double distance = 200) {
    BossPerception p;
    p.engaged = true;
    p.distance = distance;
    return p;
}

// Avanza hasta que entra en el estado (o se acaba el tiempo).
bool until(BossBrain& b, BossMode mode, const BossPerception& p, double limit = 60) {
    for (double t = 0; t < limit; t += kStep) {
        if (b.mode() == mode) return true;
        b.tick(kStep, p, true);
    }
    return b.mode() == mode;
}

BossCommand untilEvent(BossBrain& b, BossEvent event, const BossPerception& p, double limit = 90) {
    for (double t = 0; t < limit; t += kStep) {
        const BossCommand c = b.tick(kStep, p, true);
        if (c.event == event) return c;
    }
    return {};
}

// Baja la vida hasta una fracción en cuanto se deje.
void hurtTo(BossBrain& b, double share, const BossPerception& p) {
    while (!b.canBeHurt()) b.tick(kStep, p, true);
    b.receiveHit(b.health() - b.maxHealth() * share, 0, false);
}

} // namespace

TEST_CASE("Jefe: duerme hasta que se cierra la arena, y ni dormido ni rugiendo se le puede castigar") {
    BossBrain b;
    BossPerception p = near();
    p.engaged = false;
    for (int i = 0; i < 300; ++i) b.tick(kStep, p, true);
    CHECK(b.mode() == BossMode::Asleep);
    CHECK(b.receiveHit(500, 50, false).damage == 0);
    p.engaged = true;
    CHECK(b.tick(kStep, p, true).event == BossEvent::Intro);
    CHECK(b.mode() == BossMode::Roar);
    CHECK(!b.canBeHurt());
    CHECK(b.receiveHit(500, 50, false).damage == 0);
    CHECK(b.health() == b.maxHealth());
    CHECK(until(b, BossMode::Stalk, p, 5));
    CHECK(b.canBeHurt());
}

TEST_CASE("Jefe: cada fase solo usa sus ataques y empieza con el patron nuevo") {
    const std::map<int, std::set<BossAttack>> allowed = {
        {1, {BossAttack::Claws, BossAttack::Lunge}},
        {2, {BossAttack::Claws, BossAttack::Lunge, BossAttack::Summon, BossAttack::Slam}},
        {3, {BossAttack::Claws, BossAttack::Lunge, BossAttack::Summon, BossAttack::Slam, BossAttack::Mixed, BossAttack::Leap}}};
    const std::map<int, BossAttack> opener = {{1, BossAttack::Claws}, {2, BossAttack::Summon}, {3, BossAttack::Leap}};
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        BossBrain b({}, seed);
        const BossPerception p = near();
        for (int phase = 1; phase <= 3; ++phase) {
            if (phase > 1) hurtTo(b, phase == 2 ? 0.66 : 0.33, p);
            std::set<BossAttack> seen;
            BossAttack first = BossAttack::None;
            BossMode last = b.mode();
            for (double t = 0; t < 90; t += kStep) {
                b.tick(kStep, p, true);
                if (b.mode() == BossMode::Telegraph && last != BossMode::Telegraph && b.phase() == phase) {
                    if (first == BossAttack::None) first = b.attack();
                    seen.insert(b.attack());
                }
                last = b.mode();
            }
            CHECK(b.phase() == phase);
            CHECK(first == opener.at(phase));
            bool ok = true, unblockable = false;
            for (BossAttack a : seen) {
                ok = ok && allowed.at(phase).count(a) > 0;
                unblockable = unblockable || a == BossAttack::Lunge || a == BossAttack::Slam || a == BossAttack::Leap;
            }
            CHECK(ok);
            CHECK(unblockable);
        }
    }
}

TEST_CASE("Jefe: el cambio de fase ruge una vez, sin dano y sin castigo") {
    BossBrain b;
    const BossPerception p = near();
    CHECK(until(b, BossMode::Telegraph, p));
    b.receiveHit(b.maxHealth() * 0.4, 0, false);
    const BossCommand c = b.tick(kStep, p, true);
    CHECK(c.event == BossEvent::PhaseChange);
    CHECK(b.phase() == 2);
    const double health = b.health();
    int events = 0;
    double seconds = 0;
    while (b.mode() == BossMode::Roar) {
        if (b.tick(kStep, p, true).event != BossEvent::None) ++events;
        if (b.mode() == BossMode::Roar) b.receiveHit(999, 99, false);
        seconds += kStep;
    }
    CHECK(events == 0);
    CHECK(b.health() == health);
    CHECK(std::fabs(seconds - b.config().roarSeconds) < 0.05);
}

TEST_CASE("Jefe: la ventana de castigo ganada no se pierde al cambiar de fase") {
    BossBrain b;
    const BossPerception p = near();
    CHECK(until(b, BossMode::Stuck, p));
    b.receiveHit(b.maxHealth() * 0.4, 0, false);
    b.tick(kStep, p, true);
    CHECK(b.mode() == BossMode::Stuck);
    CHECK(untilEvent(b, BossEvent::PhaseChange, p, 3).event == BossEvent::PhaseChange);
}

TEST_CASE("Jefe: un golpe enorme lleva directo a la ultima fase") {
    BossBrain b;
    const BossPerception p = near();
    hurtTo(b, 0.1, p);
    CHECK(untilEvent(b, BossEvent::PhaseChange, p, 5).event == BossEvent::PhaseChange);
    CHECK(b.phase() == 3);
}

TEST_CASE("Jefe: los zarpazos son tres, se desvian y el parry corta el combo") {
    BossBrain b;
    const BossPerception p = near();
    int strikes = 0;
    while (b.attack() != BossAttack::Claws) b.tick(kStep, p, true);
    while (b.attack() == BossAttack::Claws) {
        const BossCommand c = b.tick(kStep, p, true);
        if (c.event == BossEvent::Strike) {
            ++strikes;
            CHECK(!c.strike.unblockable);
        }
    }
    CHECK(strikes == 3);

    b.reset();
    CHECK(untilEvent(b, BossEvent::Strike, p).event == BossEvent::Strike);
    b.receiveParry(120);
    CHECK(b.mode() == BossMode::Stunned);
    CHECK(b.breakMeter().value() > 0);
    CHECK(until(b, BossMode::Stalk, p, 1.2));
}

TEST_CASE("Jefe: la embestida no se bloquea, para al chocar y la deja clavada dos segundos") {
    BossBrain b;
    BossPerception p = near();
    const BossCommand c = untilEvent(b, BossEvent::LungeStart, p);
    CHECK(c.strike.unblockable);
    CHECK(c.strike.charge);
    p.blocked = true;
    b.tick(kStep, p, true);
    CHECK(b.mode() == BossMode::Stuck);
    p.blocked = false;
    double stuck = 0;
    while (b.mode() == BossMode::Stuck) {
        b.tick(kStep, p, true);
        stuck += kStep;
    }
    CHECK(std::fabs(stuck - 2.0) < 0.05);
}

TEST_CASE("Jefe: si el jugador se aleja lo persigue y acaba embistiendo") {
    BossBrain b;
    const BossPerception far = near(1500);
    CHECK(untilEvent(b, BossEvent::LungeStart, far, 15).event == BossEvent::LungeStart);
}

TEST_CASE("Jefe: al invocar expone el nucleo, y con muchas larvas golpea el suelo en su lugar") {
    BossBrain b;
    BossPerception p = near();
    hurtTo(b, 0.6, p);
    const BossCommand c = untilEvent(b, BossEvent::Summon, p);
    CHECK(c.summon == b.config().broodSize);
    CHECK(b.weakPointExposed());
    CHECK(until(b, BossMode::Stalk, p, 4));
    CHECK(!b.weakPointExposed());

    p.brood = 5;
    int summons = 0, slams = 0;
    for (double t = 0; t < 120; t += kStep) {
        const BossCommand d = b.tick(kStep, p, true);
        if (d.event == BossEvent::Summon) ++summons;
        if (d.event == BossEvent::Slam) {
            ++slams;
            CHECK(d.strike.unblockable);
        }
    }
    CHECK(summons == 0);
    CHECK(slams > 3);
}

TEST_CASE("Punto debil: critico por ejecucion sin ser remate, y no se acumula con el") {
    Random rng(3);
    AttackAction a;
    HitContext ctx;
    ctx.baseDamage = 100;
    ctx.statCritChance = 0;
    ctx.weakPoint = true;
    const HitOutcome weak = resolvePlayerHit(a, ctx, rng);
    CHECK(weak.critical && weak.weakPoint && !weak.finisher && !weak.counter);
    CHECK(std::fabs(weak.damage - 150) < 1e-9);
    ctx.targetVulnerable = true;
    const HitOutcome finisher = resolvePlayerHit(a, ctx, rng);
    CHECK(finisher.finisher && !finisher.weakPoint);
    CHECK(std::fabs(finisher.damage - 210) < 1e-9);
}

TEST_CASE("Jefe: tras el salto la ruptura sube el doble unos segundos") {
    BossBrain b;
    const BossPerception p = near();
    hurtTo(b, 0.3, p);
    CHECK(untilEvent(b, BossEvent::LeapStart, p).event == BossEvent::LeapStart);
    CHECK(!b.canBeHurt());  // En el aire
    const BossCommand land = untilEvent(b, BossEvent::Land, p, 2);
    CHECK(land.strike.unblockable && land.strike.damage == b.config().leap.damage);
    CHECK(b.breakBoosted());
    const double before = b.breakMeter().value();
    b.receiveHit(1, 30, false);
    CHECK(std::fabs(b.breakMeter().value() - before - 30 * 2 / b.config().breakConfig.resistance) < 1e-9);
    for (double t = 0; t < 4.1; t += kStep) b.tick(kStep, p, false);
    CHECK(!b.breakBoosted());
}

TEST_CASE("Jefe: la ruptura es mas resistente que la de un enemigo normal, pero se llena y se remata") {
    BossBrain b;
    const BossPerception p = near();
    CHECK(until(b, BossMode::Stalk, p));
    int hits = 0;
    while (b.mode() != BossMode::Broken && hits < 500) {
        b.receiveHit(1, 32, false);
        ++hits;
    }
    CHECK(hits > 10 && hits < 40);
    CHECK(b.breakMeter().vulnerable());
    b.receiveHit(100, 0, true);
    b.tick(kStep, p, true);
    CHECK(b.mode() == BossMode::Stalk);
}

TEST_CASE("Jefe: ocupa fichas al atacar, las suelta en las ventanas y no espera para siempre") {
    BossBrain b;
    const BossPerception p = near();
    CHECK(until(b, BossMode::Telegraph, p));
    CHECK(b.tick(kStep, p, true).wantsToken);
    CHECK(until(b, BossMode::Stuck, p));
    CHECK(!b.tick(kStep, p, true).wantsToken);
    // Sin ficha ataca igualmente al agotarse la paciencia.
    b.reset();
    bool attacked = false;
    for (double t = 0; t < 8 && !attacked; t += kStep) {
        b.tick(kStep, p, false);
        attacked = b.mode() == BossMode::Telegraph;
    }
    CHECK(attacked);
}

TEST_CASE("Jefe: muere, no revive solo y al reiniciar vuelve entero y dormido") {
    BossBrain b;
    const BossPerception p = near();
    CHECK(until(b, BossMode::Stalk, p));
    CHECK(b.receiveHit(1e9, 0, false).died);
    for (int i = 0; i < 100; ++i) CHECK(b.tick(kStep, p, true).event == BossEvent::None);
    CHECK(!b.alive());
    b.reset();
    CHECK(b.alive() && b.mode() == BossMode::Asleep && b.phase() == 1 && b.health() == b.maxHealth());
}

TEST_CASE("Jefe: sin jugador se para") {
    BossBrain b;
    BossPerception p = near();
    CHECK(until(b, BossMode::Telegraph, p));
    p.targetValid = false;
    for (int i = 0; i < 300; ++i) CHECK(b.tick(kStep, p, true).event == BossEvent::None);
}

TEST_CASE("Jefe: un patron vacio o con letras raras no lo deja parado") {
    BossConfig cfg;
    cfg.phases[0].opener = "";
    cfg.phases[0].patterns = {"", "xy"};
    cfg.clawCombos.clear();
    BossBrain b(cfg);
    CHECK(until(b, BossMode::Telegraph, near(), 10));
}

TEST_CASE("Onda: golpea una vez a quien esta en el suelo y pasa por debajo de quien salta") {
    ShockWave wave;
    int hits = 0;
    while (!wave.finished()) hits += wave.tick(kStep, 700, 0) == WaveContact::Hit ? 1 : 0;
    CHECK(hits == 1);

    ShockWave jumped;
    int cleared = 0;
    while (!jumped.finished()) {
        const WaveContact c = jumped.tick(kStep, 700, 80);
        CHECK(c != WaveContact::Hit);
        cleared += c == WaveContact::Jumped ? 1 : 0;
    }
    CHECK(cleared == 1);

    // Un tirón de medio segundo tampoco se la salta, y fuera de su alcance no pasa nada.
    ShockWave slow;
    bool hit = false;
    while (!slow.finished()) hit = slow.tick(0.5, 600, 0) == WaveContact::Hit || hit;
    CHECK(hit);
    ShockWave far;
    while (!far.finished()) CHECK(far.tick(kStep, 2000, 0) == WaveContact::None);
}

TEST_CASE("Onda: un salto normal a tiempo basta para librarse") {
    // Salto del personaje: 520 cm/s hacia arriba con la gravedad del motor.
    ShockWave wave;
    double feet = 0, speed = 0;
    bool jumped = false, hit = false;
    while (!wave.finished()) {
        if (!jumped && wave.radius() > 500) {
            jumped = true;
            speed = 520;
        }
        speed -= 980 * kStep;
        feet = std::max(0.0, feet + speed * kStep);
        hit = wave.tick(kStep, 800, feet) == WaveContact::Hit || hit;
    }
    CHECK(!hit);
}

TEST_CASE("Grietas: avisan, danan a ritmo fijo a quien las pisa y siempre dejan sitio seguro") {
    for (std::uint64_t seed = 1; seed <= 200; ++seed) {
        CrackField field(seed);
        CHECK(static_cast<int>(field.cracks().size()) == field.config().count);
        const double rad = field.cracks()[0].yaw * 3.14159265358979 / 180.0;
        const double x = std::cos(rad) * 400, y = std::sin(rad) * 400;
        CHECK(field.contains(x, y));
        int hurts = 0, early = 0;
        while (!field.finished()) {
            const bool warned = field.time() + kStep < field.config().warningSeconds;
            if (field.tick(kStep, x, y, 0)) {
                ++hurts;
                if (warned) ++early;
            }
        }
        CHECK(early == 0);
        CHECK(hurts >= 11 && hurts <= 13);
        int safe = 0;
        for (int a = 0; a < 360; a += 5) {
            if (!field.contains(std::cos(a * 3.14159265 / 180) * 400, std::sin(a * 3.14159265 / 180) * 400)) ++safe;
        }
        CHECK(safe > 36);
    }
    CrackField field(1);
    while (field.warning()) field.tick(kStep, 0, 0, 0);
    const double rad = field.cracks()[0].yaw * 3.14159265358979 / 180.0;
    CHECK(!field.tick(kStep, std::cos(rad) * 400, std::sin(rad) * 400, 90));  // Saltando por encima
}

TEST_CASE("La arena tiene a la bestia sola en el centro") {
    for (std::uint64_t seed = 1; seed <= 100; ++seed) {
        const BuiltDungeon d = buildDungeon(seed, 4);
        const Room* boss = d.plan.bossRoom();
        int count = 0;
        for (const EnemySpawn& e : d.layout.enemies) {
            if (e.room != boss->id) continue;
            ++count;
            const PlacedRoom& arena = d.layout.rooms[static_cast<std::size_t>(boss->id)];
            CHECK(e.enemy == "bestia");
            CHECK(std::hypot(e.x - arena.x, e.y - arena.y) < 1);
        }
        CHECK(count == 1);
    }
}

// ---- Cuerpo ----

TEST_CASE("Bestia: los huesos van despues de su padre y todas las piezas tienen tamano") {
    for (std::size_t i = 1; i < kRigBones; ++i) CHECK(static_cast<std::size_t>(bossJoints()[i].parent) < i);
    for (const RigPart& p : bossParts()) CHECK(p.sx > 0 && p.sy > 0 && p.sz > 0);
}

TEST_CASE("Bestia: al acechar las garras no se hunden y siempre hay alguna apoyada") {
    for (double speed : {0.0, 0.3, 1.0}) {
        for (double gait = 0; gait < 6.3; gait += 0.1) {
            BossPoseInput in;
            in.mode = BossMode::Stalk;
            in.speed = speed;
            in.gait = gait;
            const BossPose pose = bossPose(in);
            int down = 0;
            for (const auto& [bone, length] : {std::pair{RigBone::PawL, kBossPawSole}, {RigBone::PawR, kBossPawSole}, {RigBone::FootL, kBossFootSole}, {RigBone::FootR, kBossFootSole}}) {
                const RigPoint foot = rigToBody(pose, bone, {0, 0, -length});
                CHECK(foot.z > -6);
                if (foot.z < 8) ++down;
            }
            if (speed < 0.5) CHECK(down >= 1);  // Al galope hay momentos en el aire
        }
    }
}

TEST_CASE("Bestia: la garra esta en alto durante el aviso y baja al frente en el contacto") {
    for (int strike = 0; strike < 2; ++strike) {
        BossPoseInput in;
        in.mode = BossMode::Telegraph;
        in.attack = BossAttack::Claws;
        in.strikeIndex = strike;
        const RigBone paw = strike == 0 ? RigBone::PawR : RigBone::PawL;
        in.telegraph = 0.7;
        const RigPoint raised = rigToBody(bossPose(in), paw, {0, 0, 0});
        in.telegraph = 1.0;
        const RigPoint contact = rigToBody(bossPose(in), paw, {0, 0, 0});
        CHECK(raised.z > 230);
        CHECK(contact.z < raised.z - 100);
        CHECK(contact.x > 180);
    }
}

TEST_CASE("Bestia: el nucleo sale del caparazon al exponerse y las posturas se mezclan") {
    BossPoseInput in;
    in.mode = BossMode::Stalk;
    const BossPose closed = bossPose(in);
    in.mode = BossMode::Exposed;
    in.modeTime = 1.5;
    in.modeLength = 3;
    const BossPose open = bossPose(in);
    CHECK(open[RigBone::Core].z > closed[RigBone::Core].z + 30);
    CHECK(open[RigBone::ShellL].roll > 60 && open[RigBone::ShellR].roll < -60);
    const BossPose half = blendPose(closed, open, 0.5);
    CHECK(std::fabs(half[RigBone::ShellL].roll - (closed[RigBone::ShellL].roll + open[RigBone::ShellL].roll) / 2) < 1e-9);
    CHECK(std::fabs(blendPose(closed, open, 1)[RigBone::Core].z - open[RigBone::Core].z) < 1e-9);
}

TEST_CASE("Jefe: muerto, ninguna garra se queda en el aire ni bajo el suelo") {
    BossPoseInput in;
    in.mode = BossMode::Dead;
    in.modeTime = 3;
    const BossPose pose = bossPose(in);
    for (const RigBone paw : {RigBone::PawL, RigBone::PawR}) {
        const RigPoint p = rigToBody(pose, paw, {0, 0, -kBossPawSole});
        CHECK(p.z > -5 && p.z < 45);
    }
}
