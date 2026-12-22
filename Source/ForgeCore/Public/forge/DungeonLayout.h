// Plano con medidas de la mazmorra (GDD 7.1, hito 13). DungeonGenerator decide qué salas hay y cómo se unen; aquí ese
// grafo pasa a ser un kit de piezas colocadas: suelos, muros, techos, columnas, escombros y cristales, más los
// encuentros de enemigos, los cofres y las trampas. El motor solo pone cada pieza en su sitio.
// Todo sale de la semilla: la misma mazmorra vuelve a ser idéntica entre intentos y al recargar la partida (7.5).
// Lo que no cumple las reglas de 7.1 (todo alcanzable, sitio para esquivar, sin huecos) se regenera antes de enseñarse.
// Medidas en cm, con el suelo en z = 0. Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/DungeonGenerator.h"
#include "forge/Export.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace forge {

// ---- Kit de piezas ----

enum class PieceKind { Floor, Wall, Ceiling, Column, Rubble, Crystal, Count };
FORGECORE_API const char* pieceKindName(PieceKind k);

struct LayoutPiece {
    PieceKind kind = PieceKind::Floor;
    double x = 0, y = 0, z = 0;     // Centro
    double sx = 0, sy = 0, sz = 0;  // Tamaño (en las columnas y cristales, sx = sy = diámetro)
    double yaw = 0;                 // Grados
    int room = -1;                  // -1 en los pasillos
};

// ---- Encuentros ----

struct EncounterMember {
    std::string enemy;  // Clave estable: saqueador, duelista, lanzador, rompemuros, jabali, lobo, larva
    int count = 1;
    std::string eliteTraits;  // Con rasgos, es un élite (5.3)
};
struct EncounterTemplate {
    std::string name;
    std::vector<EncounterMember> members;
};

struct RoomSize {
    double min = 0, max = 0;  // Lado, en pasos de sizeStep
    double height = 0;
};

struct LayoutConfig {
    double cell = 4000;           // Distancia entre centros de salas vecinas
    double sizeStep = 200;
    double wall = 100;            // Grosor de muros, suelos y techos
    double corridorWidth = 500, corridorHeight = 450;
    // Por tipo de sala, en el orden de RoomType: entrada, combate, élite, tesoro, respiro y jefe (arena fija).
    std::array<RoomSize, 6> sizes{{{1400, 1400, 600}, {2000, 2800, 700}, {2200, 2800, 700}, {1400, 1800, 600}, {1400, 1600, 600}, {3200, 3200, 1100}}};
    double chamfer = 400;         // Esquinas cortadas en las salas grandes: la cámara no se encaja en ellas
    double chamferMinSide = 2000;
    double columnMin = 120, columnMax = 160;
    double minCombatSide = 2000;  // Mínimo de una sala con enemigos
    double clearRadius = 500;     // Centro libre de obstáculos para esquivar
    double doorClear = 600;       // Ningún enemigo más cerca de una entrada
    double spawnGap = 220;        // Entre enemigos, y de estos a las paredes y columnas
    double trapChance = 0.35;     // Placa de púas en un pasillo (nunca en el primero ni en el del jefe)
    double trapLength = 300;
    int levelEveryRooms = 3;      // Un nivel más cada tantas salas de profundidad
    int bossLevelBonus = 1;
    double agentRadius = 60;      // Con lo que se comprueba que todo es alcanzable
    int maxAttempts = 20;

    std::vector<EncounterTemplate> combat = {
        {"Banda de saqueadores", {{"saqueador", 4, ""}}},
        {"Saqueadores con lanzador", {{"saqueador", 3, ""}, {"lanzador", 1, ""}}},
        {"Duelista y su escolta", {{"duelista", 1, ""}, {"saqueador", 2, ""}}},
        {"Manada de lobos", {{"lobo", 3, ""}}},
        {"Nido de larvas", {{"larva", 7, ""}}},
        {"Jabali entre larvas", {{"jabali", 1, ""}, {"larva", 3, ""}}},
        {"Rompemuros y vigia", {{"rompemuros", 1, ""}, {"lanzador", 1, ""}}},
    };
    std::vector<EncounterTemplate> elite = {
        {"Caudillo saqueador", {{"saqueador", 1, "Caudillo"}, {"saqueador", 4, ""}}},
        {"Rompemuros acorazado", {{"rompemuros", 1, "Acorazado"}, {"saqueador", 2, ""}}},
        {"Duelista frenetico", {{"duelista", 1, "Frenetico"}, {"larva", 3, ""}}},
    };
    // Guardián PROVISIONAL de la arena hasta que llegue la bestia de la anomalía (hito 14).
    EncounterTemplate guardian = {"Guardian de la grieta", {{"rompemuros", 1, "Inamovible, Vengativo"}, {"larva", 4, ""}}};
};

// ---- Resultado ----

struct PlacedRoom {
    int id = 0;
    RoomType type = RoomType::Combat;
    double x = 0, y = 0;                       // Centro
    double width = 0, depth = 0, height = 0;   // Interior (X, Y, Z)
    double chamfer = 0;
    std::string encounter;                     // Nombre de la plantilla; vacío si no hay enemigos
};

struct PlacedPassage {
    int from = 0, to = 0;       // from es la sala más cercana a la entrada
    bool boss = false;
    double x = 0, y = 0;        // Centro del pasillo
    double length = 0;          // De pared a pared
    double yaw = 0;             // Dirección de from a to: 0, 90, 180 o -90
    double width = 0, height = 0;
    double sealX = 0, sealY = 0;  // Sello en la boca de la sala from
};

struct EnemySpawn {
    int room = 0;
    std::string enemy;
    int level = 1;
    std::string eliteTraits;
    double x = 0, y = 0, yaw = 0;
};

struct TrapPlate {
    double x = 0, y = 0, sx = 0, sy = 0;
    double phase = 0;  // s de desfase de su ciclo
};

struct LayoutPoint {
    double x = 0, y = 0, yaw = 0;
};
struct ChestSpot {
    int room = 0;
    LayoutPoint at;
};

struct DungeonLayout {
    std::vector<PlacedRoom> rooms;  // En el orden de Dungeon::rooms
    std::vector<PlacedPassage> passages;
    std::vector<LayoutPiece> pieces;
    std::vector<EnemySpawn> enemies;
    std::vector<ChestSpot> chests;  // Tesoros y el de la arena, que aparece al completarla
    std::vector<TrapPlate> traps;
    LayoutPoint entry;       // Donde se aparece al entrar y al morir antes de llegar al jefe
    LayoutPoint entryRift;   // Grieta de vuelta, en la pared libre de la entrada
    LayoutPoint bossDoor;    // Reaparición en la puerta del jefe
    LayoutPoint exitRift;    // Grieta que se abre en la arena al completarla

    // Sala que contiene el punto; -1 en los pasillos y fuera.
    FORGECORE_API int roomAt(double x, double y) const;
    // Pasillo que contiene el punto; -1 si no está en ninguno.
    FORGECORE_API int passageAt(double x, double y) const;
};

struct BuiltDungeon {
    Dungeon plan;
    DungeonLayout layout;
    int level = 1;
};

FORGECORE_API DungeonLayout layoutDungeon(const Dungeon& plan, int level, const LayoutConfig& cfg = {});
// Reglas de 7.1 sobre las medidas: tamaños mínimos, centro libre, sin solapes, sin huecos y todo alcanzable andando.
FORGECORE_API ValidationResult validateLayout(const Dungeon& plan, const DungeonLayout& layout, const LayoutConfig& cfg = {});
// Plano y medidas ya validados. Con la misma semilla, nivel y configuración sale siempre lo mismo.
FORGECORE_API BuiltDungeon buildDungeon(std::uint64_t seed, int level, const DungeonConfig& plan = {}, const LayoutConfig& cfg = {});

// ---- Trampa de púas ----

enum class TrapPhase { Safe, Warning, Active };
struct TrapConfig {
    double safeSeconds = 2.2;
    double warningSeconds = 0.9;
    double activeSeconds = 0.6;
    double damageShare = 0.18;  // De la vida máxima. No da XP de defensa: si no, se podría entrenar en ella
};
FORGECORE_API TrapPhase trapPhase(double seconds, const TrapPlate& plate, const TrapConfig& cfg = {});

} // namespace forge
