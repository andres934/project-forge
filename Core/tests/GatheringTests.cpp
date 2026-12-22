#include "Test.h"

#include "forge/Gathering.h"
#include "forge/Save.h"

#include <cmath>

using namespace forge;

namespace {

bool closeTo(double a, double b, double eps = 1e-6) { return std::abs(a - b) < eps; }

Progression withLevel(Skill s, int level) {
    Progression p(defaultProgressionConfig());
    p.setLevel(s, level);
    return p;
}

// Segundos hasta completar la secuencia, acertando o no la precisión en cada golpe.
double runSeconds(GatherRun run, bool precise, double dt = 1.0 / 60.0) {
    double t = 0;
    while (run.active() && t < 120) {
        run.tick(dt);
        t += dt;
        if (precise && run.strikeFraction() >= run.windowStart() && run.strikeFraction() <= run.windowEnd()) run.press();
    }
    return t;
}

} // namespace

TEST_CASE("Recolección: el catálogo es coherente con sus herramientas") {
    CHECK(resourceCatalog().size() == 6);
    for (const ResourceDef& r : resourceCatalog()) {
        const ToolDef* tool = findTool(r.skill, r.tier);
        CHECK(tool != nullptr);
        CHECK(tool && tool->level <= r.level);
        CHECK(r.minUnits >= 1 && r.maxUnits >= r.minUnits);
        CHECK(findResource(r.id) == &r);
    }
    CHECK(findResource("nada") == nullptr);
}

TEST_CASE("Recolección: nivel y herramienta son requisitos a la vez") {
    const ResourceDef& iron = *findResource("veta_hierro");
    ToolBelt tools = ToolBelt::starting();
    CHECK(checkGather(*findResource("veta_cobre"), tools, 1).ok());
    CHECK(checkGather(*findResource("veta_carbon"), tools, 9).block == GatherBlock::Level);
    CHECK(checkGather(iron, tools, 19).block == GatherBlock::Level);
    CHECK(checkGather(iron, tools, 20).block == GatherBlock::ToolTier);
    tools.give("pico_acero");
    CHECK(checkGather(iron, tools, 20).ok());
    CHECK(checkGather(iron, tools, 20).tool->id == "pico_acero");
    // El acero pide nivel 20: antes se usa sola la de bronce.
    CHECK(checkGather(*findResource("veta_cobre"), tools, 5).tool->id == "pico_bronce");
    CHECK(checkGather(iron, ToolBelt(), 50).block == GatherBlock::NoTool);
}

TEST_CASE("Recolección: extraer una veta o tumbar un árbol cuesta entre 5 y 10 s") {
    const ToolBelt tools = ToolBelt::starting();
    for (const char* id : {"veta_cobre", "veta_estano", "arbol_pino"}) {
        const ResourceDef& r = *findResource(id);
        const double extra = r.isTree() ? GatheringConfig{}.processSeconds : 0;
        const double plain = runSeconds(GatherRun(r, *tools.best(r.skill, 1), 1), false) + extra;
        const double precise = runSeconds(GatherRun(r, *tools.best(r.skill, 1), 1), true) + extra;
        CHECK(plain >= 5 && plain <= 10);
        CHECK(precise < plain);
        // Ritmo del simulador (forge_sim): 6–7 s por unidad con herramienta T1, sin contar los paseos.
        const double perUnit = plain / ((r.minUnits + r.maxUnits) * 0.5);
        CHECK(perUnit > 4.0 && perUnit < 7.5);
    }
}

TEST_CASE("Recolección: el nivel y la herramienta aceleran, y sin estamina se va más despacio") {
    const ResourceDef& r = *findResource("veta_cobre");
    const double base = runSeconds(GatherRun(r, *findTool("pico_bronce"), 1), false);
    CHECK(runSeconds(GatherRun(r, *findTool("pico_bronce"), 60), false) < base);
    CHECK(runSeconds(GatherRun(r, *findTool("pico_acero"), 20), false) < base / 1.25);
    GatherRun slow(r, *findTool("pico_bronce"), 1);
    double t = 0;
    while (slow.active()) {
        slow.tick(0.01, true);
        t += 0.01;
    }
    CHECK(t > base * 1.4);
}

TEST_CASE("Recolección: el resultado no depende de los fotogramas por segundo") {
    const ResourceDef& r = *findResource("veta_cobre");
    GatherRun a(r, *findTool("pico_bronce"), 1);
    const GatherRun::Step whole = a.tick(60.0);
    CHECK(whole.completed && whole.impacts == 8 && whole.strikesStarted == 8);
    CHECK(closeTo(runSeconds(GatherRun(r, *findTool("pico_bronce"), 1), false, 1.0 / 144), 
               runSeconds(GatherRun(r, *findTool("pico_bronce"), 1), false, 1.0 / 20), 0.06));
}

TEST_CASE("Recolección: fallar la precisión no penaliza y solo cuenta un intento por golpe") {
    const ResourceDef& r = *findResource("veta_cobre");
    GatherRun run(r, *findTool("pico_bronce"), 1);
    CHECK(run.press() == PreciseResult::Ignored);  // Aún no ha empezado
    run.tick(0.05);
    CHECK(run.press() == PreciseResult::Miss);
    run.tick(run.strikeSeconds() * run.impactFraction() - 0.1);
    CHECK(run.press() == PreciseResult::Ignored);
    run.tick(0.06);
    CHECK(closeTo(run.progress(), 1.0 / 8));  // El golpe fallado cuenta igual
    run.tick(run.strikeSeconds());
    CHECK(run.press() == PreciseResult::Hit);
    CHECK(closeTo(run.progress(), 2.5 / 8));
    CHECK(closeTo(run.preciseShare(), 0.5));
}

TEST_CASE("Recolección: cancelar corta la secuencia") {
    GatherRun run(*findResource("veta_cobre"), *findTool("pico_bronce"), 1);
    run.tick(2.0);
    run.cancel();
    const GatherRun::Step s = run.tick(60.0);
    CHECK(!s.completed && s.impacts == 0 && !run.active());
}

TEST_CASE("Recolección: la estamina por golpe baja con el nivel hasta cero en el 80") {
    CHECK(closeTo(gatherStaminaCost(1), 6.0));
    CHECK(gatherStaminaCost(40) < gatherStaminaCost(20));
    CHECK(closeTo(gatherStaminaCost(80), 0));
    CHECK(closeTo(gatherStaminaCost(99), 0));
}

TEST_CASE("Herramientas: nunca se rompen antes de su vida garantizada y después acaban rompiéndose") {
    int shortest = 100000, longest = 0;
    for (std::uint64_t seed = 1; seed <= 300; ++seed) {
        Random rng(seed);
        ToolBelt b = ToolBelt::starting();
        int ops = 0;
        while (b.has("pico_bronce") && ops < 1000) {
            b.use("pico_bronce", 1, rng);
            ++ops;
        }
        shortest = std::min(shortest, ops);
        longest = std::max(longest, ops);
        CHECK(b.has("hacha_bronce"));  // Cada herramienta tiene su propio desgaste
    }
    CHECK(shortest > 40);
    CHECK(longest < 110);
}

TEST_CASE("Herramientas: el estado se cuenta con palabras y una nueva empieza sin desgaste") {
    Random rng(3);
    ToolBelt b = ToolBelt::starting();
    CHECK(b.condition("pico_bronce") == ToolCondition::Good);
    b.use("pico_bronce", 25, rng);
    CHECK(b.condition("pico_bronce") == ToolCondition::Worn);
    b.use("pico_bronce", 15, rng);
    CHECK(b.condition("pico_bronce") == ToolCondition::Fragile);
    CHECK(b.breakChance("pico_bronce", 0) == 0);
    CHECK(b.give("pico_bronce"));
    CHECK(b.condition("pico_bronce") == ToolCondition::Good);
    CHECK(!b.give("pico_de_carton"));
}

TEST_CASE("Recolección: al completar llegan materiales y XP, con extra por precisión y por descubrir") {
    const ResourceDef& r = *findResource("veta_cobre");
    const Progression p(defaultProgressionConfig());
    auto total = [](const GatherOutcome& o) {
        double sum = 0;
        for (const XpAward& a : o.awards) sum += a.amount;
        return sum;
    };
    ToolBelt t1 = ToolBelt::starting(), t2 = ToolBelt::starting();
    GatherLog l1, l2;
    Random r1(9), r2(9);
    const GatherOutcome plain = completeGather(r, "pico_bronce", 0, p, t1, l1, r1);
    const GatherOutcome precise = completeGather(r, "pico_bronce", 1, p, t2, l2, r2);
    CHECK(plain.units >= 1 && plain.units <= 2);
    CHECK(plain.units == precise.units);
    CHECK(plain.materials.front().id == "Mineral de cobre");
    CHECK(plain.discovery);
    CHECK(total(precise) > total(plain));
    CHECK(closeTo(t1.wear("pico_bronce"), 1));
    CHECK(!completeGather(r, "pico_bronce", 0, p, t1, l1, r1).discovery || l1.size() > 1);
}

TEST_CASE("Recolección: cada 100 unidades hay un hito y el nivel mejora rendimiento y hallazgos") {
    const ResourceDef& r = *findResource("arbol_pino");
    auto average = [&](int level, double& rares, int& milestones) {
        const Progression p = withLevel(Skill::Woodcutting, level);
        ToolBelt tools;
        GatherLog log;
        Random rng(17);
        int rare = 0;
        milestones = 0;
        for (int i = 0; i < 4000; ++i) {
            const GatherOutcome o = completeGather(r, "", 0, p, tools, log, rng);
            rare += o.rare;
            milestones += o.milestone > 0;
        }
        rares = rare / 4000.0;
        return log["Tronco de pino"] / 4000.0;
    };
    double rareLow = 0, rareHigh = 0;
    int marksLow = 0, marksHigh = 0;
    const double low = average(1, rareLow, marksLow), high = average(60, rareHigh, marksHigh);
    CHECK(low > 1.4 && low < 1.6);
    CHECK(high > low + 0.4);
    CHECK(rareLow > 0.035 && rareLow < 0.065);
    CHECK(rareHigh > rareLow);
    CHECK(marksLow >= 58);
}

TEST_CASE("Recurso: la veta se agota y reaparece tras su tiempo, lejos y sin verse") {
    ResourceNode n({false, 300, 2500});
    n.fell(0.5);  // Una veta no cae: se agota
    CHECK(n.state() == NodeState::Depleted);
    CHECK(!n.tick(299, 9000, false));
    CHECK(!n.tick(2, 9000, true));
    CHECK(!n.tick(1, 1000, false));
    CHECK(n.respawnLeft() == 0);
    CHECK(n.tick(1, 9000, false));
    CHECK(n.state() == NodeState::Available);
}

TEST_CASE("Recurso: el árbol tumbado espera a que lo proceses") {
    ResourceNode n({true, 300, 2500});
    n.fell(0.75);
    CHECK(n.state() == NodeState::Felled);
    CHECK(closeTo(n.preciseShare(), 0.75));
    n.tick(100, 0, true);
    n.deplete();
    CHECK(n.state() == NodeState::Depleted);
    CHECK(closeTo(n.respawnLeft(), 300));
    n.tick(300, 9000, false);
    CHECK(n.state() == NodeState::Available);
    CHECK(closeTo(n.preciseShare(), 0));
}

TEST_CASE("Partida: guarda herramientas y registro; una partida anterior no trae ninguna") {
    SaveData s;
    s.hasTools = true;
    s.tools = {{"pico_bronce", 12.5}};
    s.gathered = {{"Mineral de cobre", 34}};
    const LoadResult r = parseSave(serializeSave(s));
    CHECK(r.status == LoadStatus::Ok);
    CHECK(r.data.hasTools);
    CHECK(r.data.unknown.empty());
    ToolBelt b;
    b.restore(r.data.tools);
    CHECK(closeTo(b.wear("pico_bronce"), 12.5));
    CHECK(!b.has("hacha_bronce"));
    CHECK(r.data.gathered.at("Mineral de cobre") == 34);
    CHECK(!parseSave(serializeSave(SaveData{})).data.hasTools);
}

TEST_CASE("Recoleccion: el pico elige la altura del golpe segun la roca que tiene delante") {
    const std::vector<double> tips = {60, 40, 20};
    CHECK(strikeForSurface(140, tips) == 0);  // Pared: el golpe de siempre
    CHECK(strikeForSurface(58, tips) == 0);
    CHECK(strikeForSurface(45, tips) == 1);
    CHECK(strikeForSurface(24, tips) == 2);
    CHECK(strikeForSurface(0, tips) == 2);    // Borde muy bajo: el más bajo que haya
    CHECK(strikeForSurface(50, {}) == 0);
}
