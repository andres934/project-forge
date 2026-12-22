#include "Test.h"

#include "forge/DungeonRun.h"
#include "forge/Inventory.h"
#include "forge/Save.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace forge;

namespace {

DungeonRun entered(std::uint64_t seed) {
    DungeonRun run;
    run.seedNext(seed);
    run.enter();
    return run;
}

// Recorre la mazmorra como un jugador: solo por pasillos abiertos y limpiando lo que pisa, sin entrar al jefe.
void clearAllButBoss(DungeonRun& run) {
    bool progress = true;
    while (progress) {
        progress = false;
        const auto& passages = run.dungeon().layout.passages;
        for (std::size_t i = 0; i < passages.size(); ++i) {
            if (passages[i].boss || !run.passageOpen(static_cast<int>(i))) continue;
            for (int room : {passages[i].from, passages[i].to}) {
                progress = run.visit(room) || progress;
                run.clearRoom(room);
            }
        }
    }
}

int bossPassage(const DungeonRun& run) {
    const auto& passages = run.dungeon().layout.passages;
    for (std::size_t i = 0; i < passages.size(); ++i) {
        if (passages[i].boss) return static_cast<int>(i);
    }
    return -1;
}

} // namespace

TEST_CASE("1.000 mazmorras con medidas cumplen las reglas: cerradas, alcanzables y con sitio para esquivar") {
    int invalid = 0, retried = 0;
    for (std::uint64_t seed = 1; seed <= 1000; ++seed) {
        const Dungeon plan = generateDungeon(seed);
        const DungeonLayout layout = layoutDungeon(plan, 4);
        if (!validateLayout(plan, layout).ok) ++retried;
        const BuiltDungeon built = buildDungeon(seed, 4);
        if (!validateLayout(built.plan, built.layout).ok || !validateDungeon(built.plan).ok) ++invalid;
    }
    CHECK(invalid == 0);
    CHECK(retried <= 20);
}

TEST_CASE("La misma semilla coloca las mismas piezas y enemigos") {
    const BuiltDungeon a = buildDungeon(77, 4), b = buildDungeon(77, 4);
    CHECK(a.layout.pieces.size() == b.layout.pieces.size());
    CHECK(a.layout.enemies.size() == b.layout.enemies.size());
    bool same = true;
    for (std::size_t i = 0; i < std::min(a.layout.pieces.size(), b.layout.pieces.size()); ++i) {
        same = same && a.layout.pieces[i].x == b.layout.pieces[i].x && a.layout.pieces[i].sx == b.layout.pieces[i].sx;
    }
    for (std::size_t i = 0; i < std::min(a.layout.enemies.size(), b.layout.enemies.size()); ++i) {
        same = same && a.layout.enemies[i].enemy == b.layout.enemies[i].enemy && a.layout.enemies[i].x == b.layout.enemies[i].x;
    }
    CHECK(same);
}

TEST_CASE("La validacion detecta un muro que falta y una entrada tapada") {
    const BuiltDungeon built = buildDungeon(5, 4);
    DungeonLayout open = built.layout;
    const auto wall = std::find_if(open.pieces.begin(), open.pieces.end(), [](const LayoutPiece& p) { return p.kind == PieceKind::Wall && p.room == 0; });
    open.pieces.erase(wall);
    CHECK(!validateLayout(built.plan, open).ok);

    DungeonLayout blocked = built.layout;
    const PlacedPassage& p = blocked.passages.front();
    blocked.pieces.push_back({PieceKind::Rubble, p.x, p.y, 50, 700, 700, 100, 0, 0});
    CHECK(!validateLayout(built.plan, blocked).ok);
}

TEST_CASE("Los enemigos no esperan pegados a una entrada y suben de nivel hacia el fondo") {
    int near = 0, total = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed) {
        const BuiltDungeon d = buildDungeon(seed, 4);
        for (const EnemySpawn& e : d.layout.enemies) {
            ++total;
            const Room& room = d.plan.rooms[static_cast<std::size_t>(e.room)];
            const int bonus = room.type == RoomType::Boss ? 1 : 0;
            CHECK(e.level == 4 + room.depth / 3 + bonus);
            for (const PlacedPassage& p : d.layout.passages) {
                if (p.to != e.room) continue;
                const double rad = p.yaw * 3.14159265358979 / 180.0;
                if (std::hypot(e.x - (p.x + std::cos(rad) * p.length / 2), e.y - (p.y + std::sin(rad) * p.length / 2)) < 599) ++near;
            }
        }
    }
    CHECK(total > 1000);
    CHECK(near * 200 < total);  // Menos del 0,5 %: solo si no hubo otro sitio
}

TEST_CASE("Ni el primer pasillo ni el del jefe tienen trampa") {
    int traps = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed) {
        const BuiltDungeon d = buildDungeon(seed, 4);
        for (const TrapPlate& t : d.layout.traps) {
            ++traps;
            const int at = d.layout.passageAt(t.x, t.y);
            CHECK(at >= 0);
            if (at < 0) continue;
            CHECK(!d.layout.passages[static_cast<std::size_t>(at)].boss);
            CHECK(d.layout.passages[static_cast<std::size_t>(at)].from != 0);
        }
    }
    CHECK(traps > 50);
}

TEST_CASE("La trampa avisa antes de activarse") {
    const TrapPlate plate;
    CHECK(trapPhase(0.0, plate) == TrapPhase::Safe);
    CHECK(trapPhase(2.5, plate) == TrapPhase::Warning);
    CHECK(trapPhase(3.3, plate) == TrapPhase::Active);
    CHECK(trapPhase(3.8, plate) == TrapPhase::Safe);
}

TEST_CASE("Una sala con enemigos sella el paso a las siguientes hasta limpiarla") {
    for (std::uint64_t seed = 1; seed <= 100; ++seed) {
        DungeonRun run = entered(seed);
        const auto& passages = run.dungeon().layout.passages;
        for (std::size_t i = 0; i < passages.size(); ++i) {
            CHECK(run.passageOpen(static_cast<int>(i)) == (passages[i].from == 0 || passages[i].to == 0));
        }
    }
}

TEST_CASE("Se puede llegar siempre al jefe y completarla") {
    for (std::uint64_t seed = 1; seed <= 300; ++seed) {
        DungeonRun run = entered(seed);
        clearAllButBoss(run);
        const int door = bossPassage(run);
        CHECK(static_cast<int>(run.state().cleared.size()) == static_cast<int>(run.dungeon().plan.rooms.size()) - 1);
        CHECK(!run.passageOpen(door));
        CHECK(run.canOpenBossDoor());
        run.openBossDoor();
        CHECK(run.passageOpen(door));
        run.visit(run.bossRoom());
        run.engageBoss();
        CHECK(!run.passageOpen(door));
        CHECK(!run.openChest(run.bossRoom()));
        CHECK(run.clearRoom(run.bossRoom()));
        CHECK(run.completed());
        CHECK(run.passageOpen(door));
        CHECK(run.openChest(run.bossRoom()));
        CHECK(!run.openChest(run.bossRoom()));
    }
}

TEST_CASE("Morir en la arena vuelve a cerrar la puerta del jefe sin perder las salas limpias") {
    DungeonRun run = entered(9);
    clearAllButBoss(run);
    const std::size_t before = run.state().cleared.size();
    run.openBossDoor();
    run.engageBoss();
    run.playerDied();
    CHECK(!run.bossEngaged());
    CHECK(!run.passageOpen(bossPassage(run)));
    CHECK(run.canOpenBossDoor());
    CHECK(run.state().cleared.size() == before);
}

TEST_CASE("Al salir la grieta se cierra un rato y la siguiente es distinta") {
    DungeonRun run = entered(3);
    const std::string first = renderAscii(run.dungeon().plan);
    CHECK(!run.riftOpen());
    run.leave();
    CHECK(!run.active());
    CHECK(!run.riftOpen());
    CHECK(!run.enter());
    CHECK(std::fabs(run.closedLeft() - 120) < 1e-9);
    CHECK(!run.tick(100));
    CHECK(run.tick(30));
    CHECK(run.riftOpen());
    CHECK(run.enter());
    CHECK(renderAscii(run.dungeon().plan) != first);
    CHECK(run.state().visited.size() == 1);

    clearAllButBoss(run);
    run.clearRoom(run.bossRoom());
    run.leave();
    CHECK(std::fabs(run.closedLeft() - 600) < 1e-9);
    CHECK(run.state().completedTotal == 1);
}

TEST_CASE("La mazmorra en curso se guarda y vuelve igual") {
    DungeonRun run = entered(0xF23456789ABCDEF1ull);  // Semilla de 64 bits: no cabe en un entero con signo
    const int next = run.dungeon().layout.passages.front().to;
    run.visit(next);
    run.clearRoom(next);
    run.tick(42.5);

    SaveData save;
    save.dungeon = run.state();
    save.expedition.inDungeon = true;
    save.expedition.attemptsLeft = 2;
    const LoadResult loaded = parseSave(serializeSave(save));
    CHECK(loaded.status == LoadStatus::Ok);
    CHECK(loaded.warnings.empty());

    DungeonRun back;
    back.restore(loaded.data.dungeon);
    CHECK(back.active());
    CHECK(back.state().seed == run.state().seed);
    CHECK(back.state().cleared == run.state().cleared);
    CHECK(back.state().visited == run.state().visited);
    CHECK(std::fabs(back.state().elapsed - 42.5) < 1e-6);
    CHECK(renderAscii(back.dungeon().plan) == renderAscii(run.dungeon().plan));
    CHECK(back.dungeon().layout.enemies.size() == run.dungeon().layout.enemies.size());

    // Fuera: se guarda lo que falta para que se abra.
    run.leave();
    save.dungeon = run.state();
    save.expedition.inDungeon = false;
    const LoadResult outside = parseSave(serializeSave(save));
    CHECK(!outside.data.dungeon.active);
    CHECK(std::fabs(outside.data.dungeon.closedLeft - 120) < 1e-6);
    CHECK(outside.data.dungeon.seed == run.state().seed);
}

TEST_CASE("Completarla da siempre materiales y cada vez menos equipo, armas y planos") {
    Random rng(99);
    CraftLog known;
    std::map<std::string, int> times;
    const int runs = 20000;
    for (int i = 0; i < runs; ++i) {
        const std::vector<LootItem> loot = rollDungeonReward(rng, known);
        bool ingots = false;
        for (const LootItem& l : loot) {
            ingots = ingots || l.item == "Lingote de bronce";
            if (l.item == "Armadura pesada de bronce") ++times["equipo"];
            if (l.item == "Espada de bronce" || l.item == "Guanteletes grandes de bronce") ++times["arma"];
            if (l.item.rfind("Plano: ", 0) == 0) {
                ++times["plano"];
                CHECK(findSupply(l.item) != nullptr);
            }
        }
        CHECK(ingots);
    }
    CHECK(times["equipo"] > times["arma"]);
    CHECK(times["arma"] > times["plano"]);
    CHECK(std::fabs(times["plano"] / static_cast<double>(runs) - 0.06) < 0.01);

    // Con los dos planos aprendidos, ya no salen.
    known.plans = {"hoja_anomalia", "empunadura_ancestral"};
    for (int i = 0; i < 2000; ++i) {
        for (const LootItem& l : rollDungeonReward(rng, known)) CHECK(l.item.rfind("Plano: ", 0) != 0);
    }
}

TEST_CASE("Lo que dan los cofres existe en el juego") {
    const DungeonRewardConfig cfg;
    const GearDropConfig drops;
    auto isGear = [&](const std::string& name) {
        return std::any_of(drops.sources.begin(), drops.sources.end(), [&](const GearDropSource& s) { return s.item == name; });
    };
    for (const std::string& g : cfg.gear) CHECK(isGear(g));
    for (const std::string& g : cfg.weapons) CHECK(isGear(g));
    for (const std::string& r : cfg.plans) CHECK(findRecipe(r) != nullptr && findRecipe(r)->needsPlan);
}
