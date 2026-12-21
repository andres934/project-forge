// Herramienta de línea de órdenes para probar el generador de mazmorras.
//   forge_dungeon <semilla>          dibuja una mazmorra
//   forge_dungeon --lote <cantidad>  genera muchas y resume estadísticas
//   forge_dungeon --svg <semilla>    plano con medidas, enemigos, cofres y trampas (dibujo en la salida estándar)
#include "forge/DungeonGenerator.h"
#include "forge/DungeonLayout.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>

using namespace forge;

static void printDungeon(const Dungeon& d) {
    std::cout << "Semilla " << d.seed << " (intento " << d.attempt << "), " << d.rooms.size() << " salas\n\n";
    std::cout << renderAscii(d) << "\n";
    std::cout << "E entrada  C combate  ! elite  T tesoro  R respiro  J jefe\n";
    const ValidationResult v = validateDungeon(d);
    std::cout << (v.ok ? "Valida\n" : "NO valida\n");
    for (const auto& e : v.errors) std::cout << "  - " << e << "\n";
}

static const char* roomColor(RoomType t) {
    switch (t) {
        case RoomType::Entrance: return "#5b4b8a";
        case RoomType::Combat: return "#4a5568";
        case RoomType::Elite: return "#8a5a2b";
        case RoomType::Treasure: return "#8f7a1f";
        case RoomType::Rest: return "#2f6f5e";
        case RoomType::Boss: return "#7a2436";
    }
    return "#444";
}

static void printSvg(std::uint64_t seed) {
    const BuiltDungeon d = buildDungeon(seed, 4);
    double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
    for (const PlacedRoom& r : d.layout.rooms) {
        x0 = std::min(x0, r.x - r.width / 2 - 300);
        x1 = std::max(x1, r.x + r.width / 2 + 300);
        y0 = std::min(y0, r.y - r.depth / 2 - 300);
        y1 = std::max(y1, r.y + r.depth / 2 + 300);
    }
    std::cout << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='" << x0 << " " << y0 << " " << x1 - x0 << " " << y1 - y0
              << "' width='" << (x1 - x0) / 20 << "' height='" << (y1 - y0) / 20 << "'>\n<rect x='" << x0 << "' y='" << y0 << "' width='"
              << x1 - x0 << "' height='" << y1 - y0 << "' fill='#14141a'/>\n";
    auto box = [](double x, double y, double sx, double sy, double yaw, const char* fill) {
        std::cout << "<rect x='" << -sx / 2 << "' y='" << -sy / 2 << "' width='" << sx << "' height='" << sy << "' transform='translate(" << x
                  << " " << y << ") rotate(" << yaw << ")' fill='" << fill << "'/>\n";
    };
    for (const LayoutPiece& p : d.layout.pieces) {
        if (p.kind == PieceKind::Floor) box(p.x, p.y, p.sx, p.sy, p.yaw, p.room >= 0 ? roomColor(d.layout.rooms[static_cast<std::size_t>(p.room)].type) : "#39404d");
    }
    for (const TrapPlate& t : d.layout.traps) box(t.x, t.y, t.sx, t.sy, 0, "#d9534f");
    for (const LayoutPiece& p : d.layout.pieces) {
        if (p.z - p.sz / 2 > 180) continue;
        if (p.kind == PieceKind::Wall) box(p.x, p.y, p.sx, p.sy, p.yaw, "#c9ccd4");
        if (p.kind == PieceKind::Column) box(p.x, p.y, p.sx, p.sy, 45, "#c9ccd4");
        if (p.kind == PieceKind::Rubble) box(p.x, p.y, p.sx, p.sy, 0, "#8d8f96");
        if (p.kind == PieceKind::Crystal) box(p.x, p.y, p.sx, p.sy, 45, "#b98cff");
    }
    for (const PlacedPassage& p : d.layout.passages) box(p.sealX, p.sealY, 100, p.width, p.yaw, p.boss ? "#ff5470" : "#9d6bff");
    for (const EnemySpawn& e : d.layout.enemies) {
        std::cout << "<circle cx='" << e.x << "' cy='" << e.y << "' r='" << (e.enemy == "larva" ? 45 : 70) << "' fill='"
                  << (e.eliteTraits.empty() ? "#ff9f43" : "#ffe14d") << "'/>\n";
    }
    for (const ChestSpot& c : d.layout.chests) box(c.at.x, c.at.y, 160, 160, 0, "#ffd84d");
    for (const LayoutPoint& p : {d.layout.entryRift, d.layout.exitRift}) box(p.x, p.y, 60, 300, p.yaw, "#e0c3ff");
    for (const PlacedRoom& r : d.layout.rooms) {
        std::cout << "<text x='" << r.x << "' y='" << r.y - r.depth / 2 - 130 << "' font-family='sans-serif' font-size='210' fill='#fff' text-anchor='middle'>"
                  << roomTypeName(r.type) << (r.encounter.empty() ? "" : ": ") << r.encounter << "</text>\n";
    }
    std::cout << "</svg>\n";
}

int main(int argc, char** argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--svg") == 0) {
        printSvg(std::strtoull(argv[2], nullptr, 10));
        return 0;
    }
    if (argc >= 3 && std::strcmp(argv[1], "--lote") == 0) {
        const int count = std::atoi(argv[2]);
        std::map<int, int> sizes;
        std::map<int, int> bossDepths;
        int invalid = 0;
        int retries = 0;
        for (int seed = 0; seed < count; ++seed) {
            const Dungeon d = generateDungeon(static_cast<std::uint64_t>(seed));
            if (!validateDungeon(d).ok) ++invalid;
            retries += d.attempt;
            ++sizes[static_cast<int>(d.rooms.size())];
            if (const Room* boss = d.bossRoom()) ++bossDepths[boss->depth];
        }
        std::cout << count << " mazmorras, " << invalid << " invalidas, " << retries << " reintentos en total\n";
        std::cout << "Salas:";
        for (auto [k, v] : sizes) std::cout << " " << k << "=" << v;
        std::cout << "\nDistancia al jefe:";
        for (auto [k, v] : bossDepths) std::cout << " " << k << "=" << v;
        std::cout << "\n";
        return invalid == 0 ? 0 : 1;
    }
    const std::uint64_t seed = argc >= 2 ? std::strtoull(argv[1], nullptr, 10) : 1;
    printDungeon(generateDungeon(seed));
    return 0;
}
