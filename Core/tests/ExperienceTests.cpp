#include "Test.h"

#include "forge/Experience.h"

#include <cmath>

using namespace forge;

namespace {

double total(const XpAwards& awards, Skill s) {
    double sum = 0;
    for (const XpAward& a : awards) {
        if (a.skill == s) sum += a.amount;
    }
    return sum;
}

} // namespace

TEST_CASE("Afinidad por dano efectivo, no por numero de golpes") {
    Progression p;
    XpAwards oneHit = xpForMeleeHit(p, {Skill::AffinityGauntlets, 2000, 1, 1});
    double manyHits = 0;
    for (int i = 0; i < 40; ++i) manyHits += total(xpForMeleeHit(p, {Skill::AffinityGauntlets, 50, 1, 1}), Skill::AffinityGauntlets);
    CHECK(std::abs(total(oneHit, Skill::AffinityGauntlets) - manyHits) < 1e-6);
}

TEST_CASE("Golpe cargado entrena mas fuerza y el combo mas ataque") {
    Progression p;
    const XpAwards charged = xpForMeleeHit(p, {Skill::AffinityGauntlets, 100, 0.45, 1.5});
    const XpAwards combo = xpForMeleeHit(p, {Skill::AffinityGauntlets, 100, 1.0, 0.5});
    CHECK(total(charged, Skill::Strength) > total(combo, Skill::Strength));
    CHECK(total(combo, Skill::Attack) > total(charged, Skill::Attack));
    CHECK(total(charged, Skill::Agility) == 0);  // La agilidad no se entrena haciendo dano
}

TEST_CASE("Enemigos grises no dan defensa, vitalidad ni agilidad, pero si XP ofensiva") {
    Progression p;
    p.setLevel(Skill::Attack, 60);
    p.setLevel(Skill::Strength, 60);
    p.setLevel(Skill::Defence, 60);
    const int grayEnemy = 5;
    CHECK(total(xpForDefence(p, {DefenceAction::Parry, 100, grayEnemy}), Skill::Defence) == 0);
    CHECK(total(xpForDamageTaken(p, {50, 20, grayEnemy}), Skill::Vitality) == 0);
    CHECK(total(xpForDodge(p, {true, 50, true, WeightClass::Light, grayEnemy}), Skill::Agility) == 0);
    CHECK(total(xpForMeleeHit(p, {Skill::AffinitySword, 100, 1, 1}), Skill::Attack) > 0);
}

TEST_CASE("Parry da mas defensa que bloqueo y este mas que armadura") {
    Progression p;
    const double armour = total(xpForDefence(p, {DefenceAction::Armour, 100, 1}), Skill::Defence);
    const double block = total(xpForDefence(p, {DefenceAction::Block, 100, 1}), Skill::Defence);
    const double perfect = total(xpForDefence(p, {DefenceAction::PerfectBlock, 100, 1}), Skill::Defence);
    const double parry = total(xpForDefence(p, {DefenceAction::Parry, 100, 1}), Skill::Defence);
    CHECK(armour < block);
    CHECK(block < perfect);
    CHECK(perfect < parry);
    CHECK(std::abs(parry / armour - 4.0) < 1e-9);  // 2 / 0,5
}

TEST_CASE("Esquivar al aire no da agilidad; la perfecta da mas") {
    Progression p;
    CHECK(xpForDodge(p, {false, 50, false, WeightClass::Light, 1}).empty());
    const double normal = total(xpForDodge(p, {true, 50, false, WeightClass::Light, 1}), Skill::Agility);
    const double perfect = total(xpForDodge(p, {true, 50, true, WeightClass::Light, 1}), Skill::Agility);
    const double heavy = total(xpForDodge(p, {true, 50, false, WeightClass::Heavy, 1}), Skill::Agility);
    CHECK(perfect > normal);
    CHECK(heavy > 0 && heavy < normal);  // Menos XP con peso, pero no cero
}

TEST_CASE("Fabricacion por lotes suma cada unidad con su rareza") {
    Progression p;
    CraftEvent single{Skill::Smithing, CraftKind::Equipment, 1, {CraftUnit{1, Execution::Normal}}};
    CraftEvent batch{Skill::Smithing, CraftKind::Equipment, 1,
                     {CraftUnit{1, Execution::Normal}, CraftUnit{1, Execution::Normal}, CraftUnit{4, Execution::Normal}}};
    const double one = total(xpForCraft(p, single), Skill::Smithing);
    const double three = total(xpForCraft(p, batch), Skill::Smithing);
    // Poco común 1,1; legendario 2,0
    CHECK(std::abs(three - one * (1.1 + 1.1 + 2.0) / 1.1) < 1e-6);
}

TEST_CASE("La ejecucion perfecta se registra como XP de ejecucion") {
    Progression p;
    CraftEvent e{Skill::Carpentry, CraftKind::Component, 1, {CraftUnit{1, Execution::Perfect}}};
    applyAwards(p, xpForCraft(p, e));
    CHECK(p.xpBySource(Skill::Carpentry, XpSource::Execution) > 0);
    CHECK(std::abs(p.xpBySource(Skill::Carpentry, XpSource::Execution) / p.xpBySource(Skill::Carpentry, XpSource::Base) - 0.5) < 1e-9);
}

TEST_CASE("Recoleccion de tier 2 da mas XP que tier 1") {
    Progression p;
    const double t1 = total(xpForGather(p, {Skill::Mining, 1, 1, false}), Skill::Mining);
    const double t2 = total(xpForGather(p, {Skill::Mining, 2, 1, false}), Skill::Mining);
    CHECK(t2 > t1);
}
