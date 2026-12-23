// NPC del pueblo en el primer MVP (GDD bloque 8, Paola 23 dic): cinco vecinos con los que se habla con E. Quién es cada
// uno y qué dice según lo que pasa en la partida (la grieta, las zonas de enemigos, la madera que llevas…). El horario y
// las reacciones a la noche y la lluvia llegan con el ciclo de día y noche. Nombres y frases PROVISIONALES.
#pragma once

#include "forge/Export.h"

#include <string>
#include <vector>

namespace forge {

enum class VillagerRole { Smith, Merchant, Keeper, Carpenter, Scout, Count };

struct VillagerDef {
    VillagerRole role = VillagerRole::Scout;
    std::string id;      // «vigia»: lo que escribe el script del mapa
    std::string name;    // Rótulo sobre su cabeza
    std::string prompt;  // Aviso de la tecla E, sin la tecla
};
FORGECORE_API const std::vector<VillagerDef>& villagers();
FORGECORE_API const VillagerDef* findVillager(const std::string& id);

// Una zona de enemigos, tal como la ve el vigía.
struct VillagerSight {
    std::string name;
    double meters = 0;  // Desde el vigía
    int level = 1;
    int alive = 0;
    bool waves = false;  // Zona por oleadas: duerme hasta que te acercas
};

// Lo que un vecino puede saber de la partida.
struct VillagerNews {
    bool smithHasNews = false;  // Hay arma por elegir o encargo por cerrar
    bool hasAxe = true;
    int pineLogs = 0, oakLogs = 0;
    int carpentry = 1;          // Nivel de carpintería
    int stored = 0;             // Materiales en el almacén
    int coins = 0;
    double combatLevel = 1;
    int riftLevel = 1;
    double riftClosedSeconds = 0;  // 0: abierta
    std::vector<VillagerSight> zones;
};

struct VillagerLine {
    std::string text;
    int zone = -1;  // Índice de la zona de la que habla (se gira hacia ella)
    bool rift = false;  // Habla de la grieta
};
// talk: cuántas veces se le ha hablado ya. El vigía va contando la grieta y las zonas, de la más cercana a la más lejana.
FORGECORE_API VillagerLine villagerLine(VillagerRole role, const VillagerNews& news, int talk);

} // namespace forge
