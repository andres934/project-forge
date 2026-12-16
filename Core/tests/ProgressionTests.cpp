#include "Test.h"

#include "forge/Experience.h"

#include <cmath>

using namespace forge;

TEST_CASE("La curva empieza en 1 y termina en 99") {
    const CurveConfig c;
    CHECK(xpForLevel(c, 1) == 0);
    CHECK(std::abs(xpForLevel(c, 99) - c.maxXp) < 1e-6);
    CHECK(levelForXp(c, 0) == 1);
    CHECK(levelForXp(c, c.maxXp) == 99);
    CHECK(levelForXp(c, c.maxXp * 10) == 99);
}

TEST_CASE("levelForXp es la inversa exacta de xpForLevel") {
    const CurveConfig c;
    for (int level = 1; level <= 99; ++level) {
        const double xp = xpForLevel(c, level);
        CHECK(levelForXp(c, xp) == level);
        if (level > 1) CHECK(levelForXp(c, xp - 0.001) == level - 1);
    }
}

TEST_CASE("Con exponente 2,4 la mitad de la XP llega cerca del nivel 74-75") {
    const CurveConfig c;
    const int half = levelForXp(c, c.maxXp / 2);
    CHECK(half >= 73 && half <= 75);
}

TEST_CASE("El multiplicador por nivel decrece hasta el minimo") {
    const CurveConfig c;
    CHECK(levelMultiplier(c, 1) == 1.0);
    CHECK(std::abs(levelMultiplier(c, 99) - c.multiplierMin) < 1e-9);
    for (int level = 2; level <= 99; ++level) CHECK(levelMultiplier(c, level) < levelMultiplier(c, level - 1));
}

TEST_CASE("Los perfiles de balance multiplican la XP") {
    ProgressionConfig cfg;
    cfg.profile = BalanceProfile::Development;
    Progression p(cfg);
    p.grant(Skill::Mining, 100);
    CHECK(std::abs(p.xp(Skill::Mining) - 500) < 1e-9);
}

TEST_CASE("La XP se guarda por origen y no pasa del maximo") {
    Progression p;
    p.grant(Skill::Smithing, 100, XpSource::Base);
    p.grant(Skill::Smithing, 50, XpSource::Execution);
    CHECK(p.xpBySource(Skill::Smithing, XpSource::Base) == 100);
    CHECK(p.xpBySource(Skill::Smithing, XpSource::Execution) == 50);
    p.grant(Skill::Smithing, 1e12);
    CHECK(p.level(Skill::Smithing) == 99);
    CHECK(p.xp(Skill::Smithing) == p.config().curves[index(Skill::Smithing)].maxXp);
}

TEST_CASE("El nivel total suma las 19 disciplinas sin afinidades") {
    Progression p;
    CHECK(p.totalLevel() == 19);
    p.setLevel(Skill::AffinityGauntlets, 50);
    CHECK(p.totalLevel() == 19);
    p.setLevel(Skill::Attack, 10);
    CHECK(p.totalLevel() == 28);
}

TEST_CASE("Nivel de combate con el modelo C") {
    Progression p;
    p.setLevel(Skill::Attack, 40);
    p.setLevel(Skill::Strength, 20);
    p.setLevel(Skill::Agility, 30);
    p.setLevel(Skill::Defence, 20);
    // O = (40 + max(20, 30)) / 2 = 35; NC = 0,75 * 35 + 0,25 * 20 = 31,25
    CHECK(std::abs(combatLevel(p) - 31.25) < 1e-9);
}

TEST_CASE("Dificultad relativa por diferencia de nivel") {
    CHECK(relativeDifficulty(30, 10) == Difficulty::Gray);
    CHECK(relativeDifficulty(30, 20) == Difficulty::Green);
    CHECK(relativeDifficulty(30, 30) == Difficulty::White);
    CHECK(relativeDifficulty(30, 38) == Difficulty::Orange);
    CHECK(relativeDifficulty(30, 50) == Difficulty::Red);
}
