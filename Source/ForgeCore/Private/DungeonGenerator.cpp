#include "forge/DungeonGenerator.h"

#include "forge/Random.h"

#include <algorithm>
#include <queue>
#include <sstream>

namespace forge {

namespace {

constexpr int kDirX[4] = {1, -1, 0, 0};
constexpr int kDirY[4] = {0, 0, 1, -1};

bool areLinked(const Room& a, int otherId) {
    return std::find(a.neighbours.begin(), a.neighbours.end(), otherId) != a.neighbours.end();
}

void link(Dungeon& d, int a, int b) {
    if (a == b || areLinked(d.rooms[a], b)) return;
    d.rooms[a].neighbours.push_back(b);
    d.rooms[b].neighbours.push_back(a);
}

// Distancia en salas desde la entrada (sala 0). -1 si es inalcanzable.
std::vector<int> computeDepths(const Dungeon& d) {
    std::vector<int> depth(d.rooms.size(), -1);
    if (d.rooms.empty()) return depth;
    std::queue<int> open;
    depth[0] = 0;
    open.push(0);
    while (!open.empty()) {
        const int current = open.front();
        open.pop();
        for (int n : d.rooms[current].neighbours) {
            if (depth[n] < 0) {
                depth[n] = depth[current] + 1;
                open.push(n);
            }
        }
    }
    return depth;
}

// Subsemilla por intento: así cada intento es reproducible por separado.
std::uint64_t attemptSeed(std::uint64_t seed, int attempt) {
    Random mixer(seed ^ (0xA24BAED4963EE407ull * static_cast<std::uint64_t>(attempt + 1)));
    return mixer.next();
}

Dungeon buildOnce(std::uint64_t seed, int attempt, const DungeonConfig& cfg) {
    Random rng(attemptSeed(seed, attempt));
    Dungeon d;
    d.seed = seed;
    d.attempt = attempt;

    const int target = rng.range(cfg.minRooms, cfg.maxRooms);
    std::vector<int> grid(cfg.gridSize * cfg.gridSize, -1);
    auto cell = [&](int x, int y) -> int& { return grid[y * cfg.gridSize + x]; };

    // Entrada en un borde de la rejilla, como si la grieta se abriera desde fuera.
    Room entrance;
    entrance.x = rng.range(0, cfg.gridSize - 1);
    entrance.y = 0;
    entrance.type = RoomType::Entrance;
    d.rooms.push_back(entrance);
    cell(entrance.x, entrance.y) = 0;

    // Crecimiento: casi siempre desde la última sala (camino principal largo),
    // a veces desde una anterior (pasillo lateral).
    int growFrom = 0;
    int stuck = 0;
    while (static_cast<int>(d.rooms.size()) < target && stuck < 200) {
        if (rng.chance(cfg.branchChance)) {
            growFrom = rng.range(0, static_cast<int>(d.rooms.size()) - 1);
        }
        const Room& from = d.rooms[growFrom];
        int freeDirs[4];
        int freeCount = 0;
        for (int dir = 0; dir < 4; ++dir) {
            const int nx = from.x + kDirX[dir];
            const int ny = from.y + kDirY[dir];
            if (nx < 0 || ny < 0 || nx >= cfg.gridSize || ny >= cfg.gridSize) continue;
            if (cell(nx, ny) >= 0) continue;
            freeDirs[freeCount++] = dir;
        }
        if (freeCount == 0) {
            growFrom = rng.range(0, static_cast<int>(d.rooms.size()) - 1);
            ++stuck;
            continue;
        }
        const int dir = freeDirs[rng.range(0, freeCount - 1)];
        Room room;
        room.id = static_cast<int>(d.rooms.size());
        room.x = from.x + kDirX[dir];
        room.y = from.y + kDirY[dir];
        d.rooms.push_back(room);
        cell(room.x, room.y) = room.id;
        link(d, growFrom, room.id);
        growFrom = room.id;
    }

    // Algún atajo entre salas vecinas para que no todo sea un árbol.
    for (Room& room : d.rooms) {
        for (int dir = 0; dir < 2; ++dir) {  // derecha y abajo, para no repetir pares
            const int nx = room.x + kDirX[dir == 0 ? 0 : 2];
            const int ny = room.y + kDirY[dir == 0 ? 0 : 2];
            if (nx >= cfg.gridSize || ny >= cfg.gridSize) continue;
            const int other = cell(nx, ny);
            if (other < 0 || areLinked(room, other)) continue;
            if (rng.chance(cfg.loopChance)) link(d, room.id, other);
        }
    }

    // El jefe va en la sala sin salida más alejada de la entrada.
    const std::vector<int> depth = computeDepths(d);
    int boss = -1;
    for (const Room& room : d.rooms) {
        if (room.id == 0 || room.neighbours.size() != 1) continue;
        if (boss < 0 || depth[room.id] > depth[boss]) boss = room.id;
    }
    for (Room& room : d.rooms) room.depth = depth[room.id];
    if (boss < 0) return d;  // La validación lo rechazará

    d.rooms[boss].type = RoomType::Boss;
    // Sala de respiro justo antes del jefe.
    const int beforeBoss = d.rooms[boss].neighbours.front();
    if (beforeBoss != 0) d.rooms[beforeBoss].type = RoomType::Rest;

    // Callejones sin salida = tesoro, salvo los que salen de la entrada: ahí se cogería sin pelear y habría que
    // limitarse a entrar y salir. El resto, combate; un élite si hay sitio.
    std::vector<int> combatRooms;
    for (Room& room : d.rooms) {
        if (room.type != RoomType::Combat) continue;
        if (room.neighbours.size() == 1 && room.neighbours.front() != 0) {
            room.type = RoomType::Treasure;
        } else {
            combatRooms.push_back(room.id);
        }
    }
    if (combatRooms.size() >= 3) {
        d.rooms[combatRooms[rng.range(0, static_cast<int>(combatRooms.size()) - 1)]].type = RoomType::Elite;
    }
    return d;
}

} // namespace

const char* roomTypeName(RoomType type) {
    switch (type) {
        case RoomType::Entrance: return "Entrada";
        case RoomType::Combat: return "Combate";
        case RoomType::Elite: return "Elite";
        case RoomType::Treasure: return "Tesoro";
        case RoomType::Rest: return "Respiro";
        case RoomType::Boss: return "Jefe";
    }
    return "?";
}

char roomTypeSymbol(RoomType type) {
    switch (type) {
        case RoomType::Entrance: return 'E';
        case RoomType::Combat: return 'C';
        case RoomType::Elite: return '!';
        case RoomType::Treasure: return 'T';
        case RoomType::Rest: return 'R';
        case RoomType::Boss: return 'J';
    }
    return '?';
}

const Room* Dungeon::bossRoom() const {
    for (const Room& room : rooms) {
        if (room.type == RoomType::Boss) return &room;
    }
    return nullptr;
}

int Dungeon::roomAt(int x, int y) const {
    for (const Room& room : rooms) {
        if (room.x == x && room.y == y) return room.id;
    }
    return -1;
}

Dungeon generateDungeon(std::uint64_t seed, const DungeonConfig& config) {
    Dungeon last;
    for (int attempt = 0; attempt < config.maxAttempts; ++attempt) {
        last = buildOnce(seed, attempt, config);
        if (validateDungeon(last, config).ok) return last;
    }
    return last;
}

ValidationResult validateDungeon(const Dungeon& d, const DungeonConfig& cfg) {
    ValidationResult result;
    auto fail = [&](const std::string& msg) {
        result.ok = false;
        result.errors.push_back(msg);
    };

    const int count = static_cast<int>(d.rooms.size());
    if (count < cfg.minRooms || count > cfg.maxRooms) {
        fail("Numero de salas fuera de rango: " + std::to_string(count));
    }
    if (count == 0 || d.rooms[0].type != RoomType::Entrance) {
        fail("La sala 0 debe ser la entrada");
        return result;
    }

    const std::vector<int> depth = computeDepths(d);
    for (int i = 0; i < count; ++i) {
        if (depth[i] < 0) fail("Sala inalcanzable: " + std::to_string(i));
    }

    int bosses = 0;
    int maxDepth = 0;
    for (const Room& room : d.rooms) {
        if (room.type == RoomType::Boss) ++bosses;
        maxDepth = std::max(maxDepth, depth[room.id]);
    }
    if (bosses != 1) {
        fail("Debe haber exactamente un jefe, hay " + std::to_string(bosses));
        return result;
    }
    const Room& boss = *d.bossRoom();
    if (boss.neighbours.size() != 1) fail("La sala del jefe debe tener una sola entrada");
    if (depth[boss.id] < cfg.minBossDepth) fail("El jefe esta demasiado cerca de la entrada");
    if (depth[boss.id] != maxDepth) fail("El jefe no esta en la sala mas alejada");
    return result;
}

std::string renderAscii(const Dungeon& d) {
    int minX = d.rooms.empty() ? 0 : d.rooms[0].x;
    int maxX = 0;
    int maxY = 0;
    for (const Room& room : d.rooms) {
        minX = std::min(minX, room.x);
        maxX = std::max(maxX, room.x);
        maxY = std::max(maxY, room.y);
    }
    std::ostringstream out;
    for (int y = 0; y <= maxY; ++y) {
        std::string roomsLine;
        std::string linksLine;
        for (int x = minX; x <= maxX; ++x) {
            const int id = d.roomAt(x, y);
            if (id < 0) {
                roomsLine += "    ";
                linksLine += "    ";
                continue;
            }
            const Room& room = d.rooms[id];
            roomsLine += '[';
            roomsLine += roomTypeSymbol(room.type);
            roomsLine += ']';
            const int right = d.roomAt(x + 1, y);
            roomsLine += (right >= 0 && areLinked(room, right)) ? '-' : ' ';
            const int below = d.roomAt(x, y + 1);
            linksLine += (below >= 0 && areLinked(room, below)) ? " |  " : "    ";
        }
        out << roomsLine << '\n';
        if (y < maxY) out << linksLine << '\n';
    }
    return out.str();
}

} // namespace forge
