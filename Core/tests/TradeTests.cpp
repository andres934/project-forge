#include "Test.h"

#include "forge/Trade.h"

#include <array>

using namespace forge;

namespace {
struct Market {
    Expedition materials;
    GearBag gear;
    Loadout loadout;
    Supplies supplies;
    ToolBelt tools;
    CraftLog log;
    TradeState trade;
    PresetList presets{};
    Belongings all{materials, gear, loadout, supplies};
    TradeResult purchase(const std::string& id, int count = 1) { return buy(trade, id, count, all, tools, log); }
};
} // namespace

TEST_CASE("Comercio: el comerciante solo vende lo basico, nunca acero, equipo ni nada T2") {
    const TradeConfig cfg;
    for (const char* tool : {"pico_bronce", "hacha_bronce"}) CHECK(findWare(tool, cfg) && findWare(tool, cfg)->stock < 0);
    for (const Ware& w : cfg.wares) {
        CHECK(findGear(w.id) == nullptr);
        if (w.kind == WareKind::Tool) CHECK(findTool(w.id) && findTool(w.id)->tier == 1);
        if (w.kind == WareKind::Material) CHECK(cfg.materialValues.count(w.id) == 1);
        if (w.kind != WareKind::Supply) continue;
        const SupplyDef* d = findSupply(w.id);
        CHECK(d != nullptr);
        if (d && d->kind == SupplyKind::Plan) CHECK(findRecipe(d->recipe)->tier == 1 && findRecipe(d->recipe)->needsPlan);
    }
    // Nada de lo que hace falta para avanzar está tras un plano.
    for (const char* id : {"lingote_bronce", "hoja_bronce", "tablones_pino", "empunadura_pino_una_mano", "lingote_acero", "hoja_acero"}) {
        CHECK(!findRecipe(id)->needsPlan);
    }
}

TEST_CASE("Comercio: todo lo que vende cuesta mas de lo que paga por ello") {
    const TradeConfig cfg;
    for (const Ware& w : cfg.wares) {
        if (w.kind == WareKind::Material) CHECK(sellPrice(materialValue(w.id, cfg), 1, cfg) < w.price);
        if (w.kind == WareKind::Supply) CHECK(sellPrice(supplyValue(w.id, cfg), 1, cfg) < w.price);
    }
}

TEST_CASE("Comercio: comprar materiales para fabricar y vender nunca da beneficio, ni con el mejor dominio") {
    const TradeConfig cfg;
    const std::array<double, 4> best = rarityChances(1000);
    const double unique = CraftingConfig{}.uniqueChance;
    double rarity = unique * cfg.rarityValue[5];
    for (std::size_t i = 0; i < best.size(); ++i) rarity += (1 - unique) * best[i] * cfg.rarityValue[i + 1];

    // Lo que no vende se cuenta por lo que pagaría por ello: gastarlo es dejar de venderlo.
    int checked = 0;
    for (const RecipeDef& r : recipeCatalog()) {
        double cost = 0;
        bool bought = false;
        for (const MaterialStack& m : r.inputs) {
            const Ware* w = findWare(m.id, cfg);
            bought = bought || w;
            cost += m.count * (w ? w->price : materialValue(m.id, cfg) * cfg.sellRate);
        }
        if (!bought || r.output == CraftOutput::Tool) continue;
        const GearItem perfect{0, r.outputId, 1.0, Rarity::Common};
        const double value = r.output == CraftOutput::Material ? materialValue(r.outputId, cfg) * r.outputCount : gearValue(perfect, cfg) * rarity;
        CHECK(value * cfg.sellRate < cost);
        ++checked;
    }
    CHECK(checked > 0);
}

TEST_CASE("Comercio: comprar gasta monedas y existencias, y repone cada dia de juego") {
    Market m;
    CHECK(m.purchase(kMinorPotion).block == TradeBlock::NoCoins);
    m.trade.coins = 1000;
    const TradeConfig cfg;
    const Ware& potion = *findWare(kMinorPotion, cfg);
    CHECK(m.purchase(kMinorPotion, potion.stock).ok());
    CHECK(m.trade.coins == 1000 - potion.price * potion.stock);
    CHECK(countOf(m.supplies.carried, kMinorPotion) == potion.stock);
    CHECK(m.purchase(kMinorPotion).block == TradeBlock::NoStock);
    CHECK(m.purchase("Lingote de bronce", 2).ok() && countOf(m.materials.secured(), "Lingote de bronce") == 2);
    CHECK(m.purchase("Lingote de acero").block == TradeBlock::NotSold);
    CHECK(!tickRestock(m.trade, cfg.restockSeconds - 1));
    CHECK(tickRestock(m.trade, 2));
    CHECK(m.purchase(kMinorPotion).ok());
}

TEST_CASE("Comercio: las herramientas basicas no se agotan y quien no puede pagarlas las recibe del herrero") {
    Market m;
    CHECK(deservesFreeTool(m.trade, "pico_bronce"));
    m.trade.coins = 100;
    CHECK(!deservesFreeTool(m.trade, "pico_bronce"));
    CHECK(m.purchase("pico_bronce", 3).count == 1);
    CHECK(m.tools.has("pico_bronce") && m.trade.coins == 60);
    CHECK(m.purchase("pico_bronce").ok());
}

TEST_CASE("Comercio: vender paga la mitad del valor segun material, calidad y rareza") {
    Market m;
    const TradeConfig cfg;
    m.materials.store("Lingote de bronce", 5);
    CHECK(sellMaterial(m.trade, "Lingote de bronce", 6, m.all).block == TradeBlock::NotFound);
    CHECK(sellMaterial(m.trade, "Lingote de bronce", 5, m.all).coins == 25);
    CHECK(m.trade.coins == 25 && m.materials.available("Lingote de bronce") == 0);

    GearItem common{0, "hoja_bronce", 0.5, Rarity::Common}, rare = common, fine = common, steel = common;
    rare.rarity = Rarity::Rare;
    fine.quality = 1.0;
    steel.def = "hoja_acero";
    CHECK(gearValue(rare, cfg) > gearValue(common, cfg));
    CHECK(gearValue(fine, cfg) > gearValue(common, cfg));
    CHECK(gearValue(steel, cfg) > gearValue(common, cfg));
}

TEST_CASE("Comercio: no se vende lo puesto ni lo que esta en un conjunto") {
    Market m;
    const int worn = addGear(m.all, GearItem{0, "hoja_bronce"});
    const int saved = addGear(m.all, GearItem{0, "hoja_bronce"});
    const int spare = addGear(m.all, GearItem{0, "hoja_bronce"});
    m.loadout[GearSlot::Blade] = saved;
    m.presets[0] = makePreset(m.loadout, WeaponFamily::Gauntlets, AbilityBook{});
    m.loadout[GearSlot::Blade] = worn;
    CHECK(sellGear(m.trade, worn, m.all, m.presets).block == TradeBlock::Worn);
    CHECK(sellGear(m.trade, saved, m.all, m.presets).block == TradeBlock::InPreset);
    CHECK(storeGear(m.all, spare) == MoveResult::Ok);
    CHECK(sellGear(m.trade, spare, m.all, m.presets).ok());
    CHECK(m.gear.find(spare) == nullptr && m.trade.coins > 0);
    CHECK(sellGear(m.trade, spare, m.all, m.presets).block == TradeBlock::NotFound);
}

TEST_CASE("Planos: se compran, se aprenden gastandolos y sin aprender se pueden vender") {
    Market m;
    m.trade.coins = 1000;
    const std::string plan = planItem("corte_fino_pino");
    const RecipeDef& r = *findRecipe("corte_fino_pino");
    CHECK(!m.log.knows(r));
    CHECK(!learnPlan(plan, m.all, m.log));
    CHECK(m.purchase(plan).ok());
    CHECK(m.purchase(plan).block == TradeBlock::Known);
    CHECK(sellSupply(m.trade, plan, 1, m.all).ok());
    CHECK(tickRestock(m.trade, 1e6));
    CHECK(m.purchase(plan).ok() && learnPlan(plan, m.all, m.log));
    CHECK(m.log.knows(r) && m.supplies.carried.empty());
    CHECK(tickRestock(m.trade, 1e6));
    CHECK(m.purchase(plan).block == TradeBlock::Known);
}
