#include "Test.h"

#include "forge/Attributes.h"

#include <cmath>

using namespace forge;

namespace {
bool approx(double a, double b) { return std::abs(a - b) < 1e-9; }
} // namespace

TEST_CASE("Orden de operaciones: porcentajes sumados y aplicados una vez") {
    StatValue v;
    v.base = 100;
    v.addFlat("Anillo", 20);
    v.addPercent("Comida", 0.10);
    v.addPercent("Habilidad", 0.20);
    CHECK(approx(v.value(), 120 * 1.30));  // No 120 * 1,1 * 1,2
    v.cap = 150;
    CHECK(approx(v.value(), 150));
}

TEST_CASE("Dano melee reparte Ataque 20 % y el resto entre Fuerza y Agilidad") {
    Progression p;
    p.setLevel(Skill::Attack, 50);
    p.setLevel(Skill::Strength, 30);
    p.setLevel(Skill::Agility, 70);
    WeaponProfile dagger{0, 0.3, 4, 15, 0.6};  // 30/70
    // 2 * (0,2 * 50 + 0,8 * (30 * 0,3 + 70 * 0,7)) = 2 * (10 + 46,4) = 112,8
    CHECK(approx(meleeDamage(p, dagger).value(), 112.8));
    WeaponProfile sword{25, 1.0, 2, 50, 0.8};
    // 2 * (10 + 0,8 * 30) + 25 = 93
    CHECK(approx(meleeDamage(p, sword).value(), 93));
}

TEST_CASE("Mitigacion con K = 100: 50 → 33 %, 100 → 50 %, 200 → 67 %") {
    CHECK(std::abs(mitigation(50, 0, 1) - 1.0 / 3.0) < 1e-9);
    CHECK(approx(mitigation(100, 0, 1), 0.5));
    CHECK(std::abs(mitigation(200, 0, 1) - 2.0 / 3.0) < 1e-9);
    CHECK(approx(mitigation(100, 100, 1), 0));         // La penetracion anula la defensa
    CHECK(mitigation(100, 0, 3) < mitigation(100, 0, 1));  // Atacantes de tier mayor penetran mas
}

TEST_CASE("Bloqueo sobre el resto de la armadura, sin duplicar") {
    WeaponProfile guard{10, 1, 2, 50, 0.8};
    const HitResult block = resolveIncomingHit(100, 100, 0, 1, DefenceAction::Block, guard);
    CHECK(approx(block.byArmour, 50));
    CHECK(approx(block.byBlock, 40));
    CHECK(approx(block.taken, 10));
    CHECK(block.staminaCost > 0);
    const HitResult perfect = resolveIncomingHit(100, 100, 0, 1, DefenceAction::PerfectBlock, guard);
    CHECK(approx(perfect.taken, 0));
    CHECK(perfect.staminaCost < block.staminaCost);
}

TEST_CASE("Critico de ejecucion y estadistico no se acumulan") {
    Random rng(1);
    const CritResult exec = resolveCrit(100, 1.0, true, rng);
    CHECK(exec.critical && exec.fromExecution);
    CHECK(approx(exec.damage, 150));  // No 225
    const CritResult none = resolveCrit(100, 0.0, false, rng);
    CHECK(!none.critical && approx(none.damage, 100));
}

TEST_CASE("Vida, estamina y clase de peso") {
    Progression p;
    CHECK(approx(maxHealth(p).value(), 100));
    p.setLevel(Skill::Vitality, 11);
    CHECK(approx(maxHealth(p).value(), 200));
    CHECK(weightClass(5) == WeightClass::Light);
    CHECK(weightClass(12) == WeightClass::Medium);  // Conjunto de bronce
    CHECK(weightClass(16) == WeightClass::Heavy);
}
