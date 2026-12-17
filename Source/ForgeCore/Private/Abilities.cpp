#include "forge/Abilities.h"

#include <algorithm>

namespace forge {

const char* abilityKindName(AbilityKind k) {
    switch (k) {
        case AbilityKind::Core: return "Nucleo";
        case AbilityKind::Active: return "Activa";
        case AbilityKind::Passive: return "Pasiva";
        case AbilityKind::Ultimate: return "Definitiva";
    }
    return "?";
}

namespace {

AttackAction act(const char* id, const char* name, double damage, double impact, double technical, double power,
                 double windup, double recovery, double reach, double radius, double hitstop, double shake) {
    AttackAction a;
    a.id = id;
    a.name = name;
    a.damageMultiplier = damage;
    a.impact = impact;
    a.technicalCoef = technical;
    a.powerCoef = power;
    a.windup = windup;
    a.recovery = recovery;
    a.reach = reach;
    a.radius = radius;
    a.hitstop = hitstop;
    a.cameraShake = shake;
    return a;
}

AbilityDef def(const char* id, const char* name, const char* description, WeaponFamily family, AbilityKind kind,
               AbilityBehavior behavior, int level, double cooldown) {
    AbilityDef d;
    d.id = id;
    d.name = name;
    d.description = description;
    d.family = family;
    d.kind = kind;
    d.behavior = behavior;
    d.unlockLevel = level;
    d.cooldown = cooldown;
    d.maxRank = kind == AbilityKind::Passive ? 3 : 10;
    return d;
}

AbilityDef passive(const char* id, const char* name, const char* description, WeaponFamily family, int level,
                   PassiveEffect effect, double perRank) {
    AbilityDef d = def(id, name, description, family, AbilityKind::Passive, AbilityBehavior::Passive, level, 0);
    d.passive = effect;
    d.passivePerRank = perRank;
    return d;
}

std::vector<AbilityDef> buildCatalog() {
    using K = AbilityKind;
    using B = AbilityBehavior;
    const WeaponFamily G = WeaponFamily::Gauntlets;
    const WeaponFamily S = WeaponFamily::Sword;
    std::vector<AbilityDef> c;

    // ---- Guanteletes (artes marciales; combos móviles) ----
    {
        AbilityDef d = def("avance_relampago", "Avance relampago", "Acercamiento rapido que termina en golpe", G, K::Core, B::DashStrike, 1, 6);
        d.action = act("avance_relampago", "Avance relampago", 1.3, 28, 1.0, 0.5, 0.10, 0.30, 170, 65, 0.06, 0.4);
        d.dashRange = 800;
        c.push_back(d);
    }
    {
        AbilityDef d = def("punetazo_cargado", "Punetazo cargado", "Mantener clic izquierdo para cargar; gran impacto", G, K::Core, B::Held, 1, 0);
        c.push_back(d);
    }
    {
        AbilityDef d = def("onda_de_ki", "Onda de ki", "Proyeccion de energia a distancia", G, K::Core, B::Projectile, 10, 8);
        d.action = act("onda_de_ki", "Onda de ki", 1.1, 18, 0.8, 0.5, 0.18, 0.30, 0, 0, 0.04, 0.25);
        d.projectile.speed = 2400;
        d.projectile.range = 1800;
        d.projectile.radius = 60;
        d.projectile.pierce = false;
        c.push_back(d);
    }
    {
        AbilityDef d = def("patada_giratoria", "Patada giratoria", "Golpe en area alrededor", G, K::Core, B::Strike, 20, 10);
        d.action = act("patada_giratoria_hab", "Patada giratoria", 1.6, 40, 0.8, 0.8, 0.20, 0.40, 260, 0, 0.07, 0.5);
        d.action.arcDegrees = 360;
        c.push_back(d);
    }
    {
        AbilityDef d = def("postura_de_flujo", "Postura de flujo", "Postura breve; si te golpean, contraataca", G, K::Active, B::Stance, 5, 12);
        d.stance.duration = 1.0;
        d.stance.autoCounter = true;
        d.counterStrike = act("contragolpe_flujo", "Contragolpe de flujo", 1.4, 35, 1.5, 0.4, 0.06, 0.30, 190, 70, 0.07, 0.5);
        c.push_back(d);
    }
    {
        AbilityDef d = def("lluvia_de_punos", "Lluvia de punos", "Rafaga de golpes rapidos", G, K::Active, B::Strike, 15, 14);
        d.action = act("lluvia_de_punos", "Lluvia de punos", 0.45, 6, 1.0, 0.3, 0.12, 0.35, 180, 70, 0.02, 0.15);
        d.action.hits = 8;
        d.action.hitInterval = 0.08;
        c.push_back(d);
    }
    {
        AbilityDef d = def("patada_ascendente", "Patada ascendente", "Lanza al enemigo al aire para seguir el combo", G, K::Active, B::Strike, 25, 10);
        d.action = act("patada_ascendente", "Patada ascendente", 1.2, 30, 0.8, 0.7, 0.16, 0.30, 180, 70, 0.06, 0.4);
        d.action.launch = 750;
        c.push_back(d);
    }
    {
        AbilityDef d = def("golpe_de_palma", "Golpe de palma", "Empuja y aturde", G, K::Active, B::Strike, 35, 12);
        d.action = act("golpe_de_palma", "Golpe de palma", 1.4, 70, 0.6, 1.3, 0.22, 0.35, 180, 75, 0.09, 0.6);
        d.action.knockback = 900;
        c.push_back(d);
    }
    c.push_back(passive("ritmo", "Ritmo", "Combos sin interrupcion suben la velocidad de ataque", G, 10, PassiveEffect::ComboSpeed, 0.05));
    c.push_back(passive("puno_de_hierro", "Puno de hierro", "Mas impacto tras esquiva perfecta", G, 20, PassiveEffect::DodgeCounterImpact, 0.25));
    c.push_back(passive("antebrazos_firmes", "Antebrazos firmes", "Mas estabilidad al bloquear", G, 30, PassiveEffect::BlockStability, 0.05));
    c.push_back(passive("respiracion", "Respiracion", "El impetu se llena mas rapido", G, 40, PassiveEffect::MomentumGain, 0.15));
    c.push_back(passive("remate_marcial", "Remate marcial", "Mas dano en remates tras ruptura", G, 50, PassiveEffect::FinisherDamage, 0.15));
    {
        AbilityDef d = def("tormenta_de_mil_golpes", "Tormenta de mil golpes", "Secuencia espectacular de golpes con impacto muy alto", G, K::Ultimate, B::Strike, 30, 1);
        d.action = act("tormenta_de_mil_golpes", "Tormenta de mil golpes", 0.5, 12, 1.0, 1.0, 0.25, 0.60, 280, 0, 0.03, 0.3);
        d.action.hits = 16;
        d.action.hitInterval = 0.07;
        d.action.arcDegrees = 360;
        c.push_back(d);
    }

    // ---- Espada convencional (fuerza; versátil, corte y estocada) ----
    {
        AbilityDef d = def("estocada", "Estocada", "Avance con estocada", S, K::Core, B::DashStrike, 1, 6);
        d.action = act("estocada", "Estocada", 1.4, 24, 1.1, 0.4, 0.10, 0.32, 330, 50, 0.06, 0.4);
        d.action.thrust = true;
        d.dashRange = 700;
        c.push_back(d);
    }
    {
        AbilityDef d = def("tajo_amplio", "Tajo amplio", "Corte en arco frontal", S, K::Core, B::Strike, 1, 7);
        d.action = act("tajo_amplio", "Tajo amplio", 1.2, 22, 0.9, 0.6, 0.18, 0.34, 340, 0, 0.05, 0.35);
        d.action.arcDegrees = 140;
        c.push_back(d);
    }
    {
        AbilityDef d = def("onda_de_filo", "Onda de filo", "Onda direccional a distancia", S, K::Core, B::Projectile, 10, 9);
        d.action = act("onda_de_filo", "Onda de filo", 1.0, 16, 0.8, 0.5, 0.20, 0.30, 0, 0, 0.04, 0.25);
        d.projectile.speed = 2000;
        d.projectile.range = 1600;
        d.projectile.radius = 80;
        d.projectile.pierce = true;
        c.push_back(d);
    }
    {
        AbilityDef d = def("golpe_de_pomo", "Golpe de pomo", "Golpe corto contundente", S, K::Core, B::Strike, 20, 10);
        d.action = act("golpe_de_pomo", "Golpe de pomo", 0.8, 75, 0.6, 1.3, 0.10, 0.30, 150, 60, 0.09, 0.55);
        c.push_back(d);
    }
    {
        AbilityDef d = def("hoja_vigilante", "Hoja vigilante", "Postura de parry ampliada durante un instante", S, K::Active, B::Stance, 5, 12);
        d.stance.duration = 1.2;
        d.stance.autoCounter = false;
        c.push_back(d);
    }
    {
        AbilityDef d = def("remolino", "Remolino", "Giro con varios cortes", S, K::Active, B::Strike, 15, 12);
        d.action = act("remolino", "Remolino", 0.8, 18, 0.9, 0.6, 0.16, 0.36, 330, 0, 0.04, 0.3);
        d.action.hits = 3;
        d.action.hitInterval = 0.18;
        d.action.arcDegrees = 360;
        c.push_back(d);
    }
    {
        AbilityDef d = def("tajo_ascendente", "Tajo ascendente", "Lanza al enemigo al aire", S, K::Active, B::Strike, 25, 10);
        d.action = act("tajo_ascendente", "Tajo ascendente", 1.3, 30, 0.8, 0.7, 0.16, 0.30, 300, 70, 0.06, 0.4);
        d.action.launch = 750;
        c.push_back(d);
    }
    {
        AbilityDef d = def("corte_en_cruz", "Corte en cruz", "Dos cortes potentes en un punto", S, K::Active, B::Strike, 35, 12);
        d.action = act("corte_en_cruz", "Corte en cruz", 1.5, 30, 0.8, 1.0, 0.20, 0.40, 310, 70, 0.08, 0.5);
        d.action.hits = 2;
        d.action.hitInterval = 0.2;
        c.push_back(d);
    }
    c.push_back(passive("versatilidad", "Versatilidad", "Alternar corte y estocada sube el dano", S, 10, PassiveEffect::AlternateDamage, 0.06));
    c.push_back(passive("hoja_firme", "Hoja firme", "Mas estabilidad y ventana de parry", S, 20, PassiveEffect::StabilityAndParry, 0.04));
    c.push_back(passive("filo_preciso", "Filo preciso", "Mas dano critico tras parry", S, 30, PassiveEffect::ParryCounterDamage, 0.10));
    c.push_back(passive("mano_libre", "Mano libre", "Bonus al usar mano y media con la mano libre", S, 40, PassiveEffect::HandAndHalfDamage, 0.05));
    c.push_back(passive("golpe_decisivo", "Golpe decisivo", "Mas dano en remates tras ruptura", S, 50, PassiveEffect::FinisherDamage, 0.15));
    {
        AbilityDef d = def("juicio_del_filo", "Juicio del filo", "Serie de ondas de filo en abanico", S, K::Ultimate, B::Projectile, 30, 1);
        d.action = act("juicio_del_filo", "Juicio del filo", 1.0, 25, 0.9, 0.9, 0.25, 0.50, 0, 0, 0.04, 0.4);
        d.projectile.count = 7;
        d.projectile.spreadDegrees = 90;
        d.projectile.volleys = 3;
        d.projectile.volleyInterval = 0.3;
        d.projectile.speed = 2200;
        d.projectile.range = 1800;
        d.projectile.radius = 90;
        d.projectile.pierce = true;
        c.push_back(d);
    }
    return c;
}

constexpr std::size_t familyIndex(WeaponFamily f) { return f == WeaponFamily::Sword ? 1 : 0; }

} // namespace

const std::vector<AbilityDef>& abilityCatalog() {
    static const std::vector<AbilityDef> catalog = buildCatalog();
    return catalog;
}

const AbilityDef* findAbility(const std::string& id) {
    for (const AbilityDef& d : abilityCatalog()) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

std::vector<const AbilityDef*> abilitiesOf(WeaponFamily family) {
    std::vector<const AbilityDef*> out;
    for (const AbilityDef& d : abilityCatalog()) {
        if (d.family == family) out.push_back(&d);
    }
    return out;
}

const AbilityDef* ultimateOf(WeaponFamily family) {
    for (const AbilityDef& d : abilityCatalog()) {
        if (d.family == family && d.kind == AbilityKind::Ultimate) return &d;
    }
    return nullptr;
}

bool isSlottable(const AbilityDef& d) {
    return (d.kind == AbilityKind::Core || d.kind == AbilityKind::Active) && d.behavior != AbilityBehavior::Held &&
           d.behavior != AbilityBehavior::Passive;
}

AttackAction rankedAction(const AttackAction& action, int rank, const AbilityConfig& cfg) {
    AttackAction a = action;
    const int extra = std::max(0, rank - 1);
    a.damageMultiplier *= 1.0 + cfg.damagePerRank * extra;
    a.impact *= 1.0 + cfg.impactPerRank * extra;
    return a;
}

double rankedCooldown(const AbilityDef& def, int rank, const AbilityConfig& cfg) {
    const int extra = std::max(0, rank - 1);
    return def.cooldown * (1.0 - std::min(0.3, cfg.cooldownPerRank * extra));
}

// ---------------------------------------------------------------- AbilityBook

AbilityBook::AbilityBook(AbilityConfig config) : config_(config) {}

int AbilityBook::rank(const AbilityDef& def, int affinityLevel) const {
    if (!unlocked(def, affinityLevel)) return 0;
    const auto it = bought_.find(def.id);
    return std::min(def.maxRank, 1 + (it == bought_.end() ? 0 : it->second));
}

int AbilityBook::pointsSpent(WeaponFamily family) const {
    int spent = 0;
    for (const auto& [id, ranks] : bought_) {
        const AbilityDef* d = findAbility(id);
        if (d && d->family == family) spent += ranks;
    }
    return spent;
}

int AbilityBook::pointsAvailable(WeaponFamily family, int affinityLevel) const {
    return std::max(0, pointsTotal(affinityLevel) - pointsSpent(family));
}

bool AbilityBook::raiseRank(const AbilityDef& def, int affinityLevel) {
    if (!unlocked(def, affinityLevel) || rank(def, affinityLevel) >= def.maxRank) return false;
    if (pointsAvailable(def.family, affinityLevel) <= 0) return false;
    ++bought_[def.id];
    return true;
}

void AbilityBook::resetPoints(WeaponFamily family) {
    for (auto it = bought_.begin(); it != bought_.end();) {
        const AbilityDef* d = findAbility(it->first);
        if (d && d->family == family) {
            it = bought_.erase(it);
        } else {
            ++it;
        }
    }
}

bool AbilityBook::equip(WeaponFamily family, int slotIndex, const AbilityDef& def, int affinityLevel) {
    if (slotIndex < 0 || slotIndex >= config_.slots || slotIndex >= 8) return false;
    if (def.family != family || !isSlottable(def) || !unlocked(def, affinityLevel)) return false;
    auto& row = slots_[familyIndex(family)];
    for (std::string& s : row) {
        if (s == def.id) s.clear();
    }
    row[static_cast<std::size_t>(slotIndex)] = def.id;
    return true;
}

void AbilityBook::unequip(WeaponFamily family, int slotIndex) {
    if (slotIndex < 0 || slotIndex >= 8) return;
    slots_[familyIndex(family)][static_cast<std::size_t>(slotIndex)].clear();
}

const AbilityDef* AbilityBook::slot(WeaponFamily family, int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= config_.slots || slotIndex >= 8) return nullptr;
    const std::string& id = slots_[familyIndex(family)][static_cast<std::size_t>(slotIndex)];
    return id.empty() ? nullptr : findAbility(id);
}

int AbilityBook::autoEquip(WeaponFamily family, int affinityLevel) {
    int added = 0;
    auto& row = slots_[familyIndex(family)];
    for (const AbilityDef* d : abilitiesOf(family)) {
        if (!isSlottable(*d) || !unlocked(*d, affinityLevel)) continue;
        bool already = false;
        for (const std::string& s : row) already = already || s == d->id;
        if (already) continue;
        for (int i = 0; i < config_.slots && i < 8; ++i) {
            if (row[static_cast<std::size_t>(i)].empty()) {
                row[static_cast<std::size_t>(i)] = d->id;
                ++added;
                break;
            }
        }
    }
    return added;
}

PassiveModifiers AbilityBook::passives(WeaponFamily family, int affinityLevel) const {
    PassiveModifiers m;
    for (const AbilityDef* d : abilitiesOf(family)) {
        if (d->kind != AbilityKind::Passive) continue;
        const int r = rank(*d, affinityLevel);
        if (r <= 0) continue;
        const double v = d->passivePerRank * r;
        switch (d->passive) {
            case PassiveEffect::ComboSpeed: m.comboSpeed += v; break;
            case PassiveEffect::DodgeCounterImpact: m.dodgeCounterImpact += v; break;
            case PassiveEffect::BlockStability: m.blockStability += v; break;
            case PassiveEffect::MomentumGain: m.momentumGain += v; break;
            case PassiveEffect::FinisherDamage: m.finisherBonus += v; break;
            case PassiveEffect::AlternateDamage: m.alternateDamage += v; break;
            case PassiveEffect::StabilityAndParry:
                m.blockStability += v;
                m.parryWindow += v * 0.25;  // 0,01 s por rango
                break;
            case PassiveEffect::ParryCounterDamage: m.parryCounterDamage += v; break;
            case PassiveEffect::HandAndHalfDamage: m.handAndHalfDamage += v; break;
            case PassiveEffect::None: break;
        }
    }
    return m;
}

// ---------------------------------------------------------------- Cooldowns y ímpetu

void Cooldowns::start(const std::string& id, double seconds) {
    if (seconds > 0) left_[id] = seconds;
}

void Cooldowns::tick(double dt) {
    for (auto it = left_.begin(); it != left_.end();) {
        it->second -= dt;
        if (it->second <= 0) {
            it = left_.erase(it);
        } else {
            ++it;
        }
    }
}

double Cooldowns::remaining(const std::string& id) const {
    const auto it = left_.find(id);
    return it == left_.end() ? 0.0 : it->second;
}

void Momentum::add(double amount) { value_ = std::clamp(value_ + std::max(0.0, amount), 0.0, config_.momentumMax); }

void Momentum::tick(double dt, double sinceCombat) {
    if (sinceCombat >= config_.momentumDecayDelay) value_ = std::max(0.0, value_ - config_.momentumDecayPerSecond * dt);
}

bool Momentum::consume() {
    if (!full()) return false;
    value_ = 0;
    return true;
}

void Momentum::set(double v) { value_ = std::clamp(v, 0.0, config_.momentumMax); }

} // namespace forge
