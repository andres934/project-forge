#include "forge/Abilities.h"

#include "forge/Recovery.h"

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

    // ---- Guanteletes: Estilo del Flujo Roto (20 dic; inspiración Akaza y Suiryu). Golpe a golpe, sin el
    // medidor de flujo todavía: llega en la siguiente entrega y modulará ondas, remates y pasivas. ----
    {
        AbilityDef d = def("embestida", "Embestida", "Avance explosivo con los brazos pegados a los costados que acaba en un directo", G, K::Core, B::DashStrike, 1, 6);
        d.action = act("embestida", "Embestida", 1.3, 30, 1.0, 0.5, 0.10, 0.34, 175, 65, 0.07, 0.45);
        d.dashRange = 800;
        c.push_back(d);
    }
    {
        AbilityDef d = def("puno_plantado", "Puno plantado", "Mantener clic izquierdo; al soltar, pisóton y directo con todo el cuerpo", G, K::Core, B::Held, 1, 0);
        c.push_back(d);
    }
    {
        AbilityDef d = def("golpe_al_aire", "Golpe al aire", "Directos al aire que lanzan hasta 3 ondas de choque", G, K::Core, B::Projectile, 10, 8);
        d.action = act("golpe_al_aire", "Golpe al aire", 0.7, 14, 0.9, 0.4, 0.10, 0.17, 0, 0, 0.04, 0.2);
        d.projectile.speed = 1800;
        d.projectile.range = 600;
        d.projectile.radius = 55;
        d.projectile.pierce = false;
        d.projectile.volleys = 3;           // Provisional: con el flujo, 1 + nivel de flujo
        d.projectile.volleyInterval = 0.115;
        c.push_back(d);
    }
    {
        AbilityDef d = def("rueda_de_torsion", "Rueda de torsion", "Patada giratoria de talon con una vuelta completa: golpea alrededor", G, K::Core, B::Strike, 20, 10);
        d.action = act("rueda_de_torsion", "Rueda de torsion", 1.6, 40, 0.8, 0.8, 0.20, 0.40, 230, 0, 0.07, 0.5);
        d.action.arcDegrees = 360;
        c.push_back(d);
    }
    {
        AbilityDef d = def("lectura", "Lectura", "Postura breve: si te atacan, te apartas solo y devuelves un golpe leido", G, K::Active, B::Stance, 5, 12);
        d.stance.duration = 0.8;
        d.stance.autoCounter = true;
        // Golpe leído: +50 % de impacto sobre un directo fuerte (crítico por ejecución como contraataque).
        d.counterStrike = act("golpe_leido", "Golpe leido", 1.4, 52, 1.5, 0.4, 0.10, 0.30, 190, 70, 0.08, 0.55);
        c.push_back(d);
    }
    {
        AbilityDef d = def("rafaga", "Rafaga", "Mantener: postura fija con punos que se aceleran; remate si llegas al final", G, K::Active, B::Channel, 15, 14);
        // Cada puño de la ráfaga: poco daño y poco impacto; el remate es el que rompe.
        d.action = act("rafaga", "Rafaga", 0.35, 4, 1.0, 0.3, 0.0, 0.0, 180, 70, 0.015, 0.12);
        d.channel.finisher = act("rafaga_remate", "Remate de rafaga", 2.2, 60, 0.8, 1.0, 0.10, 0.32, 145, 80, 0.10, 0.8);
        // Los puños de la ráfaga alcanzan más que el brazo estirado: el remate se lanza a por el enemigo que tiene
        // delante y golpea en un arco, para que no falle a quien la ráfaga sí estaba tocando (también a los bajos).
        d.channel.finisher.gapClose = 300;
        d.channel.finisher.arcDegrees = 80;
        c.push_back(d);
    }
    {
        AbilityDef d = def("hacha_invertida", "Hacha invertida", "Patada que sube, lanza al aire y sigue por encima de la cabeza hasta golpear detras", G, K::Active, B::Strike, 25, 10);
        d.action = act("hacha_invertida", "Hacha invertida", 1.2, 30, 0.8, 0.7, 0.20, 0.34, 180, 0, 0.06, 0.4);
        d.action.launch = 750;
        d.action.arcDegrees = 360;  // Provisional: delante y detrás a la vez (el golpe trasero aún no va aparte)
        c.push_back(d);
    }
    {
        AbilityDef d = def("doble_palma", "Doble palma", "Paso al frente y empujon con las dos palmas: empuja, aturde y rompe la guardia", G, K::Active, B::Strike, 35, 12);
        d.action = act("doble_palma", "Doble palma", 1.4, 70, 0.6, 1.3, 0.23, 0.31, 185, 80, 0.09, 0.6);
        d.action.knockback = 900;
        c.push_back(d);
    }
    c.push_back(passive("ritmo", "Ritmo", "Combos sin interrupcion suben la velocidad de ataque", G, 10, PassiveEffect::ComboSpeed, 0.05));
    c.push_back(passive("puno_de_hierro", "Puno de hierro", "Mas impacto tras esquiva perfecta", G, 20, PassiveEffect::DodgeCounterImpact, 0.25));
    c.push_back(passive("cuerpo_endurecido", "Cuerpo endurecido", "Bloqueo con los antebrazos en X: mas estabilidad", G, 30, PassiveEffect::BlockStability, 0.05));
    c.push_back(passive("respiracion", "Respiracion", "El impetu se llena mas rapido", G, 40, PassiveEffect::MomentumGain, 0.15));
    {
        AbilityDef d = passive("remate_marcial", "Remate marcial", "Mas dano en remates; el Puno plantado sobre un enemigo roto encadena un puno al suelo", G, 50, PassiveEffect::FinisherDamage, 0.15);
        // Puño al suelo que encadena el Puño plantado cuando remata: onda alrededor.
        d.action = act("remate_marcial_suelo", "Remate marcial", 1.2, 40, 0.6, 1.2, 0.27, 0.44, 170, 0, 0.09, 0.8);
        d.action.arcDegrees = 360;
        d.action.launch = 300;
        c.push_back(d);
    }
    {
        AbilityDef d = def("mil_direcciones", "Mil direcciones", "Golpes hacia todos los lados y un estallido de ondas finas alrededor", G, K::Ultimate, B::Strike, 30, 1);
        d.action = act("mil_direcciones", "Mil direcciones", 1.1, 25, 1.0, 1.0, 0.39, 0.54, 220, 0, 0.05, 0.5);
        d.action.hits = 5;
        d.action.hitInterval = 0.143;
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

std::string itemSlotId(const std::string& itemId) { return kItemSlotPrefix + itemId; }

std::string itemOfSlotId(const std::string& slotId) {
    const std::string prefix = kItemSlotPrefix;
    return slotId.compare(0, prefix.size(), prefix) == 0 ? slotId.substr(prefix.size()) : std::string();
}

int AbilityBook::slotCount() const { return std::clamp(config_.slots, 0, kMaxSlots); }

bool AbilityBook::equip(WeaponFamily family, int slotIndex, const AbilityDef& def, int affinityLevel) {
    if (slotIndex < 0 || slotIndex >= slotCount()) return false;
    if (def.family != family || !isSlottable(def) || !unlocked(def, affinityLevel)) return false;
    auto& row = slots_[familyIndex(family)];
    for (std::string& s : row) {
        if (s == def.id) s.clear();
    }
    unequip(family, slotIndex);  // Un objeto se quita de las dos filas
    row[static_cast<std::size_t>(slotIndex)] = def.id;
    return true;
}

void AbilityBook::unequip(WeaponFamily family, int slotIndex) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    const std::size_t i = static_cast<std::size_t>(slotIndex);
    if (!slotItem(slotIndex).empty()) {
        for (auto& row : slots_) row[i].clear();
        return;
    }
    slots_[familyIndex(family)][i].clear();
}

bool AbilityBook::swapSlots(WeaponFamily family, int a, int b) {
    if (a < 0 || b < 0 || a >= slotCount() || b >= slotCount()) return false;
    const std::size_t from = static_cast<std::size_t>(a), to = static_cast<std::size_t>(b);
    // Si interviene un objeto, las dos armas cambian a la vez para que siga en el mismo sitio con ambas.
    const bool both = !slotItem(a).empty() || !slotItem(b).empty();
    for (std::size_t f = 0; f < slots_.size(); ++f) {
        if (both || f == static_cast<std::size_t>(familyIndex(family))) std::swap(slots_[f][from], slots_[f][to]);
    }
    return true;
}

bool AbilityBook::equipItem(int slotIndex, const std::string& itemId) {
    if (slotIndex < 0 || slotIndex >= slotCount() || !isRecovery(itemId)) return false;
    for (int i = 0; i < slotCount(); ++i) {
        if (slotItem(i) == itemId) return swapSlots(WeaponFamily::Gauntlets, i, slotIndex);
    }
    const std::size_t target = static_cast<std::size_t>(slotIndex);
    const bool replacesItem = !slotItem(slotIndex).empty();
    for (auto& row : slots_) {
        const std::string previous = replacesItem ? std::string() : row[target];
        row[target] = itemSlotId(itemId);
        if (previous.empty()) continue;
        const auto end = row.begin() + slotCount();
        const auto free = std::find(row.begin(), end, std::string());
        if (free != end) *free = previous;
    }
    return true;
}

std::string AbilityBook::slotItem(int slotIndex) const {
    return slotIndex >= 0 && slotIndex < kMaxSlots ? itemOfSlotId(slots_[0][static_cast<std::size_t>(slotIndex)]) : std::string();
}

void AbilityBook::clearAbilities(WeaponFamily family) {
    for (std::string& s : slots_[familyIndex(family)]) {
        if (itemOfSlotId(s).empty()) s.clear();
    }
}

int AbilityBook::freeSlot(WeaponFamily family) const {
    const auto& row = slots_[familyIndex(family)];
    for (int i = 0; i < slotCount(); ++i) {
        if (row[static_cast<std::size_t>(i)].empty()) return i;
    }
    return -1;
}

const AbilityDef* AbilityBook::slot(WeaponFamily family, int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= slotCount()) return nullptr;
    const std::string& id = slots_[familyIndex(family)][static_cast<std::size_t>(slotIndex)];
    return id.empty() ? nullptr : findAbility(id);
}

const std::string& AbilityBook::slotId(WeaponFamily family, int slotIndex) const {
    static const std::string kEmpty;
    if (slotIndex < 0 || slotIndex >= 8) return kEmpty;
    return slots_[familyIndex(family)][static_cast<std::size_t>(slotIndex)];
}

std::vector<std::string> AbilityBook::restore(const std::map<std::string, int>& bought,
                                              const std::array<std::array<std::string, 8>, 2>& slots) {
    std::vector<std::string> dropped;
    bought_.clear();
    for (const auto& [id, ranks] : bought) {
        if (ranks <= 0) continue;
        if (findAbility(id)) bought_[id] = ranks;
        else dropped.push_back(id);
    }
    for (auto& row : slots_) row.fill(std::string());
    // Primero los objetos, que van en las dos filas (y una sola vez cada uno).
    for (std::size_t i = 0; i < slots_[0].size(); ++i) {
        const std::string item = itemOfSlotId(!itemOfSlotId(slots[0][i]).empty() ? slots[0][i] : slots[1][i]);
        if (item.empty()) continue;
        bool repeated = false;
        for (std::size_t j = 0; j < i; ++j) repeated = repeated || slotItem(static_cast<int>(j)) == item;
        if (!isRecovery(item)) dropped.push_back(itemSlotId(item));
        else if (!repeated) slots_[0][i] = slots_[1][i] = itemSlotId(item);
    }
    for (std::size_t f = 0; f < slots_.size(); ++f) {
        for (std::size_t i = 0; i < slots_[f].size(); ++i) {
            const std::string& id = slots[f][i];
            if (!itemOfSlotId(id).empty() || !slots_[f][i].empty()) continue;
            const AbilityDef* d = id.empty() ? nullptr : findAbility(id);
            if (!id.empty() && (!d || familyIndex(d->family) != f || !isSlottable(*d))) {
                dropped.push_back(id);
                slots_[f][i].clear();
                continue;
            }
            slots_[f][i] = id;
        }
    }
    return dropped;
}

int AbilityBook::autoEquip(WeaponFamily family, int affinityLevel, int fromLevel) {
    int added = 0;
    auto& row = slots_[familyIndex(family)];
    for (const AbilityDef* d : abilitiesOf(family)) {
        if (!isSlottable(*d) || !unlocked(*d, affinityLevel) || d->unlockLevel <= fromLevel) continue;
        bool already = false;
        for (const std::string& s : row) already = already || s == d->id;
        if (already) continue;
        for (int i = 0; i < std::min(slotCount(), config_.autoSlots); ++i) {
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

// ---------------------------------------------------------------- Habilidades de mantener

ChannelRun::ChannelRun(ChannelSpec spec, int rank)
    : spec_(spec),
      duration_(spec.maxDuration + spec.durationPerRank * std::max(0, rank - 1)),
      nextHit_(spec.firstInterval),
      interval_(spec.firstInterval) {}

int ChannelRun::tick(double dt) {
    if (!active_) return 0;
    elapsed_ = std::min(duration_, elapsed_ + std::max(0.0, dt));
    int due = 0;
    // El último golpe tiene que caer antes del final: el remate ocupa el instante final.
    while (nextHit_ <= elapsed_ && nextHit_ < duration_) {
        ++due;
        ++hits_;
        interval_ = std::max(spec_.minInterval, interval_ * spec_.acceleration);
        nextHit_ += interval_;
    }
    return due;
}

std::vector<double> channelHitTimes(const ChannelSpec& spec, int rank) {
    // La misma cuenta que ChannelRun::tick, sin pasos de tiempo.
    std::vector<double> out;
    const double duration = spec.maxDuration + spec.durationPerRank * std::max(0, rank - 1);
    double next = spec.firstInterval;
    double interval = spec.firstInterval;
    while (next < duration && out.size() < 1000) {
        out.push_back(next);
        interval = std::max(spec.minInterval, interval * spec.acceleration);
        next += interval;
    }
    return out;
}

double channelStaminaTotal(const ChannelSpec& spec, int rank) {
    ChannelRun run(spec, rank);
    const double d = run.duration();
    return spec.staminaPerSecond * d + 0.5 * spec.staminaGrowth * d * d;
}

} // namespace forge
