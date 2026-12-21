#include "Test.h"

#include "forge/DungeonGenerator.h"

using namespace forge;

TEST_CASE("La misma semilla da la misma mazmorra") {
    const Dungeon a = generateDungeon(12345);
    const Dungeon b = generateDungeon(12345);
    CHECK(renderAscii(a) == renderAscii(b));
    CHECK(a.attempt == b.attempt);
}

TEST_CASE("Semillas distintas dan mazmorras distintas") {
    int distinct = 0;
    const std::string first = renderAscii(generateDungeon(1));
    for (std::uint64_t seed = 2; seed < 50; ++seed) {
        if (renderAscii(generateDungeon(seed)) != first) ++distinct;
    }
    CHECK(distinct >= 45);
}

TEST_CASE("10.000 semillas generan mazmorras validas") {
    int invalid = 0;
    for (std::uint64_t seed = 0; seed < 10000; ++seed) {
        if (!validateDungeon(generateDungeon(seed)).ok) ++invalid;
    }
    CHECK(invalid == 0);
}

TEST_CASE("El jefe esta al final y tiene sala de respiro delante") {
    for (std::uint64_t seed = 0; seed < 500; ++seed) {
        const Dungeon d = generateDungeon(seed);
        const Room* boss = d.bossRoom();
        CHECK(boss != nullptr);
        if (!boss) continue;
        CHECK(boss->depth >= DungeonConfig{}.minBossDepth);
        CHECK(d.rooms[boss->neighbours.front()].type == RoomType::Rest);
    }
}

TEST_CASE("La validacion detecta una mazmorra sin jefe") {
    Dungeon d = generateDungeon(7);
    for (Room& room : d.rooms) {
        if (room.type == RoomType::Boss) room.type = RoomType::Combat;
    }
    CHECK(!validateDungeon(d).ok);
}

TEST_CASE("Ningun tesoro sale directamente de la entrada") {
    int treasures = 0;
    for (std::uint64_t seed = 0; seed < 1000; ++seed) {
        const Dungeon d = generateDungeon(seed);
        for (const Room& room : d.rooms) {
            if (room.type != RoomType::Treasure) continue;
            ++treasures;
            CHECK(room.neighbours.front() != 0);
        }
    }
    CHECK(treasures > 300);
}
