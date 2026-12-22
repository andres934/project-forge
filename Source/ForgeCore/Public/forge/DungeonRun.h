// Mazmorra en curso (GDD 2.6, 2.8, 7.3 y 7.5, hito 13): la grieta abierta o cerrada, las salas limpias, los sellos,
// la puerta del jefe, los cofres y lo que se gana al completarla. Los intentos y la bolsa siguen en forge::Expedition.
// Una sala con enemigos sella la salida hacia las siguientes hasta limpiarla; volver atrás siempre se puede, menos en
// la arena, que se cierra durante el combate.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Crafting.h"
#include "forge/DungeonLayout.h"
#include "forge/Export.h"
#include "forge/Loot.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace forge {

struct DungeonRunConfig {
    int level = 4;                 // Rango de la zona donde está la grieta (7.2)
    double reopenSeconds = 600;    // s de juego jugado hasta la siguiente, tras completarla
    double abandonedSeconds = 120; // Tras salir sin completarla o agotar los intentos
    DungeonConfig plan;
    LayoutConfig layout;
};

// Lo que se guarda en la partida.
struct DungeonRunState {
    bool active = false;
    std::uint64_t seed = 0;       // De la mazmorra en curso o, si no hay, de la próxima (0 = sin sortear)
    int level = 0;
    std::set<int> visited, cleared, chests;
    bool completed = false;
    double elapsed = 0;           // s dentro
    double closedLeft = 0;        // s hasta que la grieta se vuelva a abrir
    int completedTotal = 0;
};

class FORGECORE_API DungeonRun {
public:
    explicit DungeonRun(DungeonRunConfig cfg = {}) : cfg_(std::move(cfg)) {}

    // ---- La grieta ----
    bool active() const { return state_.active; }
    bool riftOpen() const { return !state_.active && state_.closedLeft <= 0; }
    double closedLeft() const { return state_.closedLeft; }
    int level() const { return state_.active ? state_.level : cfg_.level; }
    void seedNext(std::uint64_t seed) { if (!state_.active) state_.seed = seed; }
    void reopen() { state_.closedLeft = 0; }
    // Genera la mazmorra con la semilla pendiente. false si la grieta está cerrada.
    bool enter();
    // Sale, completada o no: la mazmorra desaparece y la próxima será otra.
    void leave();
    // Tiempo jugado; true si la grieta acaba de abrirse.
    bool tick(double playedSeconds);

    // ---- Dentro ----
    const BuiltDungeon& dungeon() const { return built_; }
    bool hasEnemies(int room) const;
    bool visited(int room) const { return state_.visited.count(room) > 0; }
    bool cleared(int room) const { return state_.cleared.count(room) > 0; }
    bool completed() const { return state_.completed; }
    int bossRoom() const;
    // Pisar una sala; las que no tienen enemigos quedan limpias al llegar. true si es la primera vez.
    bool visit(int room);
    // Han caído todos los de la sala. true si con ello se completa la mazmorra.
    bool clearRoom(int room);
    // ¿Se puede pasar por este pasillo?
    bool passageOpen(int passage) const;
    // Puerta del jefe: se abre a mano, se cierra al entrar en la arena y también si el jefe gana.
    bool canOpenBossDoor() const;
    void openBossDoor() { if (canOpenBossDoor()) bossDoorOpen_ = true; }
    void engageBoss() { if (!state_.completed) bossEngaged_ = true; }
    bool bossEngaged() const { return bossEngaged_; }
    void playerDied() { bossDoorOpen_ = false; bossEngaged_ = false; }
    // El de la arena solo se abre con la mazmorra completada.
    bool chestAvailable(int room) const;
    bool openChest(int room);  // false si ya estaba abierto o aún no se puede

    const DungeonRunState& state() const { return state_; }
    // Vuelve a levantar la misma mazmorra desde la partida.
    void restore(const DungeonRunState& saved);
    const DungeonRunConfig& config() const { return cfg_; }

private:
    void build();

    DungeonRunConfig cfg_;
    DungeonRunState state_;
    BuiltDungeon built_;
    bool bossDoorOpen_ = false;
    bool bossEngaged_ = false;
};

// ---- Recompensas (2.8): materiales siempre; luego equipo, menos veces un arma y aún menos un plano ----

struct DungeonRewardConfig {
    std::vector<LootDrop> always = {{"Lingote de bronce", 3, 5, 1.0}, {"Esquirla de anomalia", 3, 5, 1.0}, {kCoinItem, 25, 45, 1.0}};
    double coreChance = 0.35;                                          // Núcleo de anomalía, para las recetas especiales
    double gearChance = 0.45, weaponChance = 0.20, planChance = 0.06;
    std::vector<std::string> gear = {"Armadura pesada de bronce"};     // Nombres del botín de enemigos (forge/Gear.h)
    std::vector<std::string> weapons = {"Espada de bronce", "Guanteletes grandes de bronce"};
    std::vector<std::string> plans = {"hoja_anomalia", "empunadura_ancestral"};  // Recetas; no repite las sabidas
    // Cofres de las salas de tesoro.
    std::vector<LootDrop> chest = {{"Lingote de bronce", 1, 2, 1.0}, {"Esquirla de anomalia", 1, 2, 0.7}, {kCoinItem, 8, 16, 1.0}, {kMinorPotion, 1, 1, 0.5}};
    double chestGearChance = 0.12;
};
FORGECORE_API std::vector<LootItem> rollDungeonReward(Random& rng, const CraftLog& known, const DungeonRewardConfig& cfg = {});
FORGECORE_API std::vector<LootItem> rollTreasureChest(Random& rng, const DungeonRewardConfig& cfg = {});

} // namespace forge
