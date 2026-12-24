#include "forge/Crafting.h"

#include <algorithm>

namespace forge {

// ---------------------------------------------------------------- Recetas

const char* stationName(CraftStation s) {
    switch (s) {
        case CraftStation::Furnace: return "Horno";
        case CraftStation::Anvil: return "Yunque";
        case CraftStation::Bench: return "Banco de carpintero";
    }
    return "?";
}

const std::vector<RecipeDef>& recipeCatalog() {
    // PROVISIONAL (GDD, Parte IV, «Recetas de MVP1»). La hoja de bronce, la empuñadura de pino de una mano y los
    // guanteletes de bronce piden nivel 1 en vez de 5, 3 y 3: son las piezas de la primera arma, a elección del jugador, y
    // con los niveles del catálogo la espada pedía unos 100 lingotes.
    static const std::vector<RecipeDef> catalog = [] {
        std::vector<RecipeDef> c;
        const std::string bronze = "Lingote de bronce", steel = "Lingote de acero", leather = "Cuero curtido", pine = "Tablon de pino", oak = "Tablon de roble";
        auto material = [&](const char* id, const char* name, CraftStation st, Skill sk, int tier, int level, MaterialList in, const std::string& out, int count,
                            bool plan = false) {
            c.push_back({id, name, st, sk, CraftKind::Processing, tier, level, std::move(in), CraftOutput::Material, out, count, plan});
        };
        auto tool = [&](const char* id, int tier, int level, MaterialList in) {
            c.push_back({id, findTool(id)->name, CraftStation::Anvil, Skill::Smithing, CraftKind::Equipment, tier, level, std::move(in), CraftOutput::Tool, id, 1, false});
        };
        auto gear = [&](const char* id, int level, MaterialList in, bool plan = false) {
            const GearDef* d = findGear(id);
            const bool grip = d->slot == GearSlot::Grip;
            const bool part = grip || d->slot == GearSlot::Blade;
            c.push_back({id, d->name, grip ? CraftStation::Bench : CraftStation::Anvil, grip ? Skill::Carpentry : Skill::Smithing,
                         part ? CraftKind::Component : CraftKind::Equipment, d->tier, level, std::move(in), CraftOutput::Gear, id, 1, plan});
        };
        material("lingote_bronce", "Lingote de bronce", CraftStation::Furnace, Skill::Smithing, 1, 1, {{"Mineral de cobre", 1}, {"Mineral de estano", 1}}, bronze, 1);
        material("refundir_bronce", "Refundir restos de bronce", CraftStation::Furnace, Skill::Smithing, 1, 1, {{"Restos de bronce", 3}}, bronze, 1);
        // Planos convencionales básicos que vende el comerciante (hito 11): aprovechan mejor los materiales, pero ninguno hace
        // falta para avanzar (1.2.4.1).
        material("aleacion_cuidada", "Aleacion cuidada de bronce", CraftStation::Furnace, Skill::Smithing, 1, 5, {{"Mineral de cobre", 2}, {"Mineral de estano", 2}, {"Carbon", 1}}, bronze, 3, true);
        material("carbon_vegetal", "Carbon vegetal", CraftStation::Furnace, Skill::Smithing, 1, 5, {{"Tronco de pino", 3}}, "Carbon", 1, true);
        material("lingote_acero", "Lingote de acero", CraftStation::Furnace, Skill::Smithing, 2, 20, {{"Mineral de hierro", 2}, {"Carbon", 1}}, steel, 1);

        gear("hoja_bronce", 1, {{bronze, 4}});
        tool("pico_bronce", 1, 1, {{bronze, 2}, {pine, 1}});
        tool("hacha_bronce", 1, 1, {{bronze, 2}, {pine, 1}});
        gear("guanteletes_bronce", 1, {{bronze, 3}});
        gear("brazales_bronce", 5, {{bronze, 2}});
        gear("yelmo_bronce", 8, {{bronze, 3}});
        gear("grebas_bronce", 10, {{bronze, 4}});
        gear("hombreras_bronce", 12, {{bronze, 3}});
        gear("coraza_bronce", 14, {{bronze, 6}});
        // Armadura ligera: cuero del comerciante y un poco de bronce, en el yunque, hasta que llegue la artesanía (MVP1.1).
        gear("brazales_cuero", 2, {{leather, 2}, {bronze, 1}});
        gear("capucha_cuero", 3, {{leather, 2}});
        gear("botas_cuero", 4, {{leather, 3}, {bronze, 1}});
        gear("hombreras_cuero", 5, {{leather, 2}, {bronze, 1}});
        gear("chaleco_cuero", 6, {{leather, 5}, {bronze, 1}});
        gear("brazales_placas", 10, {{bronze, 3}});
        gear("yelmo_placas", 12, {{bronze, 5}});
        gear("grebas_placas", 14, {{bronze, 6}});
        gear("hombreras_placas", 16, {{bronze, 5}});
        gear("coraza_placas", 18, {{bronze, 9}});
        tool("pico_acero", 2, 20, {{steel, 2}, {oak, 1}});
        tool("hacha_acero", 2, 20, {{steel, 2}, {oak, 1}});
        gear("guanteletes_acero", 22, {{steel, 3}});
        gear("hoja_acero", 24, {{steel, 4}});
        gear("brazales_acero", 23, {{steel, 2}});
        gear("yelmo_acero", 26, {{steel, 3}});
        gear("grebas_acero", 28, {{steel, 4}});
        gear("hombreras_acero", 30, {{steel, 3}});
        gear("coraza_acero", 32, {{steel, 6}});
        gear("hoja_anomalia", 30, {{steel, 4}, {"Nucleo de anomalia", 1}}, true);

        material("tablones_pino", "Tablones de pino", CraftStation::Bench, Skill::Carpentry, 1, 1, {{"Tronco de pino", 1}}, pine, 2);
        material("corte_fino_pino", "Corte fino de pino", CraftStation::Bench, Skill::Carpentry, 1, 5, {{"Tronco de pino", 1}}, pine, 3, true);
        material("tablones_roble", "Tablones de roble", CraftStation::Bench, Skill::Carpentry, 2, 20, {{"Tronco de roble", 1}}, oak, 2);
        gear("empunadura_pino_una_mano", 1, {{pine, 2}});
        gear("empunadura_pino_mano_y_media", 6, {{pine, 3}});
        gear("empunadura_pino_dos_manos", 9, {{pine, 4}});
        gear("empunadura_roble_una_mano", 22, {{oak, 2}});
        gear("empunadura_roble_mano_y_media", 25, {{oak, 3}});
        gear("empunadura_roble_dos_manos", 28, {{oak, 4}});
        gear("empunadura_ancestral", 30, {{oak, 4}, {"Resina", 1}}, true);
        return c;
    }();
    return catalog;
}

const RecipeDef* findRecipe(const std::string& id) {
    for (const RecipeDef& r : recipeCatalog()) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

std::vector<const RecipeDef*> recipesOf(CraftStation s) {
    std::vector<const RecipeDef*> out;
    for (const RecipeDef& r : recipeCatalog()) {
        if (r.station == s) out.push_back(&r);
    }
    return out;
}

int CraftLog::total(CraftKind kind) const {
    int sum = 0;
    for (const auto& [id, count] : made) {
        const RecipeDef* r = findRecipe(id);
        if (r && r->kind == kind) sum += count;
    }
    return sum;
}

// ---------------------------------------------------------------- Requisitos

namespace {
MaterialList unitCost(const RecipeDef& r, const std::string& supplement) {
    MaterialList cost = r.inputs;
    if (!supplement.empty()) addMaterials(cost, supplement, 1);
    return cost;
}

bool forArmour(const RecipeDef& r) {
    const GearDef* d = r.output == CraftOutput::Gear ? findGear(r.outputId) : nullptr;
    return d && isArmour(d->slot);
}
} // namespace

PropertyType supplementProperty(const std::string& material, bool armour) {
    if (material == "Hueso") return armour ? PropertyType::Poise : PropertyType::Impact;
    if (material == "Resina") return armour ? PropertyType::Stamina : PropertyType::AttackSpeed;
    if (material == "Esquirla de cuarzo" && !armour) return PropertyType::CritChance;
    return PropertyType::Count;
}

std::vector<std::string> supplementsFor(const RecipeDef& r) {
    std::vector<std::string> out;
    if (r.output != CraftOutput::Gear) return out;
    for (const char* m : {"Hueso", "Resina", "Esquirla de cuarzo"}) {
        if (supplementProperty(m, forArmour(r)) != PropertyType::Count) out.push_back(m);
    }
    return out;
}

CraftCheck checkCraft(const RecipeDef& r, const std::string& supplement, const Progression& p, const Expedition& bag, const CraftLog& log) {
    CraftCheck c;
    c.maxUnits = 999;
    for (const MaterialStack& m : unitCost(r, supplement)) {
        const int have = bag.available(m.id);
        c.maxUnits = std::min(c.maxUnits, have / std::max(1, m.count));
        if (have < m.count) c.missing.push_back({m.id, m.count - have});
    }
    if (!log.knows(r)) c.block = CraftBlock::Plan;
    else if (p.level(r.skill) < r.level) c.block = CraftBlock::Level;
    else if (!supplement.empty() && (r.output != CraftOutput::Gear || supplementProperty(supplement, forArmour(r)) == PropertyType::Count)) c.block = CraftBlock::Supplement;
    else if (c.maxUnits <= 0) c.block = CraftBlock::Materials;
    return c;
}

// ---------------------------------------------------------------- Tiradas

double craftMastery(const RecipeDef& r, int level, double preciseShare, const CraftingConfig& cfg) {
    return std::max(0, level - r.level) + std::clamp(preciseShare, 0.0, 1.0) * cfg.preciseMastery + cfg.stationMastery;
}

std::array<double, 4> rarityChances(double mastery, const CraftingConfig& cfg) {
    const double t = std::clamp(mastery / std::max(1.0, cfg.masteryForBest), 0.0, 1.0);
    std::array<double, 4> out{};
    double sum = 0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = std::max(0.0, cfg.rarityAtLevel[i] + (cfg.rarityAtBest[i] - cfg.rarityAtLevel[i]) * t);
        sum += out[i];
    }
    if (sum <= 0) return {1, 0, 0, 0};
    for (double& v : out) v /= sum;
    return out;
}

bool uniquePossible(const RecipeDef& r, int level, const CraftingConfig& cfg) { return r.level >= level - cfg.uniqueLevelWindow; }

GearItem rollGear(const RecipeDef& r, int level, double preciseShare, const std::string& supplement, Random& rng, const CraftingConfig& cfg,
                  const GearConfig& gear) {
    GearItem item;
    item.def = r.outputId;
    item.crafted = true;
    const double mastery = craftMastery(r, level, preciseShare, cfg);

    // Primero el Único, con probabilidad fija; después el reparto convencional.
    if (rng.chance(cfg.uniqueChance) && uniquePossible(r, level, cfg)) {
        item.rarity = Rarity::Unique;
    } else {
        const std::array<double, 4> chances = rarityChances(mastery, cfg);
        double roll = rng.unit();
        std::size_t i = 0;
        while (i + 1 < chances.size() && roll >= chances[i]) roll -= chances[i++];
        item.rarity = static_cast<Rarity>(static_cast<int>(Rarity::Uncommon) + static_cast<int>(i));
    }

    if (item.rarity == Rarity::Unique) {
        item.quality = cfg.uniqueQualityMin + (1.0 - cfg.uniqueQualityMin) * rng.unit();
    } else {
        const double t = std::clamp(mastery / std::max(1.0, cfg.masteryForBest), 0.0, 1.0);
        const double centre = cfg.qualityBase + cfg.qualityMastery * t + cfg.qualityPrecise * std::clamp(preciseShare, 0.0, 1.0);
        item.quality = std::clamp(centre + (rng.unit() * 2.0 - 1.0) * cfg.qualitySpread, 0.0, 1.0);
    }

    // El suplementario solo inclina el sorteo de las propiedades.
    const GearDef* def = findGear(r.outputId);
    rollProperties(item, rng, supplementProperty(supplement, def && isArmour(def->slot)), cfg.supplementWeight, gear);
    return item;
}

// ---------------------------------------------------------------- Trabajo en la estación

CraftRun::CraftRun(const RecipeDef& r, int units, int level, const CraftingConfig& cfg) : cfg_(cfg) {
    processing_ = r.kind == CraftKind::Processing;
    work_.strikes = r.kind == CraftKind::Component ? cfg.componentStrikes : cfg.equipmentStrikes;
    unit_ = 1;
    units_ = std::max(1, units);
    active_ = true;
    begin(level);
}

void CraftRun::begin(int level) {
    elapsed_ = 0;
    strikePending_ = true;
    if (!processing_) run_ = GatherRun(work_, ToolDef{}, level, cfg_.strikes);
}

CraftRun::Step CraftRun::tick(double dt) {
    Step step;
    if (!active_) return step;
    if (!processing_) {
        const GatherRun::Step s = run_.tick(dt);
        step.strikesStarted = s.strikesStarted;
        step.impacts = s.impacts;
        step.unitDone = s.completed;
        return step;
    }
    if (strikePending_) {
        strikePending_ = false;
        step.strikesStarted = 1;
    }
    const bool before = elapsed_ < cfg_.processSeconds;
    elapsed_ += std::max(0.0, dt);
    step.unitDone = before && elapsed_ >= cfg_.processSeconds;
    return step;
}

PreciseResult CraftRun::press() { return active_ && !processing_ ? run_.press() : PreciseResult::Ignored; }

bool CraftRun::next(int level) {
    if (!active_ || unit_ >= units_) {
        active_ = false;
        return false;
    }
    ++unit_;
    begin(level);
    return true;
}

double CraftRun::progress() const {
    if (!processing_) return run_.progress();
    return cfg_.processSeconds > 0 ? std::clamp(elapsed_ / cfg_.processSeconds, 0.0, 1.0) : 1.0;
}

// ---------------------------------------------------------------- Resultado

CraftOutcome completeCraft(const RecipeDef& r, const std::string& supplement, double preciseShare, const Progression& p, Expedition& bag,
                           ToolBelt& tools, GearBag& gear, CraftLog& log, Random& rng, const CraftingConfig& cfg, const GearConfig& gearCfg,
                           const ExperienceConfig& xp) {
    CraftOutcome out;
    if (!checkCraft(r, supplement, p, bag, log).ok()) return out;
    for (const MaterialStack& m : unitCost(r, supplement)) bag.spend(m.id, m.count);
    out.ok = true;

    const int processedBefore = log.total(CraftKind::Processing);
    const int componentsBefore = log.total(CraftKind::Component);
    const int objectsBefore = log.total(CraftKind::Equipment);
    out.firstTime = log.made[r.id]++ == 0;

    switch (r.output) {
        case CraftOutput::Material:
            out.material = r.outputId;
            out.materialCount = r.outputCount;
            bag.store(r.outputId, r.outputCount);
            break;
        case CraftOutput::Tool:
            out.toolId = r.outputId;
            tools.give(r.outputId);
            break;
        case CraftOutput::Gear: {
            const GearItem item = rollGear(r, p.level(r.skill), preciseShare, supplement, rng, cfg, gearCfg);
            out.rarity = item.rarity;
            out.gearUid = gear.add(item);
            break;
        }
    }

    CraftUnit unit;
    unit.rarity = static_cast<int>(out.rarity);
    unit.execution = preciseShare >= 0.999 ? Execution::Perfect : preciseShare >= 0.5 ? Execution::Precise : Execution::Normal;
    out.awards = xpForCraft(p, {r.skill, r.kind, r.tier, {unit}}, xp);

    auto milestone = [&](double amount, const std::string& text) {
        if (amount > 0) out.awards.push_back({r.skill, amount, XpSource::Milestone});
        out.milestones.push_back(text);
    };
    if (out.firstTime) milestone(cfg.firstRecipeXp, "Primera vez: " + r.name);
    auto every = [&](CraftKind kind, int before, int step, double amount, const char* what) {
        const int now = log.total(kind);
        if (step > 0 && now / step > before / step) milestone(amount, std::to_string(now / step * step) + " " + what);
    };
    every(CraftKind::Processing, processedBefore, cfg.processedEvery, cfg.processedXp, "materiales procesados");
    every(CraftKind::Component, componentsBefore, cfg.componentsEvery, cfg.componentsXp, "componentes fabricados");
    every(CraftKind::Equipment, objectsBefore, cfg.objectsEvery, cfg.objectsXp, "objetos fabricados");
    if (out.rarity >= Rarity::Epic && log.rarities.insert(static_cast<int>(out.rarity)).second) {
        const double amount = out.rarity == Rarity::Unique ? cfg.firstUniqueXp : out.rarity == Rarity::Legendary ? cfg.firstLegendaryXp : cfg.firstEpicXp;
        milestone(amount, std::string("Primer objeto ") + rarityName(out.rarity));
    }
    return out;
}

} // namespace forge
