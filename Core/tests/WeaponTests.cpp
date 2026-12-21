#include "Test.h"

#include "forge/Defense.h"
#include "forge/Weapons.h"

#include <algorithm>
#include <cmath>

using namespace forge;

TEST_CASE("La espada combina hoja y empunadura sin cambiar las piezas") {
    const auto blades = bladeCatalog();
    const auto grips = gripCatalog();
    const BladePart blade = blades[0];
    const GripPart grip = *findGrip(grips, "dosmanos");
    const Weapon w = combineSword(blade, grip);
    CHECK(w.family == WeaponFamily::Sword);
    CHECK(w.grip == GripType::TwoHanded);
    CHECK(std::abs(w.profile.damage - blade.damage * grip.damage) < 1e-9);
    CHECK(std::abs(w.profile.stability - (blade.stability + grip.stability)) < 1e-9);
    CHECK(std::abs(w.weight - (blade.weight + grip.weight)) < 1e-9);
    CHECK(w.profile.strengthWeight == 1.0);  // Espada convencional: solo fuerza
    CHECK(blades[0].damage == blade.damage);
}

TEST_CASE("Las empunaduras cambian velocidad, impacto y estabilidad de forma moderada") {
    const auto blades = bladeCatalog();
    const auto grips = gripCatalog();
    const Weapon one = combineSword(blades[0], *findGrip(grips, "unamano"));
    const Weapon two = combineSword(blades[0], *findGrip(grips, "dosmanos"));
    CHECK(one.speed > two.speed);
    CHECK(two.impact > one.impact);
    CHECK(two.profile.stability > one.profile.stability);
    CHECK(two.parryWindow > one.parryWindow);
    // Moderado: la hoja sigue mandando
    CHECK(two.profile.damage < blades[0].damage * 1.3);
}

TEST_CASE("La busqueda de piezas acepta trozos del nombre") {
    const auto blades = bladeCatalog();
    CHECK(findBlade(blades, "acero") != nullptr);
    CHECK(findBlade(blades, "hoja_bronce")->tier == 1);
    CHECK(findBlade(blades, "oro") == nullptr);
    CHECK(findGrip(gripCatalog(), "manoymedia")->type == GripType::HandAndHalf);
}

TEST_CASE("Los guanteletes y la espada tienen afinidad y golpes propios") {
    CHECK(affinityOf(WeaponFamily::Gauntlets) == Skill::AffinityGauntlets);
    CHECK(affinityOf(WeaponFamily::Sword) == Skill::AffinitySword);
    const WeaponMoveset& g = movesetOf(WeaponFamily::Gauntlets);
    const WeaponMoveset& s = movesetOf(WeaponFamily::Sword);
    CHECK(g.combo[0].id != s.combo[0].id);
    CHECK(s.combo[0].reach > g.combo[0].reach);  // La espada llega más lejos
    // La espada alterna corte y estocada en el combo
    bool cut = false, thrust = false;
    for (const AttackAction& a : s.combo) {
        cut = cut || !a.thrust;
        thrust = thrust || a.thrust;
    }
    CHECK(cut && thrust);
}

TEST_CASE("La espada pega mas por golpe y es algo mas lenta que los guanteletes") {
    const Weapon gauntlets = makeGauntlets();
    const Weapon sword = combineSword(bladeCatalog()[0], *findGrip(gripCatalog(), "manoymedia"));
    const WeaponMoveset& g = movesetOf(WeaponFamily::Gauntlets);
    const WeaponMoveset& s = movesetOf(WeaponFamily::Sword);
    double gTime = 0, sTime = 0, gDamage = 0, sDamage = 0, gImpact = 0, sImpact = 0;
    for (const AttackAction& a : g.combo) {
        const AttackAction w = applyWeapon(a, gauntlets);
        gTime += w.windup + w.recovery;
        gDamage += w.damageMultiplier * gauntlets.profile.damage;
        gImpact += w.impact;
    }
    for (const AttackAction& a : s.combo) {
        const AttackAction w = applyWeapon(a, sword);
        sTime += w.windup + w.recovery;
        sDamage += w.damageMultiplier * sword.profile.damage;
        sImpact += w.impact;
    }
    CHECK(sDamage / s.combo.size() > gDamage / g.combo.size());
    CHECK(sTime / s.combo.size() > gTime / g.combo.size());
    CHECK(sImpact > gImpact);
}

TEST_CASE("La velocidad del arma acorta o alarga los golpes") {
    Weapon fast = makeGauntlets();
    fast.speed = 2.0;
    const AttackAction base = gauntletMoveset().combo[0];
    const AttackAction w = applyWeapon(base, fast);
    CHECK(std::abs(w.windup - base.windup / 2.0) < 1e-9);
    CHECK(std::abs(w.recovery - base.recovery / 2.0) < 1e-9);
}

TEST_CASE("La postura de parry desvia todos los golpes que dura sin gastar F") {
    DefenseState d;
    Stamina stamina(100, 25);
    Progression p{defaultProgressionConfig()};
    d.startParryStance(1.0);
    IncomingAttack a;
    a.damage = 30;
    const DefenseOutcome first = d.resolve(a, stamina, p, 0, WeaponProfile{});
    CHECK(first.result == DefenseResult::Parried);
    CHECK(first.fromStance);
    CHECK(first.hit.taken == 0);
    CHECK(d.counterReady());
    const DefenseOutcome second = d.resolve(a, stamina, p, 0, WeaponProfile{});
    CHECK(second.result == DefenseResult::Parried);
    // Los imparables siguen sin poder desviarse
    a.unblockable = true;
    CHECK(d.resolve(a, stamina, p, 0, WeaponProfile{}).result == DefenseResult::Hit);
    // Al acabar la postura no hay parry fallido
    a.unblockable = false;
    d.tick(1.1, false);
    CHECK(!d.takeParryFailed());
    CHECK(d.resolve(a, stamina, p, 0, WeaponProfile{}).result == DefenseResult::Hit);
}

TEST_CASE("La ventana de parry se puede cambiar al cambiar de arma") {
    DefenseConfig cfg;
    cfg.parryWindow = 0.30;
    DefenseState d;
    d.setConfig(cfg);
    CHECK(std::abs(d.config().parryWindow - 0.30) < 1e-9);
}

TEST_CASE("La espada alcanza bastante mas lejos que los punos") {
    const WeaponMoveset& fists = movesetOf(WeaponFamily::Gauntlets);
    const WeaponMoveset& sword = movesetOf(WeaponFamily::Sword);
    // De media en el combo, y golpe a golpe: cada tajo llega más lejos que el golpe de puño más largo.
    auto average = [](const WeaponMoveset& m) {
        double sum = 0;
        for (const AttackAction& a : m.combo) sum += a.reach;
        return sum / static_cast<double>(m.combo.size());
    };
    CHECK(average(sword) >= average(fists) * 1.5);
    double fistMax = 0;
    for (const AttackAction& a : fists.combo) fistMax = std::max(fistMax, a.reach);
    for (const AttackAction& a : sword.combo) CHECK(a.reach > fistMax);
    CHECK(sword.counter.reach > fists.counter.reach * 1.5);
    CHECK(sword.charged.reach > fists.charged.reach * 1.5);
}

TEST_CASE("Un mango mas largo deja mas hoja fuera y alarga el alcance") {
    const auto blades = bladeCatalog();
    const auto grips = gripCatalog();
    const Weapon one = combineSword(blades[0], *findGrip(grips, "unamano"));
    const Weapon half = combineSword(blades[0], *findGrip(grips, "manoymedia"));
    const Weapon two = combineSword(blades[0], *findGrip(grips, "dosmanos"));
    CHECK(one.reach < half.reach);
    CHECK(half.reach < two.reach);
    const AttackAction& cut = movesetOf(WeaponFamily::Sword).combo[0];
    CHECK(applyWeapon(cut, two).reach > applyWeapon(cut, one).reach);
}
