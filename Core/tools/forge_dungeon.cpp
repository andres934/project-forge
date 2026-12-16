// Herramienta de línea de órdenes para probar el generador de mazmorras.
//   forge_dungeon <semilla>          dibuja una mazmorra
//   forge_dungeon --lote <cantidad>  genera muchas y resume estadísticas
#include "forge/DungeonGenerator.h"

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

int main(int argc, char** argv) {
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
