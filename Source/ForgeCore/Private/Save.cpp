#include "forge/Save.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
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

// Cambios de formato: cada paso lleva las claves de la versión N a la N+1. Hoy solo existe la 1.
// Ejemplo futuro: «if (from < 2) { renombrar "xp.herreria" a "xp.forja" }».
void migrateSave(std::map<std::string, std::string>& /*entries*/, int /*from*/) {}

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
    if (!save.swordBlade.empty()) w.put("espada.hoja", save.swordBlade);
    if (!save.swordGrip.empty()) w.put("espada.empunadura", save.swordGrip);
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

    const ExpeditionState& e = save.expedition;
    w.putMaterials("llevado.", e.carried);
    w.putMaterials("mazmorra.botin.", e.dungeonLoot);
    w.putMaterials("asegurado.", e.secured);
    w.putBool("mazmorra.dentro", e.inDungeon);
    w.putBool("mazmorra.jefe", e.bossDoor);
    w.putInt("mazmorra.intentos", e.attemptsLeft);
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
        else if (key == "espada.hoja") d.swordBlade = value;
        else if (key == "espada.empunadura") d.swordGrip = value;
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
        else if (key == "herramientas") d.hasTools = value == "1";
        else if (startsWith(key, "herramienta.", rest)) toDouble(key, value, d.tools[rest]);
        else if (startsWith(key, "recolectado.", rest)) toCount(key, value, d.gathered[rest]);
        else if (startsWith(key, "llevado.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.expedition.carried, rest, n); }
        else if (startsWith(key, "mazmorra.botin.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.expedition.dungeonLoot, rest, n); }
        else if (startsWith(key, "asegurado.", rest)) { int n = 0; if (toCount(key, value, n)) addMaterials(d.expedition.secured, rest, n); }
        else if (key == "mazmorra.dentro") d.expedition.inDungeon = value == "1";
        else if (key == "mazmorra.jefe") d.expedition.bossDoor = value == "1";
        else if (key == "mazmorra.intentos") toCount(key, value, d.expedition.attemptsLeft);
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
