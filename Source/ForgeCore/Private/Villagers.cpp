#include "forge/Villagers.h"

#include "forge/Experience.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace forge {

namespace {
constexpr int kOakLevel = 20;  // Nivel de los tablones de roble en el catálogo de recetas; lo vigila un test

std::string twoDigits(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }

const char* describeRisk(double combat, int level) {
    switch (relativeDifficulty(combat, level)) {
    case Difficulty::Gray: return "ya no te ensenan nada";
    case Difficulty::Green: return "faciles para ti";
    case Difficulty::White: return "a tu medida";
    case Difficulty::Orange: return "peligrosos para ti";
    case Difficulty::Red: return "ni te acerques todavia";
    }
    return "";
}

std::string pick(const std::vector<std::string>& lines, int talk) {
    return lines[static_cast<std::size_t>(std::max(0, talk)) % lines.size()];
}

VillagerLine scoutLine(const VillagerNews& news, int talk) {
    const int zones = static_cast<int>(news.zones.size());
    const int turn = std::max(0, talk) % (zones + 1);
    VillagerLine line;
    if (turn == 0) {
        line.rift = true;
        if (news.riftClosedSeconds > 0) {
            const int left = static_cast<int>(std::ceil(news.riftClosedSeconds));
            line.text = "La grieta esta cerrada. Se abrira en " + std::to_string(left / 60) + ":" + twoDigits(left % 60) + ", por alli";
        } else {
            line.text = "La grieta esta abierta, por alli. Dentro son de nivel " + std::to_string(news.riftLevel);
        }
        return line;
    }
    std::vector<int> order(news.zones.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return news.zones[a].meters < news.zones[b].meters; });
    line.zone = order[static_cast<std::size_t>(turn - 1)];
    const VillagerSight& z = news.zones[static_cast<std::size_t>(line.zone)];
    line.text = z.name + ": a unos " + std::to_string(static_cast<int>(std::lround(z.meters / 10.0)) * 10) + " m, por alli. ";
    if (z.waves) {
        line.text += "Salen en oleadas";
    } else if (z.alive <= 0) {
        line.text += "Ahora no queda ninguno";
    } else {
        line.text += (z.alive == 1 ? "Queda 1" : "Quedan " + std::to_string(z.alive));
    }
    line.text += ". Nivel " + std::to_string(z.level) + ", " + describeRisk(news.combatLevel, z.level);
    return line;
}
} // namespace

const std::vector<VillagerDef>& villagers() {
    static const std::vector<VillagerDef> list = {
        {VillagerRole::Smith, "herrero", "Herrero", "hablar con el herrero"},
        {VillagerRole::Merchant, "comerciante", "Comerciante", "hablar con el comerciante"},
        {VillagerRole::Keeper, "almacen", "Encargado del almacen", "hablar con el encargado del almacen"},
        {VillagerRole::Carpenter, "carpintero", "Carpintero", "hablar con el carpintero y usar el banco"},
        {VillagerRole::Scout, "vigia", "Vigia", "hablar con el vigia"},
    };
    return list;
}

const VillagerDef* findVillager(const std::string& id) {
    for (const VillagerDef& v : villagers()) {
        if (v.id == id) return &v;
    }
    return nullptr;
}

VillagerLine villagerLine(VillagerRole role, const VillagerNews& news, int talk) {
    switch (role) {
    case VillagerRole::Smith:
        return {news.smithHasNews ? "Acercate, tenemos trabajo" : "Traeme lo que forjes y te dire que propiedades tiene"};
    case VillagerRole::Merchant:
        if (news.coins <= 0) return {"Sin monedas? Te compro lo que traigas, a mitad de su valor"};
        return {pick({"Mira sin prisa. Repongo de vez en cuando", "Compro de todo, a mitad de su valor", "Si se te rompe el pico o el hacha, aqui siempre hay"}, talk)};
    case VillagerRole::Keeper:
        if (news.stored <= 0) return {"Esta vacio. Lo que recojas se guarda solo al volver al pueblo"};
        return {pick({"Te guardo " + std::to_string(news.stored) + (news.stored == 1 ? " material" : " materiales") + ", a salvo",
                      "El equipo que no uses, dejamelo: aqui no ocupa"}, talk)};
    case VillagerRole::Carpenter:
        if (news.oakLogs > 0 && news.carpentry >= kOakLevel) return {"Buen roble. En el banco salen tablones de primera"};
        if (news.pineLogs > 0) {
            return {"Tienes " + std::to_string(news.pineLogs) + (news.pineLogs == 1 ? " tronco" : " troncos") + " de pino. Sacale tablones en el banco"};
        }
        if (!news.hasAxe) return {"Sin hacha no hay madera. El comerciante las vende"};
        if (news.oakLogs > 0) return {"Ese roble es duro: vuelve con Carpinteria " + std::to_string(kOakLevel)};
        return {"Trae troncos de pino y haremos tablones y empunaduras"};
    case VillagerRole::Scout: return scoutLine(news, talk);
    case VillagerRole::Count: break;
    }
    return {};
}

} // namespace forge
