#include "forge/Trade.h"

#include <algorithm>
#include <cmath>

namespace forge {

// ---------------------------------------------------------------- Valor

double materialValue(const std::string& id, const TradeConfig& cfg) {
    const auto it = cfg.materialValues.find(id);
    return it == cfg.materialValues.end() ? cfg.unknownValue : it->second;
}

double supplyValue(const std::string& id, const TradeConfig& cfg) {
    const Ware* w = findWare(id, cfg);
    if (w) return w->price;
    const SupplyDef* d = findSupply(id);
    return d && d->kind == SupplyKind::Plan ? cfg.planValue : cfg.unknownValue;
}

double gearValue(const GearItem& item, const TradeConfig& cfg) {
    double base = 0;
    if (const RecipeDef* r = findRecipe(item.def)) {
        for (const MaterialStack& m : r->inputs) base += materialValue(m.id, cfg) * m.count;
    }
    if (base <= 0) base = cfg.unknownValue;
    const double quality = cfg.qualityValueMin + (cfg.qualityValueMax - cfg.qualityValueMin) * std::clamp(item.quality, 0.0, 1.0);
    return base * cfg.craftMarkup * quality * cfg.rarityValue[static_cast<std::size_t>(item.rarity)];
}

int sellPrice(double value, int count, const TradeConfig& cfg) {
    if (count <= 0) return 0;
    return std::max(1, static_cast<int>(std::floor(value * cfg.sellRate * count + 1e-9)));
}

// ---------------------------------------------------------------- Comprar

const char* tradeBlockText(TradeBlock b) {
    switch (b) {
        case TradeBlock::None: return "";
        case TradeBlock::NotSold: return "El comerciante no vende eso";
        case TradeBlock::NoCoins: return "No te llegan las monedas";
        case TradeBlock::NoStock: return "Agotado hasta que reponga";
        case TradeBlock::NotFound: return "No tienes eso";
        case TradeBlock::Worn: return "Lo llevas puesto";
        case TradeBlock::InPreset: return "Forma parte de un conjunto guardado";
        case TradeBlock::Known: return "Ya tienes ese plano";
    }
    return "?";
}

int stockLeft(const TradeState& t, const Ware& w) {
    if (w.stock < 0) return -1;
    const auto it = t.bought.find(w.id);
    return std::max(0, w.stock - (it == t.bought.end() ? 0 : it->second));
}

const Ware* findWare(const std::string& id, const TradeConfig& cfg) {
    for (const Ware& w : cfg.wares) {
        if (w.id == id) return &w;
    }
    return nullptr;
}

TradeBlock checkBuy(const TradeState& t, const Ware& w, int count, const Belongings& b, const CraftLog& log) {
    if (count <= 0) return TradeBlock::NotFound;
    const SupplyDef* supply = w.kind == WareKind::Supply ? findSupply(w.id) : nullptr;
    if (supply && supply->kind == SupplyKind::Plan &&
        (log.plans.count(supply->recipe) > 0 || countOf(b.supplies.carried, w.id) + countOf(b.supplies.stored, w.id) > 0)) {
        return TradeBlock::Known;
    }
    const int left = stockLeft(t, w);
    if (left >= 0 && left < count) return TradeBlock::NoStock;
    return static_cast<long long>(w.price) * count > t.coins ? TradeBlock::NoCoins : TradeBlock::None;
}

TradeResult buy(TradeState& t, const std::string& id, int count, Belongings& b, ToolBelt& tools, const CraftLog& log, const TradeConfig& cfg,
                const InventoryConfig& inventory) {
    TradeResult r;
    const Ware* w = findWare(id, cfg);
    if (!w) {
        r.block = TradeBlock::NotSold;
        return r;
    }
    if (w->kind == WareKind::Tool) count = std::min(count, 1);  // Solo cabe una de cada
    r.block = checkBuy(t, *w, count, b, log);
    if (!r.ok()) return r;
    switch (w->kind) {
        case WareKind::Material: b.materials.store(w->id, count); break;
        case WareKind::Tool: tools.give(w->id); break;
        case WareKind::Supply: r.toStorage = addSupply(b, w->id, count, inventory) < count; break;
    }
    r.count = count;
    r.coins = w->price * count;
    t.coins -= r.coins;
    if (w->stock >= 0) t.bought[w->id] += count;
    return r;
}

// ---------------------------------------------------------------- Vender

TradeResult sellMaterial(TradeState& t, const std::string& id, int count, Belongings& b, const TradeConfig& cfg) {
    TradeResult r;
    if (count <= 0 || !b.materials.spend(id, count)) {
        r.block = TradeBlock::NotFound;
        return r;
    }
    r.count = count;
    r.coins = sellPrice(materialValue(id, cfg), count, cfg);
    t.coins += r.coins;
    return r;
}

TradeResult sellSupply(TradeState& t, const std::string& id, int count, Belongings& b, const TradeConfig& cfg) {
    TradeResult r;
    if (count <= 0 || countOf(b.supplies.carried, id) + countOf(b.supplies.stored, id) < count) {
        r.block = TradeBlock::NotFound;
        return r;
    }
    r.count = count;
    r.coins = sellPrice(supplyValue(id, cfg), count, cfg);
    for (MaterialList* list : {&b.supplies.stored, &b.supplies.carried}) {
        for (MaterialStack& s : *list) {
            if (s.id != id) continue;
            const int taken = std::min(s.count, count);
            s.count -= taken;
            count -= taken;
        }
        std::erase_if(*list, [](const MaterialStack& s) { return s.count <= 0; });
    }
    t.coins += r.coins;
    return r;
}

TradeResult sellGear(TradeState& t, int uid, Belongings& b, const PresetList& presets, const TradeConfig& cfg) {
    TradeResult r;
    const GearItem* item = b.gear.find(uid);
    if (!item) r.block = TradeBlock::NotFound;
    else if (b.loadout.wears(uid)) r.block = TradeBlock::Worn;
    else if (inPreset(presets, uid)) r.block = TradeBlock::InPreset;
    if (!r.ok()) return r;
    r.count = 1;
    r.coins = sellPrice(gearValue(*item, cfg), 1, cfg);
    b.gear.remove(uid);
    t.coins += r.coins;
    return r;
}

bool tickRestock(TradeState& t, double playedSeconds, const TradeConfig& cfg) {
    t.sinceRestock += std::max(0.0, playedSeconds);
    if (cfg.restockSeconds <= 0 || t.sinceRestock < cfg.restockSeconds) return false;
    t.sinceRestock = std::fmod(t.sinceRestock, cfg.restockSeconds);
    t.bought.clear();
    return true;
}

bool deservesFreeTool(const TradeState& t, const std::string& toolId, const TradeConfig& cfg) {
    const Ware* w = findWare(toolId, cfg);
    return !w || t.coins < w->price;
}

// ---------------------------------------------------------------- Suministros

bool spendSupply(Belongings& b, const std::string& id) {
    for (MaterialStack& s : b.supplies.carried) {
        if (s.id != id || s.count <= 0) continue;
        --s.count;
        std::erase_if(b.supplies.carried, [](const MaterialStack& m) { return m.count <= 0; });
        return true;
    }
    return false;
}

bool learnPlan(const std::string& id, Belongings& b, CraftLog& log) {
    const SupplyDef* d = findSupply(id);
    if (!d || d->kind != SupplyKind::Plan || log.plans.count(d->recipe) > 0 || !spendSupply(b, id)) return false;
    log.plans.insert(d->recipe);
    return true;
}

} // namespace forge
