#include "forge/Save.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace forge {

namespace {

constexpr const char* kHeader = "forge-partida";
constexpr const char* kChecksumKey = "suma";
constexpr const char* kFamilyKeys[2] = {"guanteletes", "espada"};
constexpr const char* kSourceKeys[3] = {"base", "ejecucion", "hito"};

// Números con std::to_chars / from_chars: no dependen del idioma del sistema (coma o punto decimal).
std::string num(double v) {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof(buf), v);
    return std::string(buf, r.ptr);
}

std::string num(std::int64_t v) {
    char buf[32];
    const auto r = std::to_chars(buf, buf + sizeof(buf), v);
    return std::string(buf, r.ptr);
}

bool parseDouble(const std::string& s, double& out) {
    const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
    return r.ec == std::errc() && r.ptr == s.data() + s.size();
}

bool parseInt(const std::string& s, std::int64_t& out) {
    const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
    return r.ec == std::errc() && r.ptr == s.data() + s.size();
}

// Las claves y valores son ids sencillos; por si acaso, se quitan saltos de línea y el «=» de las claves.
std::string clean(std::string s, bool isKey) {
    for (char& c : s) {
        if (c == '\n' || c == '\r' || (isKey && c == '=')) c = '_';
    }
    return s;
}

class Writer {
public:
    void put(const std::string& key, const std::string& value) {
        body_ += clean(key, true);
        body_ += '=';
        body_ += clean(value, false);
        body_ += '\n';
    }
    void put(const std::string& key, double v) { put(key, num(v)); }
    void putInt(const std::string& key, std::int64_t v) { put(key, num(v)); }
    void putBool(const std::string& key, bool v) { put(key, std::string(v ? "1" : "0")); }
    void putMaterials(const std::string& prefix, const MaterialList& list) {
        for (const MaterialStack& m : list) {
            if (m.count > 0) putInt(prefix + m.id, m.count);
        }
    }
    void putPoint(const std::string& prefix, const WorldPoint& p) {
        put(prefix + "x", p.x);
        put(prefix + "y", p.y);
        put(prefix + "z", p.z);
    }
    std::string finish() const {
        char hex[32];
        std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(saveChecksum(body_)));
        return body_ + kChecksumKey + "=" + hex + "\n";
    }

private:
    std::string body_;
};

const char* profileKey(BalanceProfile p) {
    switch (p) {
        case BalanceProfile::Development: return "x5";
        case BalanceProfile::Testing: return "x2";
        case BalanceProfile::Normal: return "x1";
        case BalanceProfile::Extended: return "x075";
    }
    return "x1";
}

bool startsWith(const std::string& s, const char* prefix, std::string& rest) {
    const std::size_t n = std::strlen(prefix);
    if (s.compare(0, n, prefix) != 0) return false;
    rest = s.substr(n);
    return true;
}

// Un objeto por línea: «equipo.<uid>=id|calidad|rareza|revelado|hecho|combate|propiedad:valor,…|en el almacén».
// Hasta la versión 2 no había almacén y el último campo no existe.
std::string gearText(const GearItem& g) {
    std::string out = g.def + "|" + num(g.quality) + "|" + num(static_cast<std::int64_t>(g.rarity)) + "|" + (g.revealed ? "1" : "0") + "|" +
                      (g.crafted ? "1" : "0") + "|" + num(g.combatSeconds) + "|";
    for (std::size_t i = 0; i < g.properties.size(); ++i) {
        if (i > 0) out += ',';
        out += std::string(propertyDef(g.properties[i].type).key) + ":" + num(g.properties[i].value);
    }
    return out + "|" + (g.stored ? "1" : "0");
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::size_t pos = 0;
    while (true) {
        const std::size_t end = s.find(sep, pos);
        out.push_back(s.substr(pos, end == std::string::npos ? std::string::npos : end - pos));
        if (end == std::string::npos) return out;
        pos = end + 1;
    }
}

// false si el objeto no existe en esta versión o la línea no se entiende: se conserva aparte, sin borrarla.
bool parseGear(const std::string& text, GearItem& g) {
    const std::vector<std::string> f = split(text, '|');
    std::int64_t rarity = 0;
    if ((f.size() != 7 && f.size() != 8) || !findGear(f[0]) || !parseDouble(f[1], g.quality) || !parseInt(f[2], rarity) || rarity < 0 || rarity > 5 ||
        !parseDouble(f[5], g.combatSeconds)) {
        return false;
    }
    g.def = f[0];
    g.quality = std::clamp(g.quality, 0.0, 1.0);
    g.rarity = static_cast<Rarity>(rarity);
    g.revealed = f[3] == "1";
    g.crafted = f[4] == "1";
    g.stored = f.size() == 8 && f[7] == "1";
    if (f[6].empty()) return true;
    for (const std::string& part : split(f[6], ',')) {
        const std::size_t colon = part.find(':');
        if (colon == std::string::npos) return false;
        GearProperty p;
        if (!parseDouble(part.substr(colon + 1), p.value)) return false;
        bool found = false;
        for (const PropertyDef& d : propertyCatalog()) {
            if (part.compare(0, colon, d.key) == 0) {
                p.type = d.type;
                found = true;
            }
        }
        if (!found) return false;
        g.properties.push_back(p);
    }
    return true;
}

// «<número>.arma», «<número>.puesto.<ranura>» o «<número>.ranura.<arma>.<posición>».
bool parsePreset(const std::string& key, const std::string& value, PresetList& presets) {
    const std::vector<std::string> f = split(key, '.');
    std::int64_t i = -1;
    if (f.size() < 2 || !parseInt(f[0], i) || i < 0 || i >= static_cast<std::int64_t>(kPresetCount)) return false;
    Preset& p = presets[static_cast<std::size_t>(i)];
    if (f[1] == "arma" && f.size() == 2) {
        p.used = true;
        p.family = value == familyName(WeaponFamily::Sword) ? WeaponFamily::Sword : WeaponFamily::Gauntlets;
        return true;
    }
    std::int64_t n = 0;
    if (f[1] == "puesto" && f.size() == 3 && parseInt(value, n) && n > 0 && n < 1'000'000'000) {
        for (std::size_t s = 0; s < kGearSlotCount; ++s) {
            if (f[2] != gearSlotKey(static_cast<GearSlot>(s))) continue;
            p.loadout.slots[s] = static_cast<int>(n);
            return true;
        }
        return false;
    }
    if (f[1] != "ranura" || f.size() != 4 || !parseInt(f[3], n) || n < 0 || n >= 8) return false;
    for (std::size_t w = 0; w < 2; ++w) {
        if (f[2] != kFamilyKeys[w]) continue;
        p.abilities[w][static_cast<std::size_t>(n)] = value;
        return true;
    }
    return false;
}

// Cambios de formato: cada paso lleva las claves de la versión N a la N+1.
void migrateSave(std::map<std::string, std::string>& entries, int from) {
    if (from < 2) {
        // Hito 10: la «Madera de pino» del botín y el «Tronco de pino» de la tala son el mismo material.
        for (const char* prefix : {"llevado.", "mazmorra.botin.", "asegurado.", "bolsa.material.", "bolsa.mazmorra.", "recolectado."}) {
            const auto old = entries.find(std::string(prefix) + "Madera de pino");
            if (old == entries.end()) continue;
            std::string& target = entries[std::string(prefix) + "Tronco de pino"];
            std::int64_t a = 0, b = 0;
            parseInt(old->second, a);
            parseInt(target, b);
            target = num(a + b);
            entries.erase(old);
        }
        // La espada de prueba pasa a ser dos piezas comunes de verdad: no se le quita a nadie.
        auto take = [&](const char* key) {
            const auto it = entries.find(key);
            if (it == entries.end()) return std::string();
            const std::string v = it->second;
            entries.erase(it);
            return v;
        };
        std::string blade = take("espada.hoja");
        std::string grip = take("espada.empunadura");
        if (blade == "hoja_hierro") blade = "hoja_acero";
        const std::string old = "empunadura_";
        if (grip.rfind(old, 0) == 0) grip = "empunadura_pino_" + grip.substr(old.size());
        entries["equipo"] = "1";
        GearItem item = GearBag::starterGauntlets();
        entries["equipo.1"] = gearText(item);
        entries["puesto.guanteletes"] = "1";
        if (findGear(blade) && findGear(grip)) {
            item.def = blade;
            entries["equipo.2"] = gearText(item);
            entries["puesto.hoja"] = "2";
            item.def = grip;
            entries["equipo.3"] = gearText(item);
            entries["puesto.empunadura"] = "3";
        }
    }
    if (from < 3) {
        // Hito 11: las monedas dejan de ser un material y las piezas enteras de los enemigos pasan a ser equipo de verdad,
        // común y en el almacén. Con «una de las tres» se da la última, que es la mejor.
        const bool hasGear = entries.count("equipo") > 0 && entries["equipo"] == "1";
        std::int64_t coins = 0, next = 1;
        for (const auto& [key, value] : entries) {
            std::int64_t uid = 0;
            if (key.rfind("equipo.", 0) == 0 && parseInt(key.substr(7), uid)) next = std::max(next, uid + 1);
        }
        const GearDropConfig drops;
        for (const char* prefix : {"llevado.", "mazmorra.botin.", "asegurado.", "bolsa.material.", "bolsa.mazmorra."}) {
            const auto money = entries.find(std::string(prefix) + kCoinItem);
            if (money != entries.end()) {
                std::int64_t n = 0;
                parseInt(money->second, n);
                coins += std::max<std::int64_t>(0, n);
                entries.erase(money);
            }
            for (const GearDropSource& source : drops.sources) {
                const auto whole = entries.find(prefix + source.item);
                if (whole == entries.end() || !hasGear) continue;
                std::int64_t n = 0;
                parseInt(whole->second, n);
                entries.erase(whole);
                for (std::int64_t i = 0; i < std::min<std::int64_t>(n, 200); ++i) {
                    for (std::size_t part = source.pickOne ? source.parts.size() - 1 : 0; part < source.parts.size(); ++part) {
                        GearItem item;
                        item.def = source.parts[part];
                        item.quality = drops.qualityMax;
                        item.stored = true;
                        entries["equipo." + num(next++)] = gearText(item);
                    }
                }
            }
        }
        if (coins > 0) entries["monedas"] = num(coins);
    }
}

} // namespace

std::uint64_t saveChecksum(const std::string& body) {
    std::uint64_t h = 1469598103934665603ull;
    for (unsigned char c : body) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

const char* loadStatusName(LoadStatus s) {
    switch (s) {
        case LoadStatus::Ok: return "cargada";
        case LoadStatus::Migrated: return "migrada";
        case LoadStatus::Empty: return "nueva";
        case LoadStatus::Corrupt: return "danada";
        case LoadStatus::TooNew: return "de una version posterior";
    }
    return "?";
}

const char* saveTriggerName(SaveTrigger t) {
    switch (t) {
        case SaveTrigger::Interval: return "intervalo";
        case SaveTrigger::LevelUp: return "subida de nivel";
        case SaveTrigger::Death: return "muerte";
        case SaveTrigger::DungeonEnter: return "entrar en mazmorra";
        case SaveTrigger::DungeonExit: return "salir de mazmorra";
        case SaveTrigger::ZoneChange: return "cambio de zona";
        case SaveTrigger::Craft: return "fabricar";
        case SaveTrigger::Trade: return "comerciar";
        case SaveTrigger::BagRecovered: return "bolsa recuperada";
        case SaveTrigger::Secured: return "botin asegurado";
        case SaveTrigger::Quit: return "salir del juego";
        case SaveTrigger::Count: break;
    }
    return "?";
}

void storeProgression(SaveData& save, const Progression& p) {
    for (std::size_t i = 0; i < kSkillCount; ++i) {
        const Skill s = static_cast<Skill>(i);
        save.xp[i] = p.xp(s);
        save.xpBySource[i] = p.xpBySourceAll(s);
    }
    save.profile = p.config().profile;
}

void loadProgression(const SaveData& save, Progression& p) {
    for (std::size_t i = 0; i < kSkillCount; ++i) {
        p.restoreXp(static_cast<Skill>(i), save.xp[i], save.xpBySource[i]);
    }
    p.setProfile(save.profile);
}

std::string serializeSave(const SaveData& save) {
    Writer w;
    w.putInt(kHeader, kSaveFormatVersion);
    w.put("configuracion", save.configVersion);
    w.put("juego", save.gameVersion);
    w.putInt("guardados", save.saveCount);
    w.put("tiempo_jugado", save.playedSeconds);
    w.put("perfil", std::string(profileKey(save.profile)));

    for (std::size_t i = 0; i < kSkillCount; ++i) {
        const std::string key = skillKey(static_cast<Skill>(i));
        if (save.xp[i] > 0) w.put("xp." + key, save.xp[i]);
        for (std::size_t src = 0; src < 3; ++src) {
            if (save.xpBySource[i][src] > 0) w.put("xp_" + std::string(kSourceKeys[src]) + "." + key, save.xpBySource[i][src]);
        }
    }

    w.put("arma", save.activeFamily);
    for (const auto& [id, ranks] : save.abilityRanks) {
        if (ranks > 0) w.putInt("rango." + id, ranks);
    }
    for (std::size_t f = 0; f < 2; ++f) {
        for (std::size_t i = 0; i < 8; ++i) {
            if (!save.abilitySlots[f][i].empty()) {
                w.put("ranura." + std::string(kFamilyKeys[f]) + "." + num(static_cast<std::int64_t>(i)), save.abilitySlots[f][i]);
            }
        }
    }

    if (save.hasTools) {
        w.putBool("herramientas", true);
        for (const auto& [id, wear] : save.tools) w.put("herramienta." + id, wear);
    }
    for (const auto& [id, units] : save.gathered) {
        if (units > 0) w.putInt("recolectado." + id, units);
    }

    if (save.hasGear) {
        w.putBool("equipo", true);
        for (const GearItem& g : save.gear) w.put("equipo." + num(static_cast<std::int64_t>(g.uid)), gearText(g));
        for (std::size_t s = 0; s < kGearSlotCount; ++s) {
            if (save.loadout.slots[s] > 0) w.putInt("puesto." + std::string(gearSlotKey(static_cast<GearSlot>(s))), save.loadout.slots[s]);
        }
    }
    for (const auto& [id, units] : save.crafting.made) {
        if (units > 0) w.putInt("fabricado." + id, units);
    }
    for (const std::string& id : save.crafting.plans) w.putBool("plano." + id, true);
    for (int rarity : save.crafting.rarities) w.putBool("rareza." + num(static_cast<std::int64_t>(rarity)), true);
    if (save.smith.accepted) {
        w.put("encargo.aceptado", save.smith.acceptedAt);
        w.put("encargo.arma", std::string(kFamilyKeys[static_cast<std::size_t>(save.smith.weapon)]));
        if (save.smith.equippedAt >= 0) w.put("encargo.combinado", save.smith.equippedAt);
        if (save.smith.finished) w.putBool("encargo.terminado", true);
    }

    w.putMaterials("suministro.", save.supplies.carried);
    w.putMaterials("almacen.suministro.", save.supplies.stored);
    w.putInt("monedas", save.trade.coins);
    w.put("comerciante.tiempo", save.trade.sinceRestock);
    for (const auto& [id, units] : save.trade.bought) {
        if (units > 0) w.putInt("comerciante.comprado." + id, units);
    }
    for (std::size_t i = 0; i < kPresetCount; ++i) {
        const Preset& p = save.presets[i];
        if (!p.used) continue;
        const std::string prefix = "conjunto." + num(static_cast<std::int64_t>(i)) + ".";
        w.put(prefix + "arma", std::string(familyName(p.family)));
        for (std::size_t s = 0; s < kGearSlotCount; ++s) {
            if (p.loadout.slots[s] > 0) w.putInt(prefix + "puesto." + gearSlotKey(static_cast<GearSlot>(s)), p.loadout.slots[s]);
        }
        for (std::size_t f = 0; f < 2; ++f) {
            for (std::size_t a = 0; a < 8; ++a) {
                if (!p.abilities[f][a].empty()) {
                    w.put(prefix + "ranura." + kFamilyKeys[f] + "." + num(static_cast<std::int64_t>(a)), p.abilities[f][a]);
                }
            }
        }
    }

    const ExpeditionState& e = save.expedition;
    w.putMaterials("llevado.", e.carried);
    w.putMaterials("mazmorra.botin.", e.dungeonLoot);
    w.putMaterials("asegurado.", e.secured);
    w.putBool("mazmorra.dentro", e.inDungeon);
    w.putBool("mazmorra.jefe", e.bossDoor);
    w.putInt("mazmorra.intentos", e.attemptsLeft);
    const DungeonRunState& run = save.dungeon;
    w.putBool("mazmorra.abierta", run.active);
    // En hexadecimal: usa los 64 bits y no cabe en un entero con signo.
    char seed[24];
    std::snprintf(seed, sizeof(seed), "%llx", static_cast<unsigned long long>(run.seed));
    w.put("mazmorra.semilla", std::string(seed));
    w.putInt("mazmorra.nivel", run.level);
    w.putBool("mazmorra.completada", run.completed);
    w.put("mazmorra.tiempo", run.elapsed);
    w.put("mazmorra.cerrada", run.closedLeft);
    w.putInt("mazmorra.completadas", run.completedTotal);
    for (int room : run.visited) w.putBool("mazmorra.vista." + num(static_cast<std::int64_t>(room)), true);
    for (int room : run.cleared) w.putBool("mazmorra.limpia." + num(static_cast<std::int64_t>(room)), true);
    for (int room : run.chests) w.putBool("mazmorra.cofre." + num(static_cast<std::int64_t>(room)), true);
    if (e.bag) {
        w.putBool("bolsa", true);
        w.putPoint("bolsa.", e.bag->location);
        w.put("bolsa.tiempo", e.bag->timeLeft);
        w.putBool("bolsa.en_mazmorra", e.bag->inDungeon);
        w.putMaterials("bolsa.material.", e.bag->materials);
        w.putMaterials("bolsa.mazmorra.", e.bag->dungeonMaterials);
    }

    if (save.pose.valid) {
        w.putPoint("posicion.", save.pose.location);
        w.put("posicion.giro", save.pose.yaw);
    }

    for (const auto& [key, value] : save.unknown) w.put(key, value);
    return w.finish();
}

LoadResult parseSave(const std::string& text) {
    LoadResult result;
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) return result;  // Empty

    // Líneas «clave=valor»; la última con contenido es la suma de control de todo lo anterior.
    std::vector<std::pair<std::string, std::string>> lines;
    std::size_t pos = 0;
    std::size_t checksumAt = std::string::npos;
    std::string checksumValue;
    while (pos < text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t lineStart = pos;
        pos = end + 1;
        if (line.empty()) continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);
        if (key == kChecksumKey) {
            checksumAt = lineStart;
            checksumValue = value;
            break;
        }
        lines.emplace_back(std::move(key), std::move(value));
    }

    result.status = LoadStatus::Corrupt;
    if (checksumAt == std::string::npos || lines.empty() || lines.front().first != kHeader) return result;
    // La suma se calcula sobre el texto tal cual se escribió (con «\n»); se normalizan los «\r\n» por si acaso.
    std::string body = text.substr(0, checksumAt);
    body.erase(std::remove(body.begin(), body.end(), '\r'), body.end());
    char hex[32];
    std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(saveChecksum(body)));
    if (checksumValue != hex) return result;

    std::int64_t format = 0;
    if (!parseInt(lines.front().second, format) || format < 1) return result;
    result.formatFound = static_cast<int>(format);
    if (format > kSaveFormatVersion) {
        result.status = LoadStatus::TooNew;
        return result;
    }

    std::map<std::string, std::string> entries;
    for (std::size_t i = 1; i < lines.size(); ++i) entries[lines[i].first] = lines[i].second;
    migrateSave(entries, result.formatFound);

    SaveData& d = result.data;
    RecoverableBag bag;
    bool hasBag = false;
    bool hasPose = false;

    auto toDouble = [&](const std::string& key, const std::string& v, double& out) {
        if (!parseDouble(v, out)) {
            result.warnings.push_back("valor no valido en " + key + ": " + v);
            return false;
        }
        return true;
    };
    auto toCount = [&](const std::string& key, const std::string& v, int& out) {
        std::int64_t n = 0;
        if (!parseInt(v, n)) {
            result.warnings.push_back("valor no valido en " + key + ": " + v);
            return false;
        }
        out = static_cast<int>(std::clamp<std::int64_t>(n, 0, 1'000'000'000));
        return true;
    };
    auto setPoint = [&](const std::string& axis, const std::string& key, const std::string& v, WorldPoint& p, double& yaw) {
        double value = 0;
        if (!toDouble(key, v, value)) return true;
        if (axis == "x") p.x = value;
        else if (axis == "y") p.y = value;
        else if (axis == "z") p.z = value;
        else if (axis == "giro") yaw = value;
        else return false;
        return true;
    };

    for (const auto& [key, value] : entries) {
        std::string rest;
        bool known = true;
        if (key == "configuracion") d.configVersion = value;
        else if (key == "juego") d.gameVersion = value;
        else if (key == "guardados") parseInt(value, d.saveCount);
        else if (key == "tiempo_jugado") toDouble(key, value, d.playedSeconds);
        else if (key == "perfil") {
            if (value == "x5") d.profile = BalanceProfile::Development;
            else if (value == "x2") d.profile = BalanceProfile::Testing;
            else if (value == "x075") d.profile = BalanceProfile::Extended;
            else d.profile = BalanceProfile::Normal;
        }
        else if (startsWith(key, "xp.", rest)) {
            const Skill s = skillFromKey(rest.c_str());
            if (s == Skill::Count) known = false;
            else toDouble(key, value, d.xp[index(s)]);
        }
        else if (key.rfind("xp_", 0) == 0) {
            known = false;
            for (std::size_t src = 0; src < 3; ++src) {
                if (startsWith(key, ("xp_" + std::string(kSourceKeys[src]) + ".").c_str(), rest)) {
                    const Skill s = skillFromKey(rest.c_str());
                    if (s != Skill::Count) {
                        toDouble(key, value, d.xpBySource[index(s)][src]);
                        known = true;
                    }
                }
            }
        }
        else if (key == "arma") d.activeFamily = value;
        else if (key == "equipo") d.hasGear = value == "1";
        else if (startsWith(key, "equipo.", rest)) {
            GearItem g;
            std::int64_t uid = 0;
            if (parseInt(rest, uid) && uid > 0 && uid < 1'000'000'000 && parseGear(value, g)) {
                g.uid = static_cast<int>(uid);
                d.gear.push_back(std::move(g));
            } else {
                // Con otra clave, para que un objeto nuevo con el mismo número no lo pise.
                d.unknown["equipo_retirado." + rest] = value;
                result.warnings.push_back("objeto desconocido conservado: " + value);
            }
        }
        else if (startsWith(key, "puesto.", rest)) {
            known = false;
            for (std::size_t s = 0; s < kGearSlotCount; ++s) {
                if (rest == gearSlotKey(static_cast<GearSlot>(s))) known = toCount(key, value, d.loadout.slots[s]);
            }
        }
        else if (startsWith(key, "fabricado.", rest)) toCount(key, value, d.crafting.made[rest]);
        else if (startsWith(key, "plano.", rest)) d.crafting.plans.insert(rest);
        else if (startsWith(key, "rareza.", rest)) { int n = 0; if (toCount(key, rest, n)) d.crafting.rarities.insert(n); }
        else if (key == "encargo.aceptado") d.smith.accepted = toDouble(key, value, d.smith.acceptedAt);
        else if (key == "encargo.combinado") toDouble(key, value, d.smith.equippedAt);
        else if (key == "encargo.arma") {
            known = false;
            for (std::size_t f = 0; f < 2; ++f) {
                if (value == kFamilyKeys[f]) { d.smith.weapon = static_cast<WeaponFamily>(f); known = true; }
            }
        }
        else if (key == "encargo.terminado") d.smith.finished = value == "1";
        else if (startsWith(key, "rango.", rest)) toCount(key, value, d.abilityRanks[rest]);
        else if (startsWith(key, "ranura.", rest)) {
            known = false;
            for (std::size_t f = 0; f < 2; ++f) {
                std::string slotText;
                if (startsWith(rest, (std::string(kFamilyKeys[f]) + ".").c_str(), slotText)) {
                    std::int64_t slot = -1;
                    if (parseInt(slotText, slot) && slot >= 0 && slot < 8) {
                        d.abilitySlots[f][static_cast<std::size_t>(slot)] = value;
                        known = true;
                    }
                }
            }
        }
        else if (startsWith(key, "suministro.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.supplies.carried, rest, n); }
        else if (startsWith(key, "almacen.suministro.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.supplies.stored, rest, n); }
        else if (key == "monedas") toCount(key, value, d.trade.coins);
        else if (key == "comerciante.tiempo") toDouble(key, value, d.trade.sinceRestock);
        else if (startsWith(key, "comerciante.comprado.", rest)) toCount(key, value, d.trade.bought[rest]);
        else if (startsWith(key, "conjunto.", rest)) known = parsePreset(rest, value, d.presets);
        else if (key == "herramientas") d.hasTools = value == "1";
        else if (startsWith(key, "herramienta.", rest)) toDouble(key, value, d.tools[rest]);
        else if (startsWith(key, "recolectado.", rest)) toCount(key, value, d.gathered[rest]);
        else if (startsWith(key, "llevado.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.expedition.carried, rest, n); }
        else if (startsWith(key, "mazmorra.botin.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.expedition.dungeonLoot, rest, n); }
        else if (startsWith(key, "asegurado.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.expedition.secured, rest, n); }
        else if (key == "mazmorra.dentro") d.expedition.inDungeon = value == "1";
        else if (key == "mazmorra.jefe") d.expedition.bossDoor = value == "1";
        else if (key == "mazmorra.intentos") toCount(key, value, d.expedition.attemptsLeft);
        else if (key == "mazmorra.abierta") d.dungeon.active = value == "1";
        else if (key == "mazmorra.semilla") d.dungeon.seed = std::strtoull(value.c_str(), nullptr, 16);
        else if (key == "mazmorra.nivel") toCount(key, value, d.dungeon.level);
        else if (key == "mazmorra.completada") d.dungeon.completed = value == "1";
        else if (key == "mazmorra.tiempo") toDouble(key, value, d.dungeon.elapsed);
        else if (key == "mazmorra.cerrada") toDouble(key, value, d.dungeon.closedLeft);
        else if (key == "mazmorra.completadas") toCount(key, value, d.dungeon.completedTotal);
        else if (startsWith(key, "mazmorra.vista.", rest)) { int n = 0; if (toCount(key, rest, n)) d.dungeon.visited.insert(n); }
        else if (startsWith(key, "mazmorra.limpia.", rest)) { int n = 0; if (toCount(key, rest, n)) d.dungeon.cleared.insert(n); }
        else if (startsWith(key, "mazmorra.cofre.", rest)) { int n = 0; if (toCount(key, rest, n)) d.dungeon.chests.insert(n); }
        else if (key == "bolsa") hasBag = value == "1";
        else if (key == "bolsa.tiempo") toDouble(key, value, bag.timeLeft);
        else if (key == "bolsa.en_mazmorra") bag.inDungeon = value == "1";
        else if (startsWith(key, "bolsa.material.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(bag.materials, rest, n); }
        else if (startsWith(key, "bolsa.mazmorra.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(bag.dungeonMaterials, rest, n); }
        else if (startsWith(key, "bolsa.", rest)) { double unused = 0; known = setPoint(rest, key, value, bag.location, unused); }
        else if (startsWith(key, "posicion.", rest)) { hasPose = true; known = setPoint(rest, key, value, d.pose.location, d.pose.yaw); }
        else known = false;

        if (!known) {
            d.unknown[key] = value;
            result.warnings.push_back("clave desconocida conservada: " + key);
        }
    }
    if (hasBag) d.expedition.bag = bag;
    d.pose.valid = hasPose;
    d.formatVersion = kSaveFormatVersion;
    result.status = result.formatFound < kSaveFormatVersion ? LoadStatus::Migrated : LoadStatus::Ok;
    return result;
}

// ---------------------------------------------------------------- AutosaveScheduler

void AutosaveScheduler::request(SaveTrigger trigger) {
    // Si ya había uno pendiente se queda el primero (el motivo solo sirve para el registro).
    if (!pending_) pendingTrigger_ = trigger;
    pending_ = true;
}

void AutosaveScheduler::tick(double dt) { sinceSave_ += std::max(0.0, dt); }

bool AutosaveScheduler::due(SaveTrigger& why) const {
    if (pending_ && sinceSave_ >= config_.minEventGapSeconds) {
        why = pendingTrigger_;
        return true;
    }
    if (sinceSave_ >= config_.intervalSeconds) {
        why = SaveTrigger::Interval;
        return true;
    }
    return false;
}

void AutosaveScheduler::saved() {
    sinceSave_ = 0;
    pending_ = false;
}

} // namespace forge
