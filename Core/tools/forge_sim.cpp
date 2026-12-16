// Simulador de ritmo de progresión.
//   forge_sim                 informe con el perfil x1
//   forge_sim --perfil x5     informe con otro perfil (x5, x2, x1, x075)
//   forge_sim --calibrar      busca las escalas de XP que cumplen las horas objetivo de 1.4.2
//   forge_sim --csv           informe en CSV
#include "forge/Simulation.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace forge;

namespace {

struct Target {
    Skill skill;
    double hours;  // Punto medio del objetivo de 1.4.2
};

const Target kTargets[] = {
    {Skill::Attack, 70},   {Skill::Strength, 70},  {Skill::Defence, 70},     {Skill::Agility, 80},
    {Skill::Endurance, 80}, {Skill::Vitality, 80}, {Skill::AffinityGauntlets, 50}, {Skill::AffinitySword, 50},
    {Skill::Woodcutting, 27.5}, {Skill::Mining, 27.5}, {Skill::Smithing, 20}, {Skill::Carpentry, 20},
};

std::vector<SimulationReport> runAll(const SimulationConfig& cfg) {
    return {simulateCombat(balancedGauntlets(), cfg), simulateCombat(dodgerGauntlets(), cfg),
            simulateCombat(tankSword(), cfg),          simulateGathering(woodcutter(), cfg),
            simulateGathering(miner(), cfg),           simulateCrafting(blacksmith(), cfg),
            simulateCrafting(carpenter(), cfg)};
}

// Informe de referencia para cada disciplina: el equilibrado para combate y físicas,
// el tanque para la afinidad de espada, y el de su oficio para el resto.
double referenceHours(const std::vector<SimulationReport>& r, Skill s) {
    if (s == Skill::AffinitySword) return r[2].hoursFor(s);
    for (const SimulationReport& rep : r) {
        const double h = rep.hoursFor(s);
        if (h >= 0) return h;
    }
    return -1;
}

void printReport(const std::vector<SimulationReport>& reports, bool csv) {
    if (csv) std::printf("perfil,disciplina,h20,h40,h60,h80,h99\n");
    for (const SimulationReport& r : reports) {
        if (!csv) std::printf("\n%s\n  %-22s %7s %7s %7s %7s %7s\n", r.archetype.c_str(), "Disciplina", "20", "40", "60", "80", "99");
        for (const SkillTimeline& t : r.skills) {
            if (csv) {
                std::printf("%s,%s", r.archetype.c_str(), skillName(t.skill));
                for (double h : t.hoursTo) std::printf(",%.2f", h);
                std::printf("\n");
                continue;
            }
            std::printf("  %-22s", skillName(t.skill));
            for (double h : t.hoursTo) {
                if (h < 0) std::printf(" %7s", "-");
                else std::printf(" %6.1fh", h);
            }
            std::printf("\n");
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    SimulationConfig cfg;
    bool calibrate = false;
    bool csv = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--calibrar") == 0) calibrate = true;
        else if (std::strcmp(argv[i], "--csv") == 0) csv = true;
        else if (std::strcmp(argv[i], "--perfil") == 0 && i + 1 < argc) {
            const std::string v = argv[++i];
            if (v == "x5") cfg.progression.profile = BalanceProfile::Development;
            else if (v == "x2") cfg.progression.profile = BalanceProfile::Testing;
            else if (v == "x075") cfg.progression.profile = BalanceProfile::Extended;
        }
    }

    if (calibrate) {
        for (int round = 0; round < 12; ++round) {
            const auto reports = runAll(cfg);
            for (const Target& t : kTargets) {
                const double h = referenceHours(reports, t.skill);
                double& scale = cfg.experience.rateScale[index(t.skill)];
                // Si no llega a 99 dentro del límite, se dobla la tasa; si llega, se corrige en proporción.
                scale *= h < 0 ? 2.0 : h / t.hours;
            }
        }
        std::printf("Escalas calibradas (multiplican las actuales de ExperienceConfig::defaultRateScale):\n");
        for (const Target& t : kTargets) {
            std::printf("    %-22s %.4f  (objetivo %.1f h)\n", skillName(t.skill),
                        cfg.experience.rateScale[index(t.skill)], t.hours);
        }
    }

    std::printf("Perfil de balance: %s\n", profileName(cfg.progression.profile));
    printReport(runAll(cfg), csv);
    return 0;
}
