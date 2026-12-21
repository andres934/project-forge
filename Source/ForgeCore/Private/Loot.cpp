#include "forge/Loot.h"

#include <algorithm>
#include <cstdlib>

namespace forge {

namespace {

std::string trim(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == sep) {
            parts.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return parts;
}

bool parseDrop(const std::string& text, LootDrop& out) {
    const std::vector<std::string> f = split(text, ':');
    out = LootDrop{};
    out.item = trim(f[0]);
    if (out.item.empty()) return false;
    if (f.size() > 1) {
        const std::string count = trim(f[1]);
        const std::size_t dash = count.find('-');
        if (dash == std::string::npos) {
            out.minCount = out.maxCount = std::atoi(count.c_str());
        } else {
            out.minCount = std::atoi(count.substr(0, dash).c_str());
            out.maxCount = std::atoi(count.substr(dash + 1).c_str());
        }
    }
    if (f.size() > 2) {
        std::string p = trim(f[2]);
        const bool percent = !p.empty() && p.back() == '%';
        if (percent) p.pop_back();
        out.chance = std::atof(p.c_str()) / (percent ? 100.0 : 1.0);
    }
    out.minCount = std::max(0, out.minCount);
    out.maxCount = std::max(out.minCount, out.maxCount);
    out.chance = std::clamp(out.chance, 0.0, 1.0);
    return out.maxCount > 0;
}

} // namespace

bool parseEquipmentLoot(const std::string& line, EquipmentLoot& out) {
    out = EquipmentLoot{};
    const std::size_t eq = line.find('=');
    const std::string list = eq == std::string::npos ? line : line.substr(eq + 1);
    out.piece = eq == std::string::npos ? std::string() : trim(line.substr(0, eq));
    for (const std::string& part : split(list, ';')) {
        LootDrop drop;
        if (!trim(part).empty() && parseDrop(part, drop)) out.drops.push_back(drop);
    }
    return !out.drops.empty();
}

std::vector<LootItem> rollLoot(const std::vector<EquipmentLoot>& equipment, Random& rng, bool elite, const LootConfig& cfg) {
    std::vector<LootItem> result;
    for (const EquipmentLoot& piece : equipment) {
        for (const LootDrop& drop : piece.drops) {
            const double chance = std::min(1.0, drop.chance * (elite ? cfg.eliteChanceMultiplier : 1.0));
            if (!rng.chance(chance)) continue;
            int count = rng.range(drop.minCount, drop.maxCount) + (elite ? cfg.eliteExtraCount : 0);
            if (count <= 0) continue;
            auto it = std::find_if(result.begin(), result.end(), [&](const LootItem& l) { return l.item == drop.item; });
            if (it == result.end()) {
                result.push_back({drop.item, count});
            } else {
                it->count += count;
            }
        }
    }
    return result;
}

} // namespace forge
