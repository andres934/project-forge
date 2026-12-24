#include "Test.h"

#include "forge/Crafting.h"
#include "forge/Gear.h"

#include <algorithm>
#include <cmath>

using namespace forge;

namespace {

GearItem make(const std::string& def, Rarity rarity = Rarity::Common, std::vector<GearProperty> props = {}, double quality = 0.5) {
    GearItem g;
    g.def = def;
    g.rarity = rarity;
    g.properties = std::move(props);
    g.quality = quality;
    return g;
}

void wear(GearBag& bag, Loadout& l, const GearItem& item) {
    const int uid = bag.add(item);
    l[findGear(item.def)->slot] = uid;
}

// Daño medio por segundo relativo: golpe con críticos por la velocidad.
double power(const Progression& p, const GearBag& bag, const Loadout& l) {
    const AttributeConfig attr;
    const Weapon w = buildWeapon(bag, l, WeaponFamily::Sword);
    const LoadoutStats s = loadoutStats(bag, l, WeaponFamily::Sword);
    const double chance = 0.05 + s[PropertyType::CritChance];
    return meleeDamage(p, w.profile).value() * w.speed * (1.0 + chance * (attr.critMultiplier + s[PropertyType::CritDamage] - 1.0));
}

// El mejor Único posible: calidad y propiedades al máximo, con las cinco que más daño dan.
GearItem bestUnique(const std::string& def) {
    const double growth = 1.0 + GearConfig{}.propertyTierGrowth * (findGear(def)->tier - 1);
    std::vector<GearProperty> props;
    for (PropertyType t : {PropertyType::CritChance, PropertyType::CritDamage, PropertyType::AttackSpeed, PropertyType::Impact, PropertyType::Cooldown}) {
        props.push_back({t, propertyDef(t).max * growth});
    }
    return make(def, Rarity::Unique, props, 1.0);
}

} // namespace

TEST_CASE("Equipo: los guanteletes de inicio pegan igual que antes de la fabricacion") {
    GearBag bag;
    Loadout l;
    wear(bag, l, GearBag::starterGauntlets());
    const Weapon w = buildWeapon(bag, l, WeaponFamily::Gauntlets);
    const Weapon old = makeGauntlets();
    CHECK(std::abs(w.profile.damage - old.profile.damage) < 1e-9);
    CHECK(w.speed == old.speed && w.profile.stability == old.profile.stability && w.weight == old.weight);
}

TEST_CASE("Equipo: la espada necesita las dos piezas y combinarlas no las cambia") {
    GearBag bag;
    Loadout l;
    wear(bag, l, make("hoja_bronce"));
    CHECK(!l.swordReady());
    CHECK(buildWeapon(bag, l, WeaponFamily::Sword).family == WeaponFamily::Gauntlets);
    wear(bag, l, make("empunadura_pino_dos_manos"));
    CHECK(l.swordReady());
    const Weapon w = buildWeapon(bag, l, WeaponFamily::Sword);
    const Weapon plain = combineSword(*findBlade(bladeCatalog(), "hoja_bronce"), *findGrip(gripCatalog(), "empunadura_pino_dos_manos"));
    CHECK(w.family == WeaponFamily::Sword);
    CHECK(std::abs(w.profile.damage - plain.profile.damage) < 1e-9);  // Calidad media = cifras del catálogo
    CHECK(bag.items().size() == 2);
}

TEST_CASE("Equipo: el tier pide nivel de Ataque o de Defensa") {
    Progression p(defaultProgressionConfig());
    GearBag bag;
    Loadout l;
    const int blade = bag.add(make("hoja_acero"));
    const int chest = bag.add(make("coraza_acero"));
    CHECK(equip(bag, l, blade, p).block == EquipBlock::Level);
    CHECK(l[GearSlot::Blade] == 0);
    p.setLevel(Skill::Attack, 20);
    CHECK(equip(bag, l, blade, p).ok() && l[GearSlot::Blade] == blade);
    CHECK(equip(bag, l, chest, p).skill == Skill::Defence);
    p.setLevel(Skill::Defence, 20);
    CHECK(equip(bag, l, chest, p).ok());
    CHECK(!equip(bag, l, 99, p).ok());
}

TEST_CASE("Equipo: las propiedades repetidas se suman hasta su tope") {
    GearBag bag;
    Loadout l;
    for (const char* d : {"yelmo_bronce", "grebas_bronce", "coraza_bronce"}) wear(bag, l, make(d, Rarity::Uncommon, {{PropertyType::Defence, 4}}));
    LoadoutStats s = loadoutStats(bag, l, WeaponFamily::Gauntlets);
    CHECK(std::abs(s[PropertyType::Defence] - 12) < 1e-9);
    CHECK(std::abs(s.defence - (6 + 8 + 12 + 12)) < 1e-9);
    CHECK(std::abs(s.armourWeight - 9) < 1e-9);
    for (const GearItem& i : bag.items()) bag.find(i.uid)->properties = {{PropertyType::Defence, 1000}};
    s = loadoutStats(bag, l, WeaponFamily::Gauntlets);
    CHECK(s[PropertyType::Defence] == propertyDef(PropertyType::Defence).cap);
}

namespace {
Loadout fullSet(GearBag& bag, const std::string& metal, double quality = 0.5) {
    Loadout l;
    for (const char* piece : {"yelmo_", "hombreras_", "coraza_", "brazales_", "grebas_"}) wear(bag, l, make(piece + metal, Rarity::Common, {}, quality));
    return l;
}
} // namespace

TEST_CASE("Equipo base: el conjunto de bronce cubre las cinco ranuras y deja la clase media") {
    GearBag bag;
    Loadout l = fullSet(bag, "bronce");
    int filled = 0;
    for (std::size_t s = 0; s < kGearSlotCount; ++s) {
        CHECK((l.slots[s] != 0) == isArmour(static_cast<GearSlot>(s)));
        filled += l.slots[s] != 0;
    }
    CHECK(filled == 5);
    wear(bag, l, make("guanteletes_bronce"));
    const LoadoutStats s = loadoutStats(bag, l, WeaponFamily::Gauntlets);
    CHECK(std::abs(s.defence - 35) < 1e-9);
    CHECK(std::abs(s.armourWeight - 12) < 1e-9);
    CHECK(weightClass(s.armourWeight + 1.0) == WeightClass::Medium);
    CHECK(s[PropertyType::Health] == 20 && s[PropertyType::Stamina] == 10 && s[PropertyType::Poise] == 5);
    // Impacto y bloqueo llegan al arma, sea cual sea.
    const Weapon bare = makeGauntlets(), armed = buildWeapon(bag, l, WeaponFamily::Gauntlets);
    CHECK(std::abs(armed.impact - bare.impact * 1.05) < 1e-9);
    CHECK(std::abs(armed.profile.stability - (bare.profile.stability + 0.04)) < 1e-9);
}

TEST_CASE("Equipo ligero: cubre las cinco ranuras, deja la clase ligera con cualquier arma y da mas estamina que el de bronce") {
    GearBag bag;
    Loadout l;
    for (const char* d : {"capucha_cuero", "hombreras_cuero", "chaleco_cuero", "brazales_cuero", "botas_cuero"}) {
        CHECK(findGear(d)->style == ArmourStyle::Light);
        wear(bag, l, make(d));
    }
    for (std::size_t s = 0; s < kGearSlotCount; ++s) CHECK((l.slots[s] != 0) == isArmour(static_cast<GearSlot>(s)));
    const LoadoutStats light = loadoutStats(bag, l, WeaponFamily::Gauntlets), medium = loadoutStats(bag, fullSet(bag, "bronce"), WeaponFamily::Gauntlets);
    CHECK(std::abs(light.defence - 18) < 1e-9);
    CHECK(std::abs(light.armourWeight - 5) < 1e-9);
    CHECK(light.defence < medium.defence);
    CHECK(light[PropertyType::Stamina] > medium[PropertyType::Stamina] && light[PropertyType::StaminaRegen] > medium[PropertyType::StaminaRegen]);
    wear(bag, l, make("guanteletes_acero"));
    wear(bag, l, make("hoja_bronce"));
    wear(bag, l, make("empunadura_pino_una_mano"));
    for (WeaponFamily f : {WeaponFamily::Gauntlets, WeaponFamily::Sword}) CHECK(weightClass(light.armourWeight + buildWeapon(bag, l, f).weight) == WeightClass::Light);
}

TEST_CASE("Equipo pesado: el conjunto pesa como clase pesada y supera al de bronce en defensa, vida, aguante y bloqueo") {
    GearBag bag;
    const LoadoutStats heavy = loadoutStats(bag, fullSet(bag, "placas"), WeaponFamily::Gauntlets), medium = loadoutStats(bag, fullSet(bag, "bronce"), WeaponFamily::Gauntlets);
    CHECK(std::abs(heavy.defence - 50) < 1e-9);
    CHECK(std::abs(heavy.armourWeight - 18) < 1e-9);
    CHECK(weightClass(heavy.armourWeight) == WeightClass::Heavy);
    for (PropertyType t : {PropertyType::Health, PropertyType::Poise, PropertyType::BlockStability}) CHECK(heavy[t] > medium[t]);
    CHECK(heavy[PropertyType::Stamina] < medium[PropertyType::Stamina]);
    for (const GearDef& d : gearCatalog()) CHECK((d.style == ArmourStyle::Heavy) == d.id.ends_with("_placas"));
}

TEST_CASE("Equipo base: suma a la estadistica y no toca la disciplina") {
    Progression p(defaultProgressionConfig());
    p.setLevel(Skill::Vitality, 10);
    GearBag bag;
    const LoadoutStats s = loadoutStats(bag, fullSet(bag, "bronce"), WeaponFamily::Gauntlets);
    const StatValue skills = maxHealth(p), total = withGear(skills, s, PropertyType::Health);
    CHECK(std::abs(total.value() - (skills.value() + 20)) < 1e-9);
    CHECK(total.parts.size() == 2 && total.parts.back().source == "Equipo");
    CHECK(p.level(Skill::Vitality) == 10);
    // Sin equipo no aparece en el desglose.
    CHECK(withGear(skills, LoadoutStats{}, PropertyType::Health).parts.size() == 1);
}

TEST_CASE("Equipo base: la calidad mueve la estadistica fija, el tope solo frena lo sorteado y el acero supera al bronce") {
    GearBag bag;
    const LoadoutStats low = loadoutStats(bag, fullSet(bag, "bronce", 0), WeaponFamily::Gauntlets);
    const LoadoutStats high = loadoutStats(bag, fullSet(bag, "bronce", 1), WeaponFamily::Gauntlets);
    const LoadoutStats steel = loadoutStats(bag, fullSet(bag, "acero", 0), WeaponFamily::Gauntlets);
    CHECK(low[PropertyType::Health] < 20 && high[PropertyType::Health] > 20);
    for (PropertyType t : {PropertyType::Health, PropertyType::Stamina, PropertyType::Poise, PropertyType::Impact, PropertyType::BlockStability}) CHECK(steel[t] > high[t]);
    CHECK(steel.defence > high.defence);
    Loadout l;
    wear(bag, l, make("coraza_bronce", Rarity::Uncommon, {{PropertyType::Health, 1000}}));
    CHECK(std::abs(loadoutStats(bag, l, WeaponFamily::Gauntlets)[PropertyType::Health] - (propertyDef(PropertyType::Health).cap + 20)) < 1e-9);
}

TEST_CASE("Equipo: solo cuenta el arma en la mano") {
    GearBag bag;
    Loadout l;
    wear(bag, l, make("guanteletes_bronce", Rarity::Uncommon, {{PropertyType::AttackSpeed, 0.05}}));
    wear(bag, l, make("hoja_bronce", Rarity::Uncommon, {{PropertyType::CritChance, 0.03}}));
    wear(bag, l, make("empunadura_pino_una_mano"));
    CHECK(loadoutStats(bag, l, WeaponFamily::Sword)[PropertyType::AttackSpeed] == 0);
    CHECK(loadoutStats(bag, l, WeaponFamily::Sword)[PropertyType::CritChance] == 0.03);
    CHECK(std::abs(buildWeapon(bag, l, WeaponFamily::Gauntlets).speed - 1.05) < 1e-9);
}

TEST_CASE("Equipo: un Unico no pasa del tope de +20 niveles, ni dos del de +30") {
    for (int level : {1, 20, 40}) {
        const std::string blade = level >= 20 ? "hoja_acero" : "hoja_bronce";
        const std::string grip = level >= 20 ? "empunadura_roble_mano_y_media" : "empunadura_pino_mano_y_media";
        auto at = [&](int lv, const GearItem& b, const GearItem& g) {
            Progression p(defaultProgressionConfig());
            for (Skill s : {Skill::Attack, Skill::Strength, Skill::Agility}) p.setLevel(s, lv);
            GearBag bag;
            Loadout l;
            wear(bag, l, b);
            wear(bag, l, g);
            return power(p, bag, l);
        };
        CHECK(at(level, bestUnique(blade), make(grip)) <= at(level + 20, make(blade), make(grip)));
        CHECK(at(level, bestUnique(blade), bestUnique(grip)) <= at(level + 30, make(blade), make(grip)));
        CHECK(at(level, bestUnique(blade), make(grip)) > at(level, make(blade), make(grip)) * 1.1);  // Y se nota
    }
}

TEST_CASE("Equipo: las propiedades ocultas se revelan peleando con lo puesto o en el herrero") {
    GearBag bag;
    Loadout l;
    GearItem hidden = make("guanteletes_bronce", Rarity::Uncommon, {{PropertyType::Impact, 0.05}});
    hidden.revealed = false;
    wear(bag, l, hidden);
    const int spare = bag.add(hidden);
    CHECK(tickReveal(bag, l, WeaponFamily::Gauntlets, 29).empty());
    CHECK(tickReveal(bag, l, WeaponFamily::Sword, 29).empty());  // Con otra arma no cuenta
    CHECK(tickReveal(bag, l, WeaponFamily::Gauntlets, 2).size() == 1);
    CHECK(!bag.find(spare)->revealed);
    CHECK(revealAll(bag) == 1);
    CHECK(bag.find(spare)->revealed);
    CHECK(revealAll(bag) == 0);
}
