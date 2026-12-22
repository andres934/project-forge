// Recolección: tala y minería (GDD 1.2.3 y bloque 4, hito 9).
// Un recurso pide a la vez nivel de disciplina y tier de herramienta. La extracción es una secuencia automática de
// golpes, cancelable, con precisión opcional que solo premia. Los árboles caen y se procesan aparte. Los materiales y
// la XP llegan al completar la operación y después se comprueba si la herramienta se rompe.
// Cifras y catálogo PROVISIONALES y configurables («Catálogo mínimo de materiales MVP1»).
#pragma once

#include "forge/Death.h"
#include "forge/Experience.h"
#include "forge/Export.h"
#include "forge/Random.h"

#include <map>
#include <string>
#include <vector>

namespace forge {

// ---- Catálogo ----

struct ResourceDef {
    std::string id;        // «veta_cobre»: estable para mapas y métricas
    std::string name;      // «Veta de cobre»
    std::string material;  // «Mineral de cobre»: lo que entra en el inventario
    Skill skill = Skill::Mining;
    int tier = 1;          // Tier del recurso (XP) y de la herramienta que pide
    int level = 1;         // Nivel de disciplina que pide
    double strikes = 8;    // Golpes para completar la extracción o tumbar el árbol
    int minUnits = 1, maxUnits = 2;
    std::string rareMaterial;  // Hallazgo raro
    double rareChance = 0;
    double respawnSeconds = 300;  // s de juego jugado
    double wear = 1;       // Desgaste de la herramienta por operación (tamaño)
    bool isTree() const { return skill == Skill::Woodcutting; }
};
FORGECORE_API const std::vector<ResourceDef>& resourceCatalog();
FORGECORE_API const ResourceDef* findResource(const std::string& id);

struct ToolDef {
    std::string id;    // «pico_bronce»
    std::string name;  // «Pico de bronce»
    Skill skill = Skill::Mining;
    int tier = 1;
    int level = 1;               // Nivel de disciplina para usarla
    double speed = 1.0;
    double guaranteedWear = 40;  // Operaciones (de tamaño 1) que aguanta seguro
};
FORGECORE_API const std::vector<ToolDef>& toolCatalog();
FORGECORE_API const ToolDef* findTool(const std::string& id);
FORGECORE_API const ToolDef* findTool(Skill skill, int tier);

struct GatheringConfig {
    // Ritmo de los golpes
    double strikeSeconds = 1.1;
    double impactFraction = 0.6;        // Momento del impacto dentro de cada golpe
    double speedAtMaxLevel = 0.5;       // +50 % de velocidad al nivel 99
    double exhaustedSlowdown = 1.6;     // Sin estamina cada golpe tarda más, pero no se corta
    double processSeconds = 1.5;        // Procesar un tronco caído
    // Precisión opcional: ventana alrededor del impacto (s) y golpes extra que vale cada acierto
    double preciseBefore = 0.16, preciseAfter = 0.08;
    double preciseProgress = 0.5;
    // Rendimiento por nivel por encima del requisito
    double extraUnitPerLevel = 0.01, extraUnitMax = 0.6;
    double rarePerLevel = 0.02;         // +2 % (relativo) de probabilidad de hallazgo por nivel
    // Estamina por golpe: baja con el nivel absoluto hasta cero (1.2.3)
    double staminaPerStrike = 6.0;
    int staminaFreeLevel = 80;
    // Rotura: pasada la vida garantizada, la probabilidad por operación crece poco a poco
    double breakPerWear = 0.01, breakMax = 0.5;
    // XP extra: hallazgo raro (parte de la XP de la operación), primer material de cada tipo e hitos por cantidad
    double rareXpShare = 0.5;
    double discoveryXp = 25;
    int milestoneEvery = 100;
    double milestoneXp = 100;
};

FORGECORE_API double gatherStaminaCost(int level, const GatheringConfig& cfg = {});
FORGECORE_API double gatherSpeed(int level, const ToolDef& tool, const GatheringConfig& cfg = {});

// ---- Herramientas ----

// Estado que ve el jugador: nunca la probabilidad exacta.
enum class ToolCondition { Good, Worn, Fragile };
FORGECORE_API const char* toolConditionName(ToolCondition c);

// Ranuras propias, fuera del inventario; se elige sola la mejor que puedas usar. Una de cada tipo como mucho.
class FORGECORE_API ToolBelt {
public:
    static ToolBelt starting();  // Pico y hacha de bronce (4.1)

    // Añade una herramienta nueva (si ya la tenías, la sustituye sin desgaste).
    bool give(const std::string& id);
    bool has(const std::string& id) const { return wear_.count(id) > 0; }
    bool hasAny(Skill skill) const;
    const ToolDef* best(Skill skill, int level) const;
    double wear(const std::string& id) const;
    ToolCondition condition(const std::string& id) const;
    double breakChance(const std::string& id, double extraWear, const GatheringConfig& cfg = {}) const;
    // Suma el desgaste de una operación completada y tira la rotura. true = se ha roto (y desaparece).
    bool use(const std::string& id, double amount, Random& rng, const GatheringConfig& cfg = {});

    const std::map<std::string, double>& items() const { return wear_; }
    void restore(const std::map<std::string, double>& items);

private:
    std::map<std::string, double> wear_;  // id → desgaste acumulado
};

// ---- Requisitos ----

enum class GatherBlock { None, Level, NoTool, ToolTier };
struct GatherCheck {
    GatherBlock block = GatherBlock::None;
    const ToolDef* tool = nullptr;  // La que se usará
    bool ok() const { return block == GatherBlock::None; }
};
FORGECORE_API GatherCheck checkGather(const ResourceDef& r, const ToolBelt& tools, int level);

// ---- Secuencia de golpes ----

enum class PreciseResult { Hit, Miss, Ignored };  // Ignored: ya se intentó en este golpe o no hay secuencia

class FORGECORE_API GatherRun {
public:
    struct Step {
        int strikesStarted = 0;  // Golpes que empiezan en este paso (animación)
        int impacts = 0;         // Golpes que llegan (estamina, sonido)
        bool completed = false;
    };

    GatherRun() = default;
    GatherRun(const ResourceDef& r, const ToolDef& tool, int level, const GatheringConfig& cfg = {});

    // slow: sin estamina.
    Step tick(double dt, bool slow = false);
    PreciseResult press();
    void cancel() { active_ = false; }

    bool active() const { return active_; }
    double progress() const;                 // 0–1
    double strikeSeconds() const { return interval_; }
    double strikeFraction() const { return interval_ > 0 ? elapsed_ / interval_ : 0; }
    // Franja de precisión dentro del golpe, como fracción (para el HUD).
    double windowStart() const;
    double windowEnd() const;
    double impactFraction() const { return cfg_.impactFraction; }
    bool pressedThisStrike() const { return pressed_; }
    int preciseHits() const { return precise_; }
    double preciseShare() const { return impacts_ > 0 ? static_cast<double>(precise_) / impacts_ : 0; }

private:
    GatheringConfig cfg_;
    bool active_ = false;
    bool startPending_ = false;
    bool impacted_ = false;
    bool pressed_ = false;
    double baseInterval_ = 1, interval_ = 1;
    double elapsed_ = 0;
    double needed_ = 1, done_ = 0;
    int impacts_ = 0, precise_ = 0;
};

// Qué golpe de pico toca según lo alta que sea la roca donde cae la punta. tips: altura de la punta en el impacto de cada
// golpe (cm). Clavarse un poco se ve bien; quedarse en el aire no, así que cuenta el doble. Devuelve 0 si no hay golpes.
FORGECORE_API int strikeForSurface(double surface, const std::vector<double>& tips);

// ---- Resultado de una operación completada ----

using GatherLog = std::map<std::string, int>;  // Unidades recogidas en toda la partida, por material

struct GatherOutcome {
    MaterialList materials;
    XpAwards awards;
    int units = 0;
    bool rare = false;
    bool discovery = false;
    int milestone = 0;  // Unidades totales del hito alcanzado (0 = ninguno)
    std::string brokenTool;
};

// Tira cantidades y hallazgo, calcula la XP, actualiza el registro y, al final, desgasta la herramienta.
FORGECORE_API GatherOutcome completeGather(const ResourceDef& r, const std::string& toolId, double preciseShare,
                                           const Progression& p, ToolBelt& tools, GatherLog& log, Random& rng,
                                           const GatheringConfig& cfg = {}, const ExperienceConfig& xp = {});

// ---- Estado del recurso en el mundo ----

enum class NodeState { Available, Felled, Depleted };

struct NodeConfig {
    bool tree = false;
    double respawnSeconds = 300;
    double minPlayerDistance = 2500;  // cm: nunca reaparece con el jugador al lado
};

class FORGECORE_API ResourceNode {
public:
    explicit ResourceNode(NodeConfig cfg = {}) : cfg_(cfg) {}

    NodeState state() const { return state_; }
    void fell(double preciseShare);  // Árbol tumbado: queda el tronco por procesar
    void deplete();
    double preciseShare() const { return precise_; }
    // Reaparece tras el tiempo de juego, lejos y sin que se vea (4.3). Un tronco sin procesar también se renueva.
    bool tick(double dt, double playerDistance, bool visible);
    double respawnLeft() const;
    void reset();

private:
    NodeConfig cfg_;
    NodeState state_ = NodeState::Available;
    double since_ = 0;
    double precise_ = 0;
};

} // namespace forge
