#include "forge/Gathering.h"

#include <algorithm>
#include <cmath>

namespace forge {

// ---------------------------------------------------------------- Catálogo

const std::vector<ResourceDef>& resourceCatalog() {
    // PROVISIONAL (GDD, Parte IV). Unos 6 s por unidad con herramienta T1, el ritmo que usa el simulador.
    static const std::vector<ResourceDef> catalog = {
        {"veta_cobre", "Veta de cobre", "Mineral de cobre", Skill::Mining, 1, 1, 8, 1, 2, "Esquirla de cuarzo", 0.05, 300, 1},
        {"veta_estano", "Veta de estano", "Mineral de estano", Skill::Mining, 1, 1, 8, 1, 2, "Esquirla de cuarzo", 0.05, 300, 1},
        {"veta_carbon", "Veta de carbon", "Carbon", Skill::Mining, 1, 10, 8, 1, 2, "Esquirla de cuarzo", 0.05, 360, 1},
        {"veta_hierro", "Veta de hierro", "Mineral de hierro", Skill::Mining, 2, 20, 10, 1, 2, "Esquirla de cuarzo", 0.08, 600, 1.25},
        {"arbol_pino", "Pino", "Tronco de pino", Skill::Woodcutting, 1, 1, 5, 1, 2, "Resina", 0.05, 300, 1},
        {"arbol_roble", "Roble", "Tronco de roble", Skill::Woodcutting, 2, 20, 7, 1, 2, "Resina", 0.08, 600, 1.25},
    };
    return catalog;
}

const ResourceDef* findResource(const std::string& id) {
    for (const ResourceDef& r : resourceCatalog()) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

const std::vector<ToolDef>& toolCatalog() {
    static const std::vector<ToolDef> catalog = {
        {"pico_bronce", "Pico de bronce", Skill::Mining, 1, 1, 1.0, 40},
        {"pico_acero", "Pico de acero", Skill::Mining, 2, 20, 1.3, 60},
        {"hacha_bronce", "Hacha de bronce", Skill::Woodcutting, 1, 1, 1.0, 40},
        {"hacha_acero", "Hacha de acero", Skill::Woodcutting, 2, 20, 1.3, 60},
    };
    return catalog;
}

const ToolDef* findTool(const std::string& id) {
    for (const ToolDef& t : toolCatalog()) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

const ToolDef* findTool(Skill skill, int tier) {
    for (const ToolDef& t : toolCatalog()) {
        if (t.skill == skill && t.tier == tier) return &t;
    }
    return nullptr;
}

// ---------------------------------------------------------------- Nivel

double gatherStaminaCost(int level, const GatheringConfig& cfg) {
    const double span = std::max(1, cfg.staminaFreeLevel - 1);
    return cfg.staminaPerStrike * std::clamp(1.0 - (level - 1) / span, 0.0, 1.0);
}

double gatherSpeed(int level, const ToolDef& tool, const GatheringConfig& cfg) {
    const double t = std::clamp((level - 1) / 98.0, 0.0, 1.0);
    return std::max(0.1, tool.speed * (1.0 + cfg.speedAtMaxLevel * t));
}

// ---------------------------------------------------------------- Herramientas

const char* toolConditionName(ToolCondition c) {
    switch (c) {
        case ToolCondition::Good: return "en buen estado";
        case ToolCondition::Worn: return "gastada";
        case ToolCondition::Fragile: return "puede romperse";
    }
    return "?";
}

ToolBelt ToolBelt::starting() {
    ToolBelt b;
    b.give("pico_bronce");
    b.give("hacha_bronce");
    return b;
}

bool ToolBelt::give(const std::string& id) {
    if (!findTool(id)) return false;
    wear_[id] = 0;
    return true;
}

bool ToolBelt::hasAny(Skill skill) const {
    for (const auto& [id, wear] : wear_) {
        const ToolDef* t = findTool(id);
        if (t && t->skill == skill) return true;
    }
    return false;
}

const ToolDef* ToolBelt::best(Skill skill, int level) const {
    const ToolDef* found = nullptr;
    for (const auto& [id, wear] : wear_) {
        const ToolDef* t = findTool(id);
        if (t && t->skill == skill && level >= t->level && (!found || t->tier > found->tier)) found = t;
    }
    return found;
}

double ToolBelt::wear(const std::string& id) const {
    const auto it = wear_.find(id);
    return it == wear_.end() ? 0 : it->second;
}

ToolCondition ToolBelt::condition(const std::string& id) const {
    const ToolDef* t = findTool(id);
    const double w = wear(id);
    if (!t || w >= t->guaranteedWear) return ToolCondition::Fragile;
    return w >= t->guaranteedWear * 0.5 ? ToolCondition::Worn : ToolCondition::Good;
}

double ToolBelt::breakChance(const std::string& id, double extraWear, const GatheringConfig& cfg) const {
    const ToolDef* t = findTool(id);
    if (!t) return 0;
    const double over = wear(id) + extraWear - t->guaranteedWear;
    return over > 0 ? std::min(cfg.breakMax, over * cfg.breakPerWear) : 0;
}

bool ToolBelt::use(const std::string& id, double amount, Random& rng, const GatheringConfig& cfg) {
    const auto it = wear_.find(id);
    if (it == wear_.end()) return false;
    const double chance = breakChance(id, amount, cfg);
    it->second += amount;
    if (chance > 0 && rng.chance(chance)) {
        wear_.erase(it);
        return true;
    }
    return false;
}

void ToolBelt::restore(const std::map<std::string, double>& items) {
    wear_.clear();
    for (const auto& [id, wear] : items) {
        if (findTool(id)) wear_[id] = std::max(0.0, wear);
    }
}

GatherCheck checkGather(const ResourceDef& r, const ToolBelt& tools, int level) {
    GatherCheck c;
    c.tool = tools.best(r.skill, level);
    if (level < r.level) c.block = GatherBlock::Level;
    else if (!c.tool) c.block = GatherBlock::NoTool;
    else if (c.tool->tier < r.tier) c.block = GatherBlock::ToolTier;
    return c;
}

// ---------------------------------------------------------------- Secuencia de golpes

GatherRun::GatherRun(const ResourceDef& r, const ToolDef& tool, int level, const GatheringConfig& cfg) : cfg_(cfg) {
    cfg_.impactFraction = std::clamp(cfg_.impactFraction, 0.05, 0.95);
    active_ = true;
    startPending_ = true;
    baseInterval_ = interval_ = std::max(0.2, cfg_.strikeSeconds / gatherSpeed(level, tool, cfg_));
    needed_ = std::max(1.0, r.strikes);
}

GatherRun::Step GatherRun::tick(double dt, bool slow) {
    Step step;
    while (active_ && dt >= 0) {
        if (startPending_) {
            // El ritmo se decide al empezar cada golpe: quedarse sin estamina a mitad no lo estira.
            startPending_ = false;
            interval_ = baseInterval_ * (slow ? std::max(1.0, cfg_.exhaustedSlowdown) : 1.0);
            elapsed_ = 0;
            impacted_ = false;
            pressed_ = false;
            ++step.strikesStarted;
        }
        const double next = impacted_ ? interval_ : interval_ * cfg_.impactFraction;
        if (elapsed_ + dt < next) {
            elapsed_ += dt;
            break;
        }
        dt -= next - elapsed_;
        elapsed_ = next;
        if (!impacted_) {
            impacted_ = true;
            ++impacts_;
            ++step.impacts;
            done_ += 1.0;
        } else {
            startPending_ = true;
        }
        if (done_ >= needed_ - 1e-9) {
            active_ = false;
            step.completed = true;
        }
    }
    return step;
}

PreciseResult GatherRun::press() {
    // Un intento por golpe: fallar no penaliza, pero machacar el botón tampoco sirve.
    if (!active_ || pressed_ || startPending_) return PreciseResult::Ignored;
    pressed_ = true;
    const double f = strikeFraction();
    if (f < windowStart() || f > windowEnd()) return PreciseResult::Miss;
    ++precise_;
    done_ += cfg_.preciseProgress;
    return PreciseResult::Hit;
}

double GatherRun::progress() const { return std::clamp(done_ / needed_, 0.0, 1.0); }
double GatherRun::windowStart() const { return std::max(0.0, cfg_.impactFraction - cfg_.preciseBefore / interval_); }
double GatherRun::windowEnd() const { return std::min(1.0, cfg_.impactFraction + cfg_.preciseAfter / interval_); }

int strikeForSurface(double surface, const std::vector<double>& tips) {
    int best = 0;
    double bestError = 1e18;
    for (std::size_t i = 0; i < tips.size(); ++i) {
        const double gap = tips[i] - surface;
        const double error = gap > 0 ? gap * 2 : -gap;
        if (error < bestError) {
            bestError = error;
            best = static_cast<int>(i);
        }
    }
    return best;
}

// ---------------------------------------------------------------- Resultado

GatherOutcome completeGather(const ResourceDef& r, const std::string& toolId, double preciseShare, const Progression& p,
                             ToolBelt& tools, GatherLog& log, Random& rng, const GatheringConfig& cfg, const ExperienceConfig& xp) {
    GatherOutcome out;
    const int over = std::max(0, p.level(r.skill) - r.level);
    out.units = rng.range(r.minUnits, r.maxUnits);
    if (rng.chance(std::min(cfg.extraUnitMax, over * cfg.extraUnitPerLevel))) ++out.units;
    addMaterials(out.materials, r.material, out.units);

    out.awards = xpForGather(p, {r.skill, r.tier, out.units, false, std::clamp(preciseShare, 0.0, 1.0)}, xp);
    const double base = out.awards.empty() ? 0 : out.awards.front().amount;

    if (!r.rareMaterial.empty() && rng.chance(r.rareChance * (1.0 + over * cfg.rarePerLevel))) {
        out.rare = true;
        addMaterials(out.materials, r.rareMaterial, 1);
        if (base * cfg.rareXpShare > 0) out.awards.push_back({r.skill, base * cfg.rareXpShare, XpSource::Execution});
    }

    // Descubrimientos e hitos por cantidad: XP fija, la misma a cualquier nivel.
    for (const MaterialStack& m : out.materials) {
        int& total = log[m.id];
        const int before = total;
        total += m.count;
        if (before == 0) {
            out.discovery = true;
            if (cfg.discoveryXp > 0) out.awards.push_back({r.skill, cfg.discoveryXp, XpSource::Milestone});
        }
        if (cfg.milestoneEvery > 0 && total / cfg.milestoneEvery > before / cfg.milestoneEvery) {
            out.milestone = total / cfg.milestoneEvery * cfg.milestoneEvery;
            if (cfg.milestoneXp > 0) out.awards.push_back({r.skill, cfg.milestoneXp, XpSource::Milestone});
        }
    }

    // La rotura, siempre después de entregar los recursos (1.2.3).
    if (tools.use(toolId, r.wear, rng, cfg)) out.brokenTool = toolId;
    return out;
}

// ---------------------------------------------------------------- Recurso en el mundo

void ResourceNode::fell(double preciseShare) {
    if (state_ != NodeState::Available) return;
    if (!cfg_.tree) {
        deplete();
        return;
    }
    state_ = NodeState::Felled;
    precise_ = preciseShare;
    since_ = 0;
}

void ResourceNode::deplete() {
    if (state_ == NodeState::Depleted) return;
    state_ = NodeState::Depleted;
    since_ = 0;
}

double ResourceNode::respawnLeft() const {
    return state_ == NodeState::Available ? 0 : std::max(0.0, cfg_.respawnSeconds - since_);
}

bool ResourceNode::tick(double dt, double playerDistance, bool visible) {
    if (state_ == NodeState::Available) return false;
    since_ += dt;
    if (since_ < cfg_.respawnSeconds || playerDistance < cfg_.minPlayerDistance || visible) return false;
    reset();
    return true;
}

void ResourceNode::reset() {
    state_ = NodeState::Available;
    since_ = 0;
    precise_ = 0;
}

} // namespace forge
