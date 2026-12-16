#include "Test.h"

#include "forge/Simulation.h"

using namespace forge;

namespace {
bool within(double h, double lo, double hi) { return h >= lo && h <= hi; }
} // namespace

TEST_CASE("El perfil equilibrado cumple las horas objetivo de 1.4.2") {
    const SimulationReport r = simulateCombat(balancedGauntlets());
    CHECK(within(r.hoursFor(Skill::Attack), 60, 80));
    CHECK(within(r.hoursFor(Skill::Strength), 60, 80));
    CHECK(within(r.hoursFor(Skill::Defence), 60, 80));
    CHECK(within(r.hoursFor(Skill::Agility), 60, 100));
    CHECK(within(r.hoursFor(Skill::Endurance), 60, 100));
    CHECK(within(r.hoursFor(Skill::Vitality), 60, 100));
    CHECK(within(r.hoursFor(Skill::AffinityGauntlets), 40, 60));
}

TEST_CASE("Recoleccion y fabricacion cumplen sus horas objetivo") {
    CHECK(within(simulateGathering(woodcutter()).hoursFor(Skill::Woodcutting), 20, 35));
    CHECK(within(simulateGathering(miner()).hoursFor(Skill::Mining), 20, 35));
    CHECK(within(simulateCrafting(blacksmith()).hoursFor(Skill::Smithing), 15, 25));
    CHECK(within(simulateCrafting(carpenter()).hoursFor(Skill::Carpentry), 15, 25));
}

TEST_CASE("Quien aguanta golpes gana mas vitalidad que quien esquiva (decision de MVP1)") {
    const double tank = simulateCombat(tankSword()).hoursFor(Skill::Vitality);
    const double dodger = simulateCombat(dodgerGauntlets()).hoursFor(Skill::Vitality);
    CHECK(tank > 0 && dodger > tank);
}

TEST_CASE("El perfil x5 es unas cinco veces mas rapido") {
    SimulationConfig fast;
    fast.progression.profile = BalanceProfile::Development;
    const double normal = simulateGathering(woodcutter()).hoursFor(Skill::Woodcutting);
    const double x5 = simulateGathering(woodcutter(), fast).hoursFor(Skill::Woodcutting);
    CHECK(within(normal / x5, 4.5, 5.5));
}
