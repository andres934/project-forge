#include "forge/Gear.h"

#include <algorithm>

namespace forge {

const char* gearSlotName(GearSlot s) {
    switch (s) {
        case GearSlot::Gauntlets: return "Guanteletes";
        case GearSlot::Blade: return "Hoja";
        case GearSlot::Grip: return "Empunadura";
        case GearSlot::Head: return "Cabeza";
        case GearSlot::Shoulders: return "Hombros";
        case GearSlot::Chest: return "Torso";
        case GearSlot::Arms: return "Brazos";
        case GearSlot::Legs: return "Piernas";
        case GearSlot::Count: break;
    }
    return "?";
}

const char* gearSlotKey(GearSlot s) {
    switch (s) {
        case GearSlot::Gauntlets: return "guanteletes";
        case GearSlot::Blade: return "hoja";
        case GearSlot::Grip: return "empunadura";
        case GearSlot::Head: return "cabeza";
        case GearSlot::Shoulders: return "hombros";
        case GearSlot::Chest: return "torso";
        case GearSlot::Arms: return "brazos";
        case GearSlot::Legs: return "piernas";
        case GearSlot::Count: break;
    }
    return "?";
}

bool isArmour(GearSlot s) {
    return s == GearSlot::Head || s == GearSlot::Shoulders || s == GearSlot::Chest || s == GearSlot::Arms || s == GearSlot::Legs;
}

const char* rarityName(Rarity r) {
    switch (r) {
        case Rarity::Common: return "comun";
        case Rarity::Uncommon: return "poco comun";
        case Rarity::Rare: return "raro";
        case Rarity::Epic: return "epico";
        case Rarity::Legendary: return "legendario";
        case Rarity::Unique: return "unico";
    }
    return "?";
}

int propertyCount(Rarity r) { return std::clamp(static_cast<int>(r), 0, 5); }

const std::array<PropertyDef, kPropertyCount>& propertyCatalog() {
    // Sin penetración: ningún enemigo tiene defensa todavía y sería una propiedad muerta.
    static const std::array<PropertyDef, kPropertyCount> catalog = {{
        {PropertyType::CritChance, "prob_critico", "Probabilidad de critico", true, true, 0.01, 0.03, 0.15},
        {PropertyType::CritDamage, "dano_critico", "Dano critico", true, true, 0.05, 0.12, 0.50},
        {PropertyType::AttackSpeed, "velocidad", "Velocidad de ataque", true, true, 0.02, 0.05, 0.15},
        {PropertyType::Impact, "impacto", "Impacto", true, true, 0.04, 0.10, 0.30},
        {PropertyType::Cooldown, "enfriamiento", "Reduccion de enfriamiento", true, true, 0.02, 0.05, 0.20},
        {PropertyType::BlockStability, "bloqueo", "Estabilidad al bloquear", true, true, 0.02, 0.05, 0.12},
        {PropertyType::Defence, "defensa", "Defensa", false, false, 2, 5, 30},
        {PropertyType::Health, "vida", "Vida", false, false, 5, 15, 100},
        {PropertyType::Stamina, "estamina", "Estamina", false, false, 4, 10, 60},
        {PropertyType::StaminaRegen, "recuperacion", "Recuperacion de estamina", false, false, 0.5, 1.5, 8},
        {PropertyType::Poise, "aguante", "Aguante a los golpes", false, false, 2, 5, 25},
    }};
    return catalog;
}

const PropertyDef& propertyDef(PropertyType t) {
    return propertyCatalog()[std::min(static_cast<std::size_t>(t), kPropertyCount - 1)];
}

const std::vector<GearDef>& gearCatalog() {
    static const std::vector<GearDef> catalog = [] {
        // PROVISIONAL. Nivel de equipo por tier: T1 = 1, T2 = 20. Conjunto completo: 35 de defensa y 12 de peso en bronce,
        // 56 y 15 en acero. Además de defensa, cada pieza da siempre una estadística propia.
        using T = PropertyType;
        std::vector<GearDef> c = {
            {"guanteletes_bronce", "Guanteletes de bronce", GearSlot::Gauntlets, 1, 1, 0, 1.0, {}},
            {"guanteletes_acero", "Guanteletes de acero", GearSlot::Gauntlets, 2, 20, 0, 1.3, {}},
            {"yelmo_bronce", "Yelmo de bronce", GearSlot::Head, 1, 1, 6, 2.0, {{T::Poise, 5}}},
            {"hombreras_bronce", "Hombreras de bronce", GearSlot::Shoulders, 1, 1, 5, 1.8, {{T::Impact, 0.05}}},
            {"coraza_bronce", "Coraza de bronce", GearSlot::Chest, 1, 1, 12, 4.5, {{T::Health, 20}}},
            {"brazales_bronce", "Brazales de bronce", GearSlot::Arms, 1, 1, 4, 1.2, {{T::BlockStability, 0.04}}},
            {"grebas_bronce", "Grebas de bronce", GearSlot::Legs, 1, 1, 8, 2.5, {{T::Stamina, 10}}},
            // Ligera: 18 de defensa y 5 de peso, con guanteletes o espada queda en clase ligera. Destaca en estamina.
            {"capucha_cuero", "Capucha ligera", GearSlot::Head, 1, 1, 3, 0.6, {{T::StaminaRegen, 1}}, ArmourStyle::Light},
            {"hombreras_cuero", "Hombreras de cuero", GearSlot::Shoulders, 1, 1, 3, 0.8, {{T::Stamina, 6}}, ArmourStyle::Light},
            {"chaleco_cuero", "Chaleco de cuero", GearSlot::Chest, 1, 1, 6, 1.8, {{T::Stamina, 12}}, ArmourStyle::Light},
            {"brazales_cuero", "Brazales de cuero", GearSlot::Arms, 1, 1, 2, 0.6, {{T::StaminaRegen, 0.5}}, ArmourStyle::Light},
            {"botas_cuero", "Botas de cuero", GearSlot::Legs, 1, 1, 4, 1.2, {{T::StaminaRegen, 1.5}}, ArmourStyle::Light},
            // Pesada: 50 de defensa y 18 de peso, clase pesada ya sin arma. Destaca en vida, aguante y bloqueo.
            {"yelmo_placas", "Yelmo de placas", GearSlot::Head, 1, 1, 9, 3.0, {{T::Poise, 8}}, ArmourStyle::Heavy},
            {"hombreras_placas", "Hombreras de placas", GearSlot::Shoulders, 1, 1, 8, 2.8, {{T::Health, 15}}, ArmourStyle::Heavy},
            {"coraza_placas", "Coraza de placas", GearSlot::Chest, 1, 1, 16, 6.6, {{T::Health, 35}}, ArmourStyle::Heavy},
            {"brazales_placas", "Brazales de placas", GearSlot::Arms, 1, 1, 6, 1.8, {{T::BlockStability, 0.06}}, ArmourStyle::Heavy},
            {"grebas_placas", "Grebas de placas", GearSlot::Legs, 1, 1, 11, 3.8, {{T::Poise, 6}}, ArmourStyle::Heavy},
            {"yelmo_acero", "Yelmo de acero", GearSlot::Head, 2, 20, 10, 2.5, {{T::Poise, 8}}},
            {"hombreras_acero", "Hombreras de acero", GearSlot::Shoulders, 2, 20, 8, 2.25, {{T::Impact, 0.08}}},
            {"coraza_acero", "Coraza de acero", GearSlot::Chest, 2, 20, 19, 5.6, {{T::Health, 35}}},
            {"brazales_acero", "Brazales de acero", GearSlot::Arms, 2, 20, 6, 1.5, {{T::BlockStability, 0.06}}},
            {"grebas_acero", "Grebas de acero", GearSlot::Legs, 2, 20, 13, 3.15, {{T::Stamina, 16}}},
        };
        for (const BladePart& b : bladeCatalog()) c.push_back({b.id, b.name, GearSlot::Blade, b.tier, b.tier >= 2 ? 20 : 1, 0, b.weight, {}});
        for (const GripPart& g : gripCatalog()) c.push_back({g.id, g.name, GearSlot::Grip, g.tier, g.tier >= 2 ? 20 : 1, 0, g.weight, {}});
        return c;
    }();
    return catalog;
}

const GearDef* findGear(const std::string& id) {
    for (const GearDef& d : gearCatalog()) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

Skill equipSkill(GearSlot s) { return isArmour(s) ? Skill::Defence : Skill::Attack; }

const char* qualityName(double q) {
    if (q < 0.25) return "basta";
    if (q < 0.5) return "correcta";
    if (q < 0.75) return "buena";
    return q < 0.95 ? "excelente" : "perfecta";
}

double baseMultiplier(const GearItem& item, const GearConfig& cfg) {
    const double q = cfg.qualityMin + (cfg.qualityMax - cfg.qualityMin) * std::clamp(item.quality, 0.0, 1.0);
    return q * (item.rarity == Rarity::Unique ? cfg.uniqueBase : 1.0);
}

void rollProperties(GearItem& item, Random& rng, PropertyType favoured, double favouredWeight, const GearConfig& cfg) {
    const GearDef* def = findGear(item.def);
    const bool armour = def && isArmour(def->slot);
    const double growth = 1.0 + cfg.propertyTierGrowth * ((def ? def->tier : 1) - 1);
    std::vector<const PropertyDef*> pool;
    for (const PropertyDef& d : propertyCatalog()) {
        if (d.weapon != armour) pool.push_back(&d);
    }
    item.properties.clear();
    for (int n = propertyCount(item.rarity); n > 0 && !pool.empty(); --n) {
        auto weight = [&](const PropertyDef* d) { return d->type == favoured ? favouredWeight : 1.0; };
        double total = 0;
        for (const PropertyDef* d : pool) total += weight(d);
        double roll = rng.unit() * total;
        std::size_t i = 0;
        while (i + 1 < pool.size() && roll >= weight(pool[i])) roll -= weight(pool[i++]);
        const PropertyDef& d = *pool[i];
        item.properties.push_back({d.type, (d.min + (d.max - d.min) * rng.unit()) * growth});
        pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(i));
    }
    item.revealed = item.properties.empty();
}

std::vector<GearItem> rollGearDrop(const std::string& lootItem, bool elite, const Progression& p, Random& rng, const GearDropConfig& drops,
                                   const GearConfig& cfg) {
    std::vector<GearItem> out;
    const auto source = std::find_if(drops.sources.begin(), drops.sources.end(), [&](const GearDropSource& s) { return s.item == lootItem; });
    if (source == drops.sources.end() || source->parts.empty()) return out;
    std::vector<std::string> parts = source->parts;
    if (source->pickOne) parts = {parts[static_cast<std::size_t>(rng.range(0, static_cast<int>(parts.size()) - 1))]};

    for (const std::string& id : parts) {
        const GearDef* def = findGear(id);
        if (!def) continue;
        GearItem item;
        item.def = id;
        if (rng.chance(drops.uniqueChance) && def->level >= p.level(equipSkill(def->slot)) - drops.uniqueLevelWindow) {
            item.rarity = Rarity::Unique;
            item.quality = drops.uniqueQualityMin + (1.0 - drops.uniqueQualityMin) * rng.unit();
        } else {
            const std::array<double, 5>& weights = elite ? drops.rarityElite : drops.rarity;
            double total = 0;
            for (double w : weights) total += std::max(0.0, w);
            double roll = rng.unit() * total;
            std::size_t i = 0;
            while (i + 1 < weights.size() && roll >= std::max(0.0, weights[i])) roll -= std::max(0.0, weights[i++]);
            item.rarity = total > 0 ? static_cast<Rarity>(i) : Rarity::Common;
            item.quality = drops.qualityMin + (drops.qualityMax - drops.qualityMin) * rng.unit();
        }
        rollProperties(item, rng, PropertyType::Count, 1.0, cfg);
        out.push_back(std::move(item));
    }
    return out;
}

// ---------------------------------------------------------------- Bolsa y equipado

GearItem GearBag::starterGauntlets() {
    GearItem g;
    g.def = "guanteletes_bronce";
    return g;
}

int GearBag::add(GearItem item) {
    if (!findGear(item.def)) return 0;
    item.uid = next_++;
    items_.push_back(std::move(item));
    return items_.back().uid;
}

const GearItem* GearBag::find(int uid) const {
    for (const GearItem& i : items_) {
        if (uid != 0 && i.uid == uid) return &i;
    }
    return nullptr;
}

GearItem* GearBag::find(int uid) { return const_cast<GearItem*>(static_cast<const GearBag*>(this)->find(uid)); }

bool GearBag::remove(int uid) {
    return uid != 0 && std::erase_if(items_, [&](const GearItem& i) { return i.uid == uid; }) > 0;
}

void GearBag::restore(std::vector<GearItem> items) {
    items_ = std::move(items);
    std::erase_if(items_, [](const GearItem& i) { return i.uid <= 0 || !findGear(i.def); });
    next_ = 1;
    for (const GearItem& i : items_) next_ = std::max(next_, i.uid + 1);
}

bool Loadout::wears(int uid) const { return uid != 0 && std::find(slots.begin(), slots.end(), uid) != slots.end(); }

EquipCheck checkEquip(const GearItem& item, const Progression& p) {
    EquipCheck c;
    const GearDef* d = findGear(item.def);
    if (!d) return c;
    c.level = d->level;
    c.skill = equipSkill(d->slot);
    c.block = item.stored ? EquipBlock::Stored : p.level(c.skill) < d->level ? EquipBlock::Level : EquipBlock::None;
    return c;
}

EquipCheck equip(const GearBag& bag, Loadout& loadout, int uid, const Progression& p) {
    const GearItem* item = bag.find(uid);
    if (!item) return {};
    const EquipCheck c = checkEquip(*item, p);
    if (c.ok()) loadout[findGear(item->def)->slot] = uid;
    return c;
}

void sanitizeLoadout(const GearBag& bag, Loadout& loadout) {
    for (std::size_t s = 0; s < kGearSlotCount; ++s) {
        const GearItem* item = bag.find(loadout.slots[s]);
        const GearDef* d = item ? findGear(item->def) : nullptr;
        if (!d || item->stored || static_cast<std::size_t>(d->slot) != s) loadout.slots[s] = 0;
    }
}

// ---------------------------------------------------------------- Lo que suma

namespace {
bool counts(GearSlot s, WeaponFamily active) {
    if (isArmour(s)) return true;
    return active == WeaponFamily::Sword ? s != GearSlot::Gauntlets : s == GearSlot::Gauntlets;
}
} // namespace

LoadoutStats loadoutStats(const GearBag& bag, const Loadout& loadout, WeaponFamily active, const GearConfig& cfg) {
    LoadoutStats out;
    std::array<double, kPropertyCount> base{};
    for (std::size_t s = 0; s < kGearSlotCount; ++s) {
        const GearSlot slot = static_cast<GearSlot>(s);
        const GearItem* item = counts(slot, active) ? bag.find(loadout.slots[s]) : nullptr;
        const GearDef* d = item ? findGear(item->def) : nullptr;
        if (!d) continue;
        if (isArmour(slot)) {
            out.defence += d->defence * baseMultiplier(*item, cfg);
            out.armourWeight += d->weight;
        }
        for (const GearProperty& p : d->base) base[static_cast<std::size_t>(p.type)] += p.value * baseMultiplier(*item, cfg);
        for (const GearProperty& p : item->properties) out.properties[static_cast<std::size_t>(p.type)] += p.value;
    }
    for (const PropertyDef& d : propertyCatalog()) {
        double& v = out.properties[static_cast<std::size_t>(d.type)];
        v = std::min(v, d.cap) + base[static_cast<std::size_t>(d.type)];
    }
    out.defence += out[PropertyType::Defence];
    return out;
}

StatValue withGear(StatValue fromSkills, const LoadoutStats& gear, PropertyType type) {
    if (gear[type] != 0) fromSkills.addFlat("Equipo", gear[type]);
    return fromSkills;
}

Weapon buildWeapon(const GearBag& bag, const Loadout& loadout, WeaponFamily family, const GauntletConfig& gauntlets,
                   const GearConfig& cfg, const AttributeConfig& attributes) {
    Weapon w;
    const GearItem* blade = bag.find(loadout[GearSlot::Blade]);
    const GearItem* grip = bag.find(loadout[GearSlot::Grip]);
    const BladePart* bladePart = blade ? findBlade(bladeCatalog(), blade->def) : nullptr;
    const GripPart* gripPart = grip ? findGrip(gripCatalog(), grip->def) : nullptr;
    if (family == WeaponFamily::Sword && bladePart && gripPart) {
        w = combineSword(*bladePart, *gripPart);
        w.name = "Espada (" + bladePart->name + ")";
        w.profile.damage *= baseMultiplier(*blade, cfg) * (1.0 + (baseMultiplier(*grip, cfg) - 1.0) * cfg.gripQualityShare);
    } else {
        family = WeaponFamily::Gauntlets;  // Sin las dos piezas no hay espada
        w = makeGauntlets(gauntlets);
        const GearItem* item = bag.find(loadout[GearSlot::Gauntlets]);
        const GearDef* d = item ? findGear(item->def) : nullptr;
        if (d) {
            w.name = d->name;
            w.profile.damage *= attributes.tierMultipliers[std::clamp(d->tier, 1, 5) - 1] * baseMultiplier(*item, cfg);
            w.weight = d->weight;
        } else {
            w.name = "Punos desnudos";
            w.profile.damage *= cfg.bareHandsDamage;
            w.weight = 0;
        }
    }
    const LoadoutStats stats = loadoutStats(bag, loadout, family, cfg);
    w.speed *= 1.0 + stats[PropertyType::AttackSpeed];
    w.impact *= 1.0 + stats[PropertyType::Impact];
    w.profile.stability = std::min(0.95, w.profile.stability + stats[PropertyType::BlockStability]);
    return w;
}

// ---------------------------------------------------------------- Propiedades ocultas

std::vector<int> tickReveal(GearBag& bag, const Loadout& loadout, WeaponFamily active, double combatSeconds, const GearConfig& cfg) {
    std::vector<int> out;
    for (std::size_t s = 0; s < kGearSlotCount; ++s) {
        GearItem* item = counts(static_cast<GearSlot>(s), active) ? bag.find(loadout.slots[s]) : nullptr;
        if (!item || item->revealed) continue;
        item->combatSeconds += std::max(0.0, combatSeconds);
        if (item->combatSeconds >= cfg.revealCombatSeconds) {
            item->revealed = true;
            out.push_back(item->uid);
        }
    }
    return out;
}

int revealAll(GearBag& bag) {
    int count = 0;
    for (const GearItem& i : bag.items()) {
        if (i.revealed) continue;
        bag.find(i.uid)->revealed = true;
        ++count;
    }
    return count;
}

} // namespace forge
