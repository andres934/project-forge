#include "Test.h"

#include "forge/Crafting.h"
#include "forge/SmithQuest.h"

#include <algorithm>
#include <cmath>

using namespace forge;

namespace {

struct Shop {
    Progression p{defaultProgressionConfig()};
    Expedition bag;
    ToolBelt tools = ToolBelt::starting();
    GearBag gear;
    CraftLog log;
    Random rng{7};
    CraftOutcome craft(const char* id, const std::string& supplement = "", double precise = 0) {
        return completeCraft(*findRecipe(id), supplement, precise, p, bag, tools, gear, log, rng);
    }
};

double xpOf(const XpAwards& a, XpSource source) {
    double sum = 0;
    for (const XpAward& x : a) {
        if (x.source == source) sum += x.amount;
    }
    return sum;
}

} // namespace

TEST_CASE("Fabricacion: todas las recetas apuntan a algo que existe y se puede conseguir") {
    for (const RecipeDef& r : recipeCatalog()) {
        CHECK(findRecipe(r.id) == &r);
        CHECK(!r.inputs.empty());
        if (r.output == CraftOutput::Gear) CHECK(findGear(r.outputId) != nullptr);
        if (r.output == CraftOutput::Tool) CHECK(findTool(r.outputId) != nullptr);
        for (const MaterialStack& m : r.inputs) {
            bool source = m.id == "Restos de bronce" || m.id == "Nucleo de anomalia" || m.id == "Cuero curtido";  // Enemigos, jefe y comerciante
            for (const ResourceDef& d : resourceCatalog()) source = source || d.material == m.id || d.rareMaterial == m.id;
            for (const RecipeDef& other : recipeCatalog()) source = source || (other.output == CraftOutput::Material && other.outputId == m.id);
            CHECK(source);
        }
    }
    for (const GearDef& d : gearCatalog()) CHECK(findRecipe(d.id) != nullptr);
}

TEST_CASE("Fabricacion: requisitos de plano, nivel y materiales") {
    Shop s;
    CHECK(checkCraft(*findRecipe("hoja_anomalia"), "", s.p, s.bag, s.log).block == CraftBlock::Plan);
    CHECK(checkCraft(*findRecipe("lingote_acero"), "", s.p, s.bag, s.log).block == CraftBlock::Level);
    CraftCheck c = checkCraft(*findRecipe("lingote_bronce"), "", s.p, s.bag, s.log);
    CHECK(c.block == CraftBlock::Materials && c.missing.size() == 2);
    s.bag.collect("Mineral de cobre", 5);
    s.bag.store("Mineral de estano", 3);
    c = checkCraft(*findRecipe("lingote_bronce"), "", s.p, s.bag, s.log);
    CHECK(c.ok() && c.maxUnits == 3);
    s.log.plans.insert("hoja_anomalia");
    CHECK(checkCraft(*findRecipe("hoja_anomalia"), "", s.p, s.bag, s.log).block == CraftBlock::Level);
}

TEST_CASE("Fabricacion: cada unidad gasta sus materiales al terminar y va al almacen") {
    Shop s;
    s.bag.collect("Mineral de cobre", 2);
    s.bag.store("Mineral de cobre", 5);
    s.bag.store("Mineral de estano", 1);
    const CraftOutcome o = s.craft("lingote_bronce");
    CHECK(o.ok && o.material == "Lingote de bronce" && o.materialCount == 1);
    CHECK(countOf(s.bag.carried(), "Mineral de cobre") == 1);  // Primero lo que está en riesgo
    CHECK(countOf(s.bag.secured(), "Mineral de cobre") == 5);
    CHECK(countOf(s.bag.secured(), "Lingote de bronce") == 1);
    const CraftOutcome none = s.craft("lingote_bronce");  // Sin estaño
    CHECK(!none.ok && none.awards.empty());
    CHECK(s.bag.available("Mineral de cobre") == 6);
    CHECK(s.log.made.at("lingote_bronce") == 1);
}

TEST_CASE("Fabricacion: el equipo sale al menos poco comun, con propiedades distintas y ocultas") {
    Shop s;
    s.bag.store("Lingote de bronce", 4000);
    for (int i = 0; i < 1000; ++i) {
        const CraftOutcome o = s.craft("hoja_bronce");
        const GearItem* g = s.gear.find(o.gearUid);
        CHECK(g && g->rarity >= Rarity::Uncommon && g->crafted && !g->revealed);
        if (!g) return;
        CHECK(static_cast<int>(g->properties.size()) == propertyCount(g->rarity));
        for (std::size_t a = 0; a < g->properties.size(); ++a) {
            const PropertyDef& d = propertyDef(g->properties[a].type);
            CHECK(d.weapon && g->properties[a].value >= d.min && g->properties[a].value <= d.max);
            for (std::size_t b = a + 1; b < g->properties.size(); ++b) CHECK(g->properties[a].type != g->properties[b].type);
        }
        CHECK(g->quality >= 0 && g->quality <= 1);
    }
}

TEST_CASE("Fabricacion: la rareza mejora con el dominio y suma siempre 100 %") {
    const auto low = rarityChances(0);
    const auto high = rarityChances(60);
    CHECK(std::abs(low[0] - 0.89) < 1e-9 && std::abs(low[3] - 0.002) < 1e-9);
    CHECK(std::abs(high[0] - 0.55) < 1e-9 && std::abs(high[3] - 0.05) < 1e-9);
    CHECK(rarityChances(500)[0] == high[0]);
    for (double m : {0.0, 13.0, 40.0}) {
        const auto c = rarityChances(m);
        CHECK(std::abs(c[0] + c[1] + c[2] + c[3] - 1.0) < 1e-9);
    }
    const RecipeDef& r = *findRecipe("hoja_bronce");
    CHECK(craftMastery(r, 1, 1) > craftMastery(r, 1, 0));
    CHECK(craftMastery(r, 30, 0) > craftMastery(r, 1, 0));
}

TEST_CASE("Fabricacion: el Unico es fijo al 0,01 % y no sale de recetas muy por debajo de tu nivel") {
    const RecipeDef& r = *findRecipe("hoja_bronce");
    CHECK(uniquePossible(r, 21) && !uniquePossible(r, 22));
    Random rng(99);
    int found = 0;
    for (int i = 0; i < 400000; ++i) found += rollGear(r, 1, 1, "", rng).rarity == Rarity::Unique;
    CHECK(found > 15 && found < 70);  // Esperado: 40
    CraftingConfig always;
    always.uniqueChance = 1;
    const GearItem u = rollGear(r, 1, 0, "", rng, always);
    CHECK(u.rarity == Rarity::Unique && u.properties.size() == 5 && u.quality >= 0.75);
    CHECK(rollGear(r, 60, 0, "", rng, always).rarity != Rarity::Unique);
}

TEST_CASE("Fabricacion: el suplementario inclina el sorteo sin garantizar nada") {
    const RecipeDef& r = *findRecipe("hoja_bronce");
    auto share = [&](const std::string& supplement) {
        Random rng(3);
        int hits = 0;
        for (int i = 0; i < 20000; ++i) {
            const GearItem g = rollGear(r, 1, 0, supplement, rng);
            hits += std::any_of(g.properties.begin(), g.properties.end(), [](const GearProperty& p) { return p.type == PropertyType::Impact; });
        }
        return hits / 20000.0;
    };
    CHECK(share("Hueso") > share("") * 1.8);
    CHECK(share("Hueso") < 0.6);

    Shop s;
    s.bag.store("Lingote de bronce", 20);
    s.bag.store("Hueso", 1);
    CHECK(s.craft("hoja_bronce", "Hueso").ok);
    CHECK(s.bag.available("Hueso") == 0 && s.bag.available("Lingote de bronce") == 16);
    CHECK(!s.craft("hoja_bronce", "Hueso").ok);
    CHECK(supplementsFor(*findRecipe("lingote_bronce")).empty());
    CHECK(supplementsFor(*findRecipe("coraza_bronce")).size() == 2);  // El cuarzo es solo para armas
    CHECK(checkCraft(*findRecipe("coraza_bronce"), "Esquirla de cuarzo", s.p, s.bag, s.log).block == CraftBlock::Level);
}

TEST_CASE("Fabricacion: la ejecucion precisa solo suma") {
    Shop a, b;
    for (Shop* s : {&a, &b}) s->bag.store("Lingote de bronce", 4);
    const CraftOutcome plain = a.craft("hoja_bronce", "", 0);
    const CraftOutcome perfect = b.craft("hoja_bronce", "", 1);
    CHECK(xpOf(plain.awards, XpSource::Execution) == 0);
    CHECK(xpOf(perfect.awards, XpSource::Execution) > 0);
    CHECK(xpOf(perfect.awards, XpSource::Base) >= xpOf(plain.awards, XpSource::Base) * 0.999);
}

TEST_CASE("Fabricacion: hitos de primera receta y por cantidad") {
    Shop s;
    s.bag.store("Tronco de pino", 100);
    CHECK(xpOf(s.craft("tablones_pino").awards, XpSource::Milestone) == 50);
    double extra = 0;
    for (int i = 1; i < 100; ++i) extra += xpOf(s.craft("tablones_pino").awards, XpSource::Milestone);
    CHECK(extra == 100);  // Al llegar a 100 procesados
    CHECK(s.bag.available("Tablon de pino") == 200);
}

TEST_CASE("Fabricacion: una herramienta nueva llega sin desgaste") {
    Shop s;
    s.tools.use("pico_bronce", 10, s.rng);
    s.bag.store("Lingote de bronce", 2);
    s.bag.store("Tablon de pino", 1);
    CHECK(s.craft("pico_bronce").toolId == "pico_bronce");
    CHECK(s.tools.wear("pico_bronce") == 0);
}

TEST_CASE("Fabricacion: el lote hace una unidad detras de otra") {
    CraftRun run(*findRecipe("lingote_bronce"), 3, 1);
    CHECK(run.processing() && run.press() == PreciseResult::Ignored);
    int done = 0;
    double time = 0;
    while (run.active() && time < 60) {
        if (run.tick(0.05).unitDone) {
            ++done;
            run.next(1);
        }
        time += 0.05;
    }
    CHECK(done == 3);
    CHECK(time > 8.5 && time < 9.6);
}

TEST_CASE("Fabricacion: forjar son golpes con precision opcional que acorta el trabajo") {
    auto forge = [](bool precise) {
        CraftRun run(*findRecipe("hoja_bronce"), 1, 1);
        double time = 0;
        while (time < 30) {
            const CraftRun::Step s = run.tick(0.02);
            time += 0.02;
            const double f = run.strikes().strikeFraction();
            if (precise && f >= run.strikes().windowStart() && f <= run.strikes().windowEnd()) run.press();
            if (s.unitDone) break;
        }
        return std::make_pair(time, run.preciseShare());
    };
    const auto plain = forge(false);
    const auto precise = forge(true);
    CHECK(plain.first > 3 && plain.first < 5 && plain.second == 0);
    CHECK(precise.first < plain.first && precise.second > 0.99);
}

TEST_CASE("Encargo del herrero: la espada se puede hacer con nivel 1 y las tres vetas de cada mineral") {
    Shop s;
    SmithQuest q;
    Loadout l;
    auto step = [&] { return smithProgress(q, s.bag, s.gear).step; };
    CHECK(step() == SmithStep::Talk);
    CHECK(talkToSmith(q) == SmithTalk::Choose);
    CHECK(!q.accepted);  // Hablar no compromete a nada: falta elegir
    CHECK(chooseFirstWeapon(q, WeaponFamily::Sword, s.bag, 60) == SmithChoice::Accepted);
    CHECK(chooseFirstWeapon(q, WeaponFamily::Sword, s.bag, 61) == SmithChoice::Nothing);
    CHECK(step() == SmithStep::Wood);
    s.bag.collect("Tronco de pino", 1);
    CHECK(step() == SmithStep::Ore);
    s.bag.collect("Mineral de cobre", 3);  // Una unidad por veta: la peor suerte
    CHECK(step() == SmithStep::Ore);
    s.bag.collect("Mineral de estano", 3);
    CHECK(step() == SmithStep::Smelt);
    for (int i = 0; i < 3; ++i) CHECK(s.craft("lingote_bronce").ok);
    CHECK(step() == SmithStep::Forge);
    const int blade = s.craft("hoja_bronce").gearUid;
    CHECK(step() == SmithStep::Planks);
    CHECK(s.craft("tablones_pino").ok);
    CHECK(step() == SmithStep::Carve);
    const int grip = s.craft("empunadura_pino_una_mano").gearUid;
    CHECK(step() == SmithStep::Equip);
    CHECK(equip(s.gear, l, blade, s.p).ok());
    CHECK(!noteFirstWeapon(q, s.gear, l, 700));
    CHECK(equip(s.gear, l, grip, s.p).ok());
    CHECK(noteFirstWeapon(q, s.gear, l, 760));
    CHECK(q.equippedAt - q.acceptedAt == 700);
    CHECK(!noteFirstWeapon(q, s.gear, l, 800));
    CHECK(step() == SmithStep::Return);
    CHECK(talkToSmith(q) == SmithTalk::Finished);
    CHECK(step() == SmithStep::Done);
    CHECK(talkToSmith(q) == SmithTalk::Nothing);
}

TEST_CASE("Encargo del herrero: los guanteletes son una sola pieza, sin madera, y los de inicio no cuentan") {
    Shop s;
    SmithQuest q;
    Loadout l;
    l[GearSlot::Gauntlets] = s.gear.add(GearBag::starterGauntlets());
    auto step = [&] { return smithProgress(q, s.bag, s.gear).step; };
    CHECK(chooseFirstWeapon(q, WeaponFamily::Gauntlets, s.bag, 60) == SmithChoice::Accepted);
    CHECK(!noteFirstWeapon(q, s.gear, l, 61));
    CHECK(step() == SmithStep::Ore);
    s.bag.collect("Mineral de cobre", 2);
    s.bag.collect("Mineral de estano", 2);
    CHECK(step() == SmithStep::Smelt);
    for (int i = 0; i < 2; ++i) CHECK(s.craft("lingote_bronce").ok);
    CHECK(step() == SmithStep::Forge);
    const int made = s.craft("guanteletes_bronce").gearUid;
    CHECK(made != 0);
    CHECK(step() == SmithStep::Equip);
    CHECK(!noteFirstWeapon(q, s.gear, l, 300));  // Hechos, pero aún con los de inicio puestos
    CHECK(equip(s.gear, l, made, s.p).ok());
    CHECK(noteFirstWeapon(q, s.gear, l, 360));
    CHECK(step() == SmithStep::Return);
    CHECK(talkToSmith(q) == SmithTalk::Finished);
}

TEST_CASE("Encargo del herrero: se puede cambiar de arma a medias, sin repetir el regalo, y no al acabar") {
    Shop s;
    SmithQuest q;
    Loadout l;
    chooseFirstWeapon(q, WeaponFamily::Sword, s.bag, 60);
    const int gift = s.bag.available("Lingote de bronce");
    CHECK(talkToSmith(q) == SmithTalk::Choose);
    CHECK(chooseFirstWeapon(q, WeaponFamily::Gauntlets, s.bag, 90) == SmithChoice::Changed);
    CHECK(s.bag.available("Lingote de bronce") == gift);
    CHECK(q.acceptedAt == 60);
    s.bag.store("Lingote de bronce", 2);
    CHECK(equip(s.gear, l, s.craft("guanteletes_bronce").gearUid, s.p).ok());
    CHECK(noteFirstWeapon(q, s.gear, l, 200));
    CHECK(chooseFirstWeapon(q, WeaponFamily::Sword, s.bag, 210) == SmithChoice::Nothing);
    CHECK(q.weapon == WeaponFamily::Gauntlets);
}

TEST_CASE("Encargo del herrero: todas las armas que ofrece se hacen con nivel 1") {
    CHECK(firstWeapons().size() == 2);
    for (const FirstWeapon& w : firstWeapons()) {
        CHECK(findRecipe(w.forged) && findRecipe(w.forged)->level == 1);
        CHECK(w.carved.empty() || findRecipe(w.carved)->level == 1);
        CHECK(!firstWeaponCost(w).empty());
    }
}
