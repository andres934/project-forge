#include "Test.h"

#include "forge/Crafting.h"
#include "forge/Villagers.h"

#include <set>

using namespace forge;

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

VillagerNews busyDay() {
    VillagerNews n;
    n.riftLevel = 4;
    n.zones = {{"Lobos", 133, 3, 3, false}, {"Duelistas", 98, 5, 0, false}, {"Larvas de la grieta", 103, 2, 0, true}};
    return n;
}
} // namespace

TEST_CASE("Vecinos: los cinco del primer MVP, cada uno con su nombre, su aviso y algo que decir") {
    CHECK(villagers().size() == static_cast<std::size_t>(VillagerRole::Count));
    std::set<std::string> ids;
    for (const VillagerDef& v : villagers()) {
        ids.insert(v.id);
        CHECK(findVillager(v.id) == &v);
        CHECK(!v.name.empty() && !v.prompt.empty());
        for (int talk = 0; talk < 8; ++talk) {
            CHECK(!villagerLine(v.role, VillagerNews{}, talk).text.empty());
            CHECK(!villagerLine(v.role, busyDay(), talk).text.empty());
        }
        CHECK(!villagerLine(v.role, busyDay(), -3).text.empty());
    }
    CHECK(ids.size() == villagers().size());
    CHECK(findVillager("alcalde") == nullptr);
}

TEST_CASE("Vigia: cuenta primero la grieta y luego las zonas, de la mas cercana a la mas lejana, y vuelve a empezar") {
    const VillagerNews n = busyDay();
    CHECK(villagerLine(VillagerRole::Scout, n, 0).rift);
    CHECK(villagerLine(VillagerRole::Scout, n, 1).zone == 1);
    CHECK(villagerLine(VillagerRole::Scout, n, 2).zone == 2);
    CHECK(villagerLine(VillagerRole::Scout, n, 3).zone == 0);
    CHECK(villagerLine(VillagerRole::Scout, n, 4).rift);
    CHECK(has(villagerLine(VillagerRole::Scout, n, 1).text, "no queda ninguno"));
    CHECK(has(villagerLine(VillagerRole::Scout, n, 2).text, "oleadas"));
    CHECK(has(villagerLine(VillagerRole::Scout, n, 3).text, "a unos 130 m"));
    CHECK(has(villagerLine(VillagerRole::Scout, n, 3).text, "Quedan 3"));
}

TEST_CASE("Vigia: dice si la grieta esta abierta o cuanto falta, y avisa de lo que te supera") {
    VillagerNews n = busyDay();
    CHECK(has(villagerLine(VillagerRole::Scout, n, 0).text, "abierta"));
    CHECK(has(villagerLine(VillagerRole::Scout, n, 0).text, "nivel 4"));
    n.riftClosedSeconds = 124.2;
    CHECK(has(villagerLine(VillagerRole::Scout, n, 0).text, "2:05"));
    n.zones = {{"Fuera de rango", 165, 60, 1, false}};
    CHECK(has(villagerLine(VillagerRole::Scout, n, 1).text, "ni te acerques"));
    n.combatLevel = 99;
    CHECK(has(villagerLine(VillagerRole::Scout, n, 1).text, "ya no te ensenan nada"));
}

TEST_CASE("Carpintero: orienta segun la madera, el hacha y el nivel, con el mismo nivel de roble que las recetas") {
    VillagerNews n;
    n.hasAxe = false;
    CHECK(has(villagerLine(VillagerRole::Carpenter, n, 0).text, "hacha"));
    n.hasAxe = true;
    CHECK(has(villagerLine(VillagerRole::Carpenter, n, 0).text, "Trae troncos"));
    n.pineLogs = 1;
    CHECK(has(villagerLine(VillagerRole::Carpenter, n, 0).text, "1 tronco de pino"));
    n.pineLogs = 0;
    n.oakLogs = 2;
    const RecipeDef* oak = findRecipe("tablones_roble");
    CHECK(oak != nullptr);
    if (!oak) return;
    n.carpentry = oak->level - 1;
    CHECK(has(villagerLine(VillagerRole::Carpenter, n, 0).text, "Carpinteria " + std::to_string(oak->level)));
    n.carpentry = oak->level;
    CHECK(has(villagerLine(VillagerRole::Carpenter, n, 0).text, "Buen roble"));
}

TEST_CASE("Comerciante y almacen: hablan de tus monedas y de lo que tienes guardado") {
    VillagerNews n;
    CHECK(has(villagerLine(VillagerRole::Merchant, n, 0).text, "Sin monedas"));
    n.coins = 10;
    CHECK(villagerLine(VillagerRole::Merchant, n, 0).text != villagerLine(VillagerRole::Merchant, n, 1).text);
    CHECK(has(villagerLine(VillagerRole::Keeper, n, 0).text, "vacio"));
    n.stored = 12;
    CHECK(has(villagerLine(VillagerRole::Keeper, n, 0).text, "12 materiales"));
}
