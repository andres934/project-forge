// Generador de mazmorras de anomalía (GDD 7.1, 7.5 y Parte IV).
// Primeras etapas: el juego monta la mazmorra con un kit de salas reutilizables
// y la valida con reglas fijas. Todo es determinista a partir de la semilla.
#pragma once

#include "forge/Export.h"
#include <cstdint>
#include <string>
#include <vector>

namespace forge {

enum class RoomType {
    Entrance,  // Entrada desde la grieta de anomalía
    Combat,    // Sala con enemigos
    Elite,     // Combate con un élite
    Treasure,  // Cofre o materiales
    Rest,      // Respiro antes de seguir
    Boss,      // Sala del jefe, siempre la más alejada
};

FORGECORE_API const char* roomTypeName(RoomType type);
FORGECORE_API char roomTypeSymbol(RoomType type);

struct Room {
    int id = 0;
    int x = 0;  // Posición en la rejilla de salas
    int y = 0;
    RoomType type = RoomType::Combat;
    int depth = 0;  // Salas desde la entrada por el camino más corto
    std::vector<int> neighbours;
};

// Cifras ilustrativas y configurables (PROVISIONAL, Parte IV: 6–10 salas).
struct DungeonConfig {
    int minRooms = 6;
    int maxRooms = 10;
    int gridSize = 6;            // Rejilla cuadrada donde caben las salas
    int minBossDepth = 4;        // Salas mínimas entre la entrada y el jefe
    double branchChance = 0.35;  // Probabilidad de abrir un pasillo lateral
    double loopChance = 0.10;    // Probabilidad de unir dos salas ya vecinas
    int maxAttempts = 50;        // Reintentos con subsemillas si una generación no valida
};

struct Dungeon {
    std::uint64_t seed = 0;
    int attempt = 0;  // Subsemilla que produjo esta mazmorra
    std::vector<Room> rooms;

    FORGECORE_API const Room* bossRoom() const;
    FORGECORE_API int roomAt(int x, int y) const;  // -1 si no hay sala
};

struct ValidationResult {
    bool ok = true;
    std::vector<std::string> errors;
};

// Genera una mazmorra válida o, si no lo consigue en maxAttempts, la última probada.
FORGECORE_API Dungeon generateDungeon(std::uint64_t seed, const DungeonConfig& config = {});

// Reglas de validación de 7.1: conexa, número de salas, jefe al final, etc.
FORGECORE_API ValidationResult validateDungeon(const Dungeon& dungeon, const DungeonConfig& config = {});

// Plano en texto para depurar y para enseñar al equipo de diseño.
FORGECORE_API std::string renderAscii(const Dungeon& dungeon);

} // namespace forge
