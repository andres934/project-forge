// Fabricación (GDD 1.2.4 y bloque 4, hito 10): fundición y herrería en el horno y el yunque, carpintería en el banco.
// Un lote hace una unidad detrás de otra y cada una gasta sus materiales al terminar, así que cancelar no pierde nada.
// Procesar es automático; forjar y tallar admiten golpes precisos opcionales, que nunca penalizan.
// El equipo sale al menos poco común, con su calidad, sus propiedades y una posibilidad fija de ser Único.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Gathering.h"
#include "forge/Gear.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace forge {

// ---- Recetas ----

enum class CraftStation { Furnace, Anvil, Bench };
FORGECORE_API const char* stationName(CraftStation s);  // «Horno», «Yunque», «Banco de carpintero»

enum class CraftOutput { Material, Tool, Gear };

struct RecipeDef {
    std::string id;    // Estable para el guardado y las métricas
    std::string name;  // Pantalla
    CraftStation station = CraftStation::Anvil;
    Skill skill = Skill::Smithing;
    CraftKind kind = CraftKind::Equipment;
    int tier = 1;
    int level = 1;
    MaterialList inputs;
    CraftOutput output = CraftOutput::Material;
    std::string outputId;  // Material, id de herramienta o id de equipo
    int outputCount = 1;
    bool needsPlan = false;
};
FORGECORE_API const std::vector<RecipeDef>& recipeCatalog();
FORGECORE_API const RecipeDef* findRecipe(const std::string& id);
FORGECORE_API std::vector<const RecipeDef*> recipesOf(CraftStation s);

// ---- Configuración ----

struct CraftingConfig {
    // Ritmo
    double processSeconds = 3.0;        // Por unidad procesada
    double componentStrikes = 4, equipmentStrikes = 5;
    GatheringConfig strikes;            // Ritmo del golpe, ventana y velocidad por nivel (como en la recolección)
    // Dominio: niveles por encima del requisito, más lo que aportan la ejecución y la estación
    double preciseMastery = 10;         // Todos los golpes precisos valen como 10 niveles
    double stationMastery = 5;          // Estación convencional del pueblo
    double masteryForBest = 60;
    // Rareza de poco común a legendario, al nivel de la receta y con el dominio al máximo (1.2.4.2)
    std::array<double, 4> rarityAtLevel{89, 8, 2.8, 0.2};
    std::array<double, 4> rarityAtBest{55, 22, 18, 5};
    double uniqueChance = 0.0001;       // Fija: ni el nivel ni los materiales la cambian
    int uniqueLevelWindow = 20;         // Solo recetas hasta 20 niveles por debajo del tuyo
    // Calidad
    double qualityBase = 0.35, qualityMastery = 0.35, qualityPrecise = 0.15, qualitySpread = 0.25;
    double uniqueQualityMin = 0.75;
    // Material suplementario: peso de su propiedad en el sorteo (nunca la garantiza ni sube su valor)
    double supplementWeight = 3.0;
    // XP fija de los hitos (1.2.4.4)
    double firstRecipeXp = 50;
    int processedEvery = 100;  double processedXp = 100;
    int componentsEvery = 50;  double componentsXp = 200;
    int objectsEvery = 100;    double objectsXp = 500;
    double firstEpicXp = 500, firstLegendaryXp = 1000, firstUniqueXp = 5000;
};

// ---- Lo aprendido y lo hecho en la partida ----

struct CraftLog {
    std::map<std::string, int> made;  // Unidades por receta
    std::set<std::string> plans;      // Planos aprendidos (recetas)
    std::set<int> rarities;           // Rarezas de épico en adelante ya conseguidas
    bool knows(const RecipeDef& r) const { return !r.needsPlan || plans.count(r.id) > 0; }
    int total(CraftKind kind) const;
};

// ---- Requisitos ----

enum class CraftBlock { None, Plan, Level, Materials, Supplement };
struct CraftCheck {
    CraftBlock block = CraftBlock::None;
    int maxUnits = 0;     // Cuántas dan los materiales
    MaterialList missing; // Lo que falta para una unidad
    bool ok() const { return block == CraftBlock::None; }
};
FORGECORE_API CraftCheck checkCraft(const RecipeDef& r, const std::string& supplement, const Progression& p, const Expedition& bag,
                                    const CraftLog& log);

// Suplementarios que admite una receta: hueso (impacto o aguante), resina (velocidad o estamina) y esquirla de cuarzo
// (crítico, solo armas). Uno por objeto.
FORGECORE_API std::vector<std::string> supplementsFor(const RecipeDef& r);
FORGECORE_API PropertyType supplementProperty(const std::string& material, bool armour);  // Count si no sirve

// ---- Tiradas ----

FORGECORE_API double craftMastery(const RecipeDef& r, int level, double preciseShare, const CraftingConfig& cfg = {});
FORGECORE_API std::array<double, 4> rarityChances(double mastery, const CraftingConfig& cfg = {});  // Suman 1
FORGECORE_API bool uniquePossible(const RecipeDef& r, int level, const CraftingConfig& cfg = {});
FORGECORE_API GearItem rollGear(const RecipeDef& r, int level, double preciseShare, const std::string& supplement, Random& rng,
                                const CraftingConfig& cfg = {}, const GearConfig& gear = {});

// ---- Trabajo en la estación ----

class FORGECORE_API CraftRun {
public:
    struct Step {
        int strikesStarted = 0;
        int impacts = 0;
        bool unitDone = false;  // Toca completeCraft() y después next()
    };

    CraftRun() = default;
    CraftRun(const RecipeDef& r, int units, int level, const CraftingConfig& cfg = {});

    Step tick(double dt);
    PreciseResult press();
    // Pasa a la unidad siguiente; false si el lote ha terminado.
    bool next(int level);
    void cancel() { active_ = false; }

    bool active() const { return active_; }
    bool processing() const { return processing_; }  // Automático, sin golpes precisos
    double progress() const;                         // De la unidad en curso, 0–1
    int unit() const { return unit_; }               // Desde 1
    int units() const { return units_; }
    double preciseShare() const { return run_.preciseShare(); }
    const GatherRun& strikes() const { return run_; }

private:
    void begin(int level);

    CraftingConfig cfg_;
    ResourceDef work_;
    GatherRun run_;
    bool active_ = false;
    bool processing_ = false;
    bool strikePending_ = false;
    double elapsed_ = 0;
    int unit_ = 0, units_ = 0;
};

// ---- Resultado de una unidad ----

struct CraftOutcome {
    bool ok = false;  // false: ya no había materiales; no se gasta nada
    std::string material;
    int materialCount = 0;
    std::string toolId;
    int gearUid = 0;
    Rarity rarity = Rarity::Common;
    bool firstTime = false;                // Primera vez que se hace esta receta
    std::vector<std::string> milestones;   // Textos para enseñar
    XpAwards awards;
};
FORGECORE_API CraftOutcome completeCraft(const RecipeDef& r, const std::string& supplement, double preciseShare, const Progression& p,
                                         Expedition& bag, ToolBelt& tools, GearBag& gear, CraftLog& log, Random& rng,
                                         const CraftingConfig& cfg = {}, const GearConfig& gearCfg = {}, const ExperienceConfig& xp = {});

} // namespace forge
