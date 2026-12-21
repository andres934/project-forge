// Comercio (GDD bloque 9, hito 11): una sola moneda y un comerciante de pueblo con existencias fijas. Compra de todo
// al 50 % de su valor, que depende del tier (por sus materiales), la calidad y la rareza; vende lo básico a precio
// fijo y repone cada día de juego. La prima por escasez llega con el mundo vivo (MVP1.5).
// Comprar materiales para fabricar y vender nunca debe dar beneficio: lo vigila un test.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Crafting.h"
#include "forge/Inventory.h"
#include "forge/Presets.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace forge {

enum class WareKind { Material, Tool, Supply };

struct Ware {
    WareKind kind = WareKind::Material;
    std::string id;
    int price = 1;
    int stock = -1;  // Por reposición; negativo = siempre hay
};

struct TradeConfig {
    double sellRate = 0.5;           // Lo que paga el comerciante sobre el valor (9.2)
    double restockSeconds = 3600;    // Un día de juego: hasta que haya día y noche, tiempo jugado
    // Valor de cada material. El del equipo y las herramientas sale de sus materiales y el trabajo.
    std::map<std::string, double> materialValues = {
        {"Mineral de cobre", 3}, {"Mineral de estano", 3}, {"Restos de bronce", 3}, {"Lingote de bronce", 10},
        {"Carbon", 4}, {"Mineral de hierro", 8}, {"Lingote de acero", 28},
        {"Tronco de pino", 3}, {"Tablon de pino", 2}, {"Tronco de roble", 6}, {"Tablon de roble", 4},
        {"Hueso", 4}, {"Resina", 8}, {"Esquirla de cuarzo", 16}, {"Colmillo de jabali", 5}, {"Colmillo de lobo", 6},
        {"Cota de cuero", 40}, {"Esquirla de anomalia", 10}, {"Nucleo de anomalia", 80},
    };
    double unknownValue = 2;         // Botín sin valor propio todavía
    double planValue = 100;          // Planos que no vende
    double craftMarkup = 1.25;       // El trabajo de fabricar un objeto
    std::array<double, 6> rarityValue{1.0, 1.3, 1.8, 3.0, 6.0, 25.0};  // Común … Único
    double qualityValueMin = 0.85, qualityValueMax = 1.15;
    // Lo que vende (9.4): ni acero, ni equipo, ni nada T2.
    std::vector<Ware> wares = {
        {WareKind::Tool, "pico_bronce", 40, -1},
        {WareKind::Tool, "hacha_bronce", 40, -1},
        {WareKind::Supply, kMinorPotion, 25, 5},
        {WareKind::Material, "Carbon", 12, 10},
        {WareKind::Material, "Lingote de bronce", 30, 10},
        {WareKind::Supply, "Plano: Corte fino de pino", 60, 1},
        {WareKind::Supply, "Plano: Carbon vegetal", 60, 1},
        {WareKind::Supply, "Plano: Aleacion cuidada de bronce", 120, 1},
    };
};

// Lo que se guarda del comercio.
struct TradeState {
    int coins = 0;                      // No se pierden al morir (2.6)
    double sinceRestock = 0;            // s de juego jugado
    std::map<std::string, int> bought;  // Unidades compradas desde la última reposición
};

// ---- Valor ----

FORGECORE_API double materialValue(const std::string& id, const TradeConfig& cfg = {});
FORGECORE_API double supplyValue(const std::string& id, const TradeConfig& cfg = {});  // Lo que cuesta en la tienda
FORGECORE_API double gearValue(const GearItem& item, const TradeConfig& cfg = {});
FORGECORE_API int sellPrice(double value, int count, const TradeConfig& cfg = {});  // Al menos 1

// ---- Comprar y vender ----

enum class TradeBlock { None, NotSold, NoCoins, NoStock, NotFound, Worn, InPreset, Known };
struct TradeResult {
    TradeBlock block = TradeBlock::None;
    int coins = 0;   // Pagadas o cobradas
    int count = 0;
    bool toStorage = false;  // Comprado, pero no cabía en el inventario
    bool ok() const { return block == TradeBlock::None; }
};
FORGECORE_API const char* tradeBlockText(TradeBlock b);

// Unidades que quedan de un producto (negativo = siempre hay).
FORGECORE_API int stockLeft(const TradeState& t, const Ware& w);
FORGECORE_API const Ware* findWare(const std::string& id, const TradeConfig& cfg);
FORGECORE_API TradeBlock checkBuy(const TradeState& t, const Ware& w, int count, const Belongings& b, const CraftLog& log);
FORGECORE_API TradeResult buy(TradeState& t, const std::string& id, int count, Belongings& b, ToolBelt& tools, const CraftLog& log,
                              const TradeConfig& cfg = {}, const InventoryConfig& inventory = {});

// En el pueblo se vende tanto lo que llevas como lo que hay en el almacén; de los suministros, primero lo guardado.
FORGECORE_API TradeResult sellMaterial(TradeState& t, const std::string& id, int count, Belongings& b, const TradeConfig& cfg = {});
FORGECORE_API TradeResult sellSupply(TradeState& t, const std::string& id, int count, Belongings& b, const TradeConfig& cfg = {});
// Ni lo que llevas puesto ni lo que forma parte de un conjunto guardado.
FORGECORE_API TradeResult sellGear(TradeState& t, int uid, Belongings& b, const PresetList& presets, const TradeConfig& cfg = {});

// Tiempo jugado; true si acaba de reponer.
FORGECORE_API bool tickRestock(TradeState& t, double playedSeconds, const TradeConfig& cfg = {});

// El herrero solo regala la herramienta básica a quien no puede pagarla: una rotura nunca bloquea el avance (9.4).
FORGECORE_API bool deservesFreeTool(const TradeState& t, const std::string& toolId, const TradeConfig& cfg = {});

// ---- Usar un suministro ----

struct PotionConfig {
    double healShare = 0.35;       // De la vida máxima
    double drinkSeconds = 0.8;     // Un golpe recibido lo interrumpe y no gasta la poción
    double cooldownSeconds = 12;   // Entre pociones
};
// Aprende el plano y lo gasta. false si no lo tienes o ya lo sabías.
FORGECORE_API bool learnPlan(const std::string& id, Belongings& b, CraftLog& log);
FORGECORE_API bool spendSupply(Belongings& b, const std::string& id);  // Solo del inventario

} // namespace forge
