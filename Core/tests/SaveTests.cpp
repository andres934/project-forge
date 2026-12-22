#include "Test.h"

#include "forge/Abilities.h"
#include "forge/Experience.h"
#include "forge/Save.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace forge;

namespace {

SaveData sampleSave() {
    Progression p(defaultProgressionConfig());
    p.grant(Skill::Vitality, 1234.5678, XpSource::Base);
    p.grant(Skill::Agility, 300, XpSource::Execution);
    p.grant(Skill::AffinityGauntlets, 5000);
    SaveData s;
    s.configVersion = "curva-lineal-0.015";
    s.gameVersion = "hito7";
    s.saveCount = 7;
    s.playedSeconds = 3600.25;
    storeProgression(s, p);
    s.activeFamily = "espada";
    s.hasGear = true;
    GearItem blade;
    blade.uid = 4;
    blade.def = "hoja_acero";
    blade.quality = 0.123456789;
    blade.rarity = Rarity::Rare;
    blade.properties = {{PropertyType::CritChance, 0.0213}, {PropertyType::Impact, 0.07}};
    blade.revealed = false;
    blade.crafted = true;
    blade.combatSeconds = 12.5;
    s.gear = {blade};
    s.loadout[GearSlot::Blade] = 4;
    s.crafting.made["lingote_bronce"] = 12;
    s.crafting.plans.insert("hoja_anomalia");
    s.crafting.rarities.insert(3);
    s.smith = {true, false, WeaponFamily::Gauntlets, 100.5, 700};
    s.abilityRanks["embestida"] = 2;
    s.abilitySlots[0][0] = "embestida";
    s.abilitySlots[0][2] = "rafaga";
    addMaterials(s.expedition.carried, "cobre", 3);
    addMaterials(s.expedition.secured, "restos_bronce", 9);
    s.expedition.attemptsLeft = 2;
    RecoverableBag bag;
    addMaterials(bag.materials, "estano", 4);
    bag.location = {120.5, -300.25, 42};
    bag.timeLeft = 80000;
    s.expedition.bag = bag;
    s.pose = {true, {1, 2, 3}, 90};
    return s;
}

} // namespace

TEST_CASE("Guardado: lo que se escribe se vuelve a leer igual") {
    const SaveData s = sampleSave();
    const LoadResult r = parseSave(serializeSave(s));
    CHECK(r.status == LoadStatus::Ok);
    CHECK(r.warnings.empty());
    CHECK(r.data.xp[index(Skill::Vitality)] == s.xp[index(Skill::Vitality)]);  // Exacto, sin redondeo
    CHECK(r.data.xpBySource[index(Skill::Agility)][1] == s.xpBySource[index(Skill::Agility)][1]);
    CHECK(r.data.saveCount == 7);
    CHECK(r.data.playedSeconds == 3600.25);
    CHECK(r.data.activeFamily == "espada");
    CHECK(r.data.abilityRanks.at("embestida") == 2);
    CHECK(r.data.abilitySlots[0][2] == "rafaga");
    CHECK(totalCount(r.data.expedition.carried) == 3);
    CHECK(totalCount(r.data.expedition.secured) == 9);
    CHECK(r.data.expedition.attemptsLeft == 2);
    CHECK(r.data.expedition.bag.has_value());
    CHECK(r.data.expedition.bag->location.y == -300.25);
    CHECK(r.data.expedition.bag->timeLeft == 80000);
    CHECK(r.data.pose.valid && r.data.pose.yaw == 90);
    CHECK(r.data.pose.location.z == 3);
}

TEST_CASE("Guardado: se guarda la XP y el nivel se recalcula con la curva vigente (14.5)") {
    Progression before(defaultProgressionConfig());
    before.setLevel(Skill::Attack, 30);
    const double xp = before.xp(Skill::Attack);
    SaveData s;
    storeProgression(s, before);
    const LoadResult r = parseSave(serializeSave(s));

    // Misma curva: mismo nivel.
    Progression same(defaultProgressionConfig());
    loadProgression(r.data, same);
    CHECK(same.level(Skill::Attack) == 30);
    CHECK(same.xp(Skill::Attack) == xp);

    // Curva más exigente: la misma XP da menos nivel, sin perder XP.
    ProgressionConfig harder = defaultProgressionConfig();
    harder.curves[index(Skill::Attack)].linearShare = 0.2;
    Progression after(harder);
    loadProgression(r.data, after);
    CHECK(after.xp(Skill::Attack) == xp);
    CHECK(after.level(Skill::Attack) < 30);
}

TEST_CASE("Guardado: un archivo cortado o tocado se detecta como dañado") {
    const std::string text = serializeSave(sampleSave());
    CHECK(parseSave(text.substr(0, text.size() / 2)).status == LoadStatus::Corrupt);
    std::string tampered = text;
    tampered.replace(tampered.find("guardados=7"), 11, "guardados=8");
    CHECK(parseSave(tampered).status == LoadStatus::Corrupt);
    CHECK(parseSave("").status == LoadStatus::Empty);
    CHECK(parseSave("basura sin formato").status == LoadStatus::Corrupt);
}

TEST_CASE("Guardado: los saltos de línea de Windows no rompen la carga") {
    std::string text = serializeSave(sampleSave());
    std::string crlf;
    for (char c : text) {
        if (c == '\n') crlf += '\r';
        crlf += c;
    }
    CHECK(parseSave(crlf).usable());
}

TEST_CASE("Guardado: un formato posterior no se toca") {
    std::string text = "forge-partida=99\n";
    char hex[32];
    std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(saveChecksum(text)));
    text += std::string("suma=") + hex + "\n";
    const LoadResult r = parseSave(text);
    CHECK(r.status == LoadStatus::TooNew);
    CHECK(!r.usable());
}

TEST_CASE("Guardado: lo que esta versión no entiende se conserva y se vuelve a escribir") {
    SaveData s = sampleSave();
    s.unknown["xp.disciplina_retirada"] = "500";
    const LoadResult r = parseSave(serializeSave(s));
    CHECK(r.usable());
    CHECK(!r.warnings.empty());
    CHECK(r.data.unknown.at("xp.disciplina_retirada") == "500");
    const LoadResult again = parseSave(serializeSave(r.data));
    CHECK(again.data.unknown.at("xp.disciplina_retirada") == "500");
}

TEST_CASE("Guardado: las habilidades retiradas se avisan y no se equipan") {
    AbilityBook book;
    std::array<std::array<std::string, 8>, 2> slots{};
    slots[0][0] = "embestida";
    slots[0][1] = "habilidad_que_no_existe";
    slots[1][0] = "embestida";  // De guanteletes en la fila de la espada
    const std::vector<std::string> dropped = book.restore({{"embestida", 1}, {"otra_retirada", 2}}, slots);
    CHECK(dropped.size() == 3);
    CHECK(book.slotId(WeaponFamily::Gauntlets, 0) == "embestida");
    CHECK(book.slotId(WeaponFamily::Gauntlets, 1).empty());
    CHECK(book.slotId(WeaponFamily::Sword, 0).empty());
    CHECK(book.boughtRanks().size() == 1);
}

TEST_CASE("Guardado: la salida en curso vuelve tal cual") {
    Expedition e;
    e.collect("cobre", 2);
    e.die({5, 6, 7});
    e.collect("estano", 1);
    e.enterDungeon();
    const ExpeditionState snap = e.snapshot();
    Expedition restored;
    restored.restore(snap);
    CHECK(restored.inDungeon());
    CHECK(restored.attemptsLeft() == e.attemptsLeft());
    CHECK(restored.bag().has_value() && restored.bag()->location.z == 7);
    CHECK(restored.unsecuredCount() == e.unsecuredCount());
}

TEST_CASE("Autoguardado: periódico y por eventos, sin guardar varias veces seguidas") {
    AutosaveConfig cfg;
    cfg.intervalSeconds = 120;
    cfg.minEventGapSeconds = 3;
    AutosaveScheduler a(cfg);
    SaveTrigger why = SaveTrigger::Count;
    a.tick(60);
    CHECK(!a.due(why));
    a.tick(61);
    CHECK(a.due(why) && why == SaveTrigger::Interval);
    a.saved();

    // Tres subidas de nivel en el mismo segundo: un único guardado cuando pasa el margen.
    a.request(SaveTrigger::LevelUp);
    a.request(SaveTrigger::LevelUp);
    a.request(SaveTrigger::Death);
    a.tick(1);
    CHECK(!a.due(why));
    a.tick(2.5);
    CHECK(a.due(why) && why == SaveTrigger::LevelUp);
    a.saved();
    CHECK(!a.due(why));
}

TEST_CASE("Curva: la parte lineal da a los primeros niveles un mínimo de XP sin tocar el 99") {
    CurveConfig pure;
    CurveConfig blended;
    blended.linearShare = 0.015;
    CHECK(xpForLevel(blended, 2) > 5 * xpForLevel(pure, 2));
    CHECK(xpForLevel(blended, 99) == xpForLevel(pure, 99));
    CHECK(xpForLevel(blended, 1) == 0);
    for (int level = 1; level <= 99; ++level) {
        CHECK(levelForXp(blended, xpForLevel(blended, level)) == level);
        if (level > 1) CHECK(levelForXp(blended, xpForLevel(blended, level) - 0.001) == level - 1);
    }
}

namespace {
std::string signedSave(const std::string& body) {
    char hex[32];
    std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(saveChecksum(body)));
    return body + "suma=" + hex + "\n";
}
} // namespace

TEST_CASE("Guardado: el equipo, las recetas y el encargo vuelven igual") {
    const LoadResult r = parseSave(serializeSave(sampleSave()));
    CHECK(r.data.hasGear && r.data.gear.size() == 1);
    const GearItem& g = r.data.gear.front();
    CHECK(g.uid == 4 && g.def == "hoja_acero" && g.quality == 0.123456789 && g.rarity == Rarity::Rare);
    CHECK(g.properties.size() == 2 && g.properties[0].type == PropertyType::CritChance && g.properties[0].value == 0.0213);
    CHECK(!g.revealed && g.crafted && g.combatSeconds == 12.5);
    CHECK(r.data.loadout[GearSlot::Blade] == 4 && r.data.loadout[GearSlot::Grip] == 0);
    CHECK(r.data.crafting.made.at("lingote_bronce") == 12);
    CHECK(r.data.crafting.plans.count("hoja_anomalia") == 1 && r.data.crafting.rarities.count(3) == 1);
    CHECK(r.data.smith.accepted && !r.data.smith.finished && r.data.smith.acceptedAt == 100.5 && r.data.smith.equippedAt == 700);
    CHECK(r.data.smith.weapon == WeaponFamily::Gauntlets);
}

TEST_CASE("Guardado: un encargo de antes de poder elegir arma sigue siendo el de la espada") {
    const LoadResult r = parseSave(signedSave("forge-partida=2\nequipo=1\nencargo.aceptado=30\n"));
    CHECK(r.usable() && r.data.smith.accepted && r.data.smith.weapon == WeaponFamily::Sword);
}

TEST_CASE("Guardado: una partida del hito 9 conserva la espada y junta la madera de pino") {
    const LoadResult r = parseSave(signedSave("forge-partida=1\narma=espada\nespada.hoja=hoja_hierro\nespada.empunadura=empunadura_dos_manos\n"
                                              "asegurado.Madera de pino=3\nasegurado.Tronco de pino=4\nllevado.Madera de pino=2\n"));
    CHECK(r.status == LoadStatus::Migrated);
    CHECK(r.warnings.empty());
    CHECK(countOf(r.data.expedition.secured, "Tronco de pino") == 7);
    CHECK(countOf(r.data.expedition.secured, "Madera de pino") == 0);
    CHECK(countOf(r.data.expedition.carried, "Tronco de pino") == 2);
    GearBag bag;
    bag.restore(r.data.gear);
    CHECK(bag.items().size() == 3);
    CHECK(r.data.loadout.swordReady());
    CHECK(bag.find(r.data.loadout[GearSlot::Blade])->def == "hoja_acero");
    CHECK(bag.find(r.data.loadout[GearSlot::Grip])->def == "empunadura_pino_dos_manos");
    CHECK(bag.find(r.data.loadout[GearSlot::Gauntlets])->def == "guanteletes_bronce");
}

TEST_CASE("Guardado: un objeto retirado se conserva aparte y no estorba a los nuevos") {
    const LoadResult r = parseSave(signedSave("forge-partida=2\nequipo=1\nequipo.1=hacha_doble|0.5|1|1|0|0|\npuesto.hoja=1\n"));
    CHECK(r.usable() && r.data.gear.empty());
    CHECK(r.data.unknown.count("equipo_retirado.1") == 1);
    Loadout l = r.data.loadout;
    sanitizeLoadout(GearBag{}, l);
    CHECK(l[GearSlot::Blade] == 0);
}

TEST_CASE("Guardado: suministros, monedas, comerciante y conjuntos vuelven igual") {
    SaveData s = sampleSave();
    s.gear.front().stored = true;
    addMaterials(s.supplies.carried, kMinorPotion, 3);
    addMaterials(s.supplies.stored, planItem("corte_fino_pino"), 1);
    s.trade = {77, 12.5, {{kMinorPotion, 2}}};
    s.presets[2].used = true;
    s.presets[2].family = WeaponFamily::Sword;
    s.presets[2].loadout[GearSlot::Blade] = 4;
    s.presets[2].abilities[1][3] = "tajo";
    const LoadResult r = parseSave(serializeSave(s));
    CHECK(r.status == LoadStatus::Ok);
    CHECK(r.data.gear.front().stored);
    CHECK(countOf(r.data.supplies.carried, kMinorPotion) == 3);
    CHECK(countOf(r.data.supplies.stored, planItem("corte_fino_pino")) == 1);
    CHECK(r.data.trade.coins == 77 && r.data.trade.sinceRestock == 12.5 && r.data.trade.bought.at(kMinorPotion) == 2);
    CHECK(!r.data.presets[0].used && r.data.presets[2].used && r.data.presets[2].family == WeaponFamily::Sword);
    CHECK(r.data.presets[2].loadout[GearSlot::Blade] == 4 && r.data.presets[2].abilities[1][3] == "tajo");
}

TEST_CASE("Guardado: una partida del hito 10 pasa las monedas a la bolsa y las piezas enteras a equipo") {
    const LoadResult r = parseSave(signedSave("forge-partida=2\nequipo=1\nequipo.7=guanteletes_bronce|0.5|0|1|0|0|\npuesto.guanteletes=7\n"
                                              "asegurado.Monedas=30\nllevado.Monedas=4\nasegurado.Espada de bronce=2\n"
                                              "llevado.Armadura pesada de bronce=1\nasegurado.Hueso=3\n"));
    CHECK(r.status == LoadStatus::Migrated && r.warnings.empty());
    CHECK(r.data.trade.coins == 34);
    CHECK(totalCount(r.data.expedition.secured) == 3 && r.data.expedition.carried.empty());
    CHECK(r.data.gear.size() == 6);
    int stored = 0, blades = 0;
    for (const GearItem& g : r.data.gear) {
        stored += g.stored;
        blades += g.def == "hoja_bronce";
        CHECK(g.uid >= 7);
    }
    CHECK(stored == 5 && blades == 2);
    CHECK(r.data.loadout[GearSlot::Gauntlets] == 7);
}
