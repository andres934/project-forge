// Armas del MVP1 (GDD 1.2.1, 1.2.4, 1.5.2): guanteletes de fabricación directa y espada convencional modular
// (hoja de herrería + empuñadura de carpintería). La hoja define daño, alcance, impacto y escalado; la empuñadura
// modifica moderadamente velocidad, estabilidad, ventana de parry, impacto y peso.
// Cifras PROVISIONALES y configurables: las piezas de prueba son datos, no reglas.
#pragma once

#include "forge/Attributes.h"
#include "forge/Combat.h"
#include "forge/Export.h"
#include "forge/Skills.h"

#include <string>
#include <vector>

namespace forge {

enum class WeaponFamily { Gauntlets, Sword };

FORGECORE_API const char* familyName(WeaponFamily f);   // «guanteletes», «espada» (métricas)
FORGECORE_API const char* familyTitle(WeaponFamily f);  // «Guanteletes», «Espada» (pantalla)
FORGECORE_API Skill affinityOf(WeaponFamily f);

// Empuñaduras (1.2.4): una mano, mano y media (mano secundaria libre) y dos manos.
enum class GripType { OneHanded, HandAndHalf, TwoHanded };
FORGECORE_API const char* gripName(GripType g);

struct BladePart {
    std::string id;      // «hoja_bronce»
    std::string name;    // «Hoja de bronce»
    int tier = 1;
    double damage = 13;  // D_arma
    double impact = 1.0; // Multiplicador del impacto de los golpes
    double reach = 1.0;  // Multiplicador del alcance de los golpes
    double stability = 0.65;  // Fracción bloqueada con la hoja
    double strengthWeight = 1.0;  // Espada convencional: solo fuerza (1.2.4)
    double weight = 2.0;
};

struct GripPart {
    std::string id;
    std::string name;
    int tier = 1;
    GripType type = GripType::OneHanded;
    double speed = 1.0;          // >1 = golpes más rápidos
    double damage = 1.0;
    double impact = 1.0;
    double stability = 0.0;      // Se suma a la de la hoja
    double parryWindow = 0.0;    // s que se suman a la ventana de parry
    double weight = 0.5;
    double reach = 1.0;          // Multiplica el alcance: un mango más largo deja más hoja fuera del puño
};

// Arma lista para usar: perfil para las fórmulas de atributos y lo que cambia en los golpes y la defensa.
struct Weapon {
    std::string name;
    WeaponFamily family = WeaponFamily::Gauntlets;
    WeaponProfile profile;
    GripType grip = GripType::OneHanded;
    double speed = 1.0;         // Divide la duración de los golpes
    double impact = 1.0;        // Multiplica el impacto de los golpes
    double reach = 1.0;         // Multiplica el alcance
    double parryWindow = 0.0;   // s extra de ventana de parry
    double weight = 1.0;        // Suma al peso del equipo de combate (clase de peso)
    std::string bladeId, gripId;
};

struct GauntletConfig {
    std::string name = "Guanteletes de bronce";
    double damage = 10;
    double strengthWeight = 0.5;  // Fuerza/Agilidad 50/50
    double stability = 0.6;
    double weight = 1.0;
};

FORGECORE_API Weapon makeGauntlets(const GauntletConfig& cfg = {});
// Combina hoja y empuñadura (1.2.4): sin estación, sin XP y sin tiradas nuevas; las piezas no cambian.
FORGECORE_API Weapon combineSword(const BladePart& blade, const GripPart& grip);

// Piezas que se pueden fabricar en el MVP1 (hito 10). Las tiradas de calidad y propiedades viven en forge/Gear.h.
FORGECORE_API const std::vector<BladePart>& bladeCatalog();
FORGECORE_API const std::vector<GripPart>& gripCatalog();
// Alcance de referencia de cada familia (GDD 1.2.1): los guanteletes son el mínimo; las dagas, cuando lleguen,
// algo más (~1,15×) y la espada bastante más (~1,7×). Lo marca el alcance de los golpes de cada repertorio.
// Busca por id exacto o por parte del nombre/id sin tildes («bronce», «dosmanos»); nullptr si no hay.
FORGECORE_API const BladePart* findBlade(const std::vector<BladePart>& blades, const std::string& query);
FORGECORE_API const GripPart* findGrip(const std::vector<GripPart>& grips, const std::string& query);

FORGECORE_API const WeaponMoveset& movesetOf(WeaponFamily f);

// Acción ajustada al arma: tiempos por la velocidad, impacto y alcance por la hoja y la empuñadura.
FORGECORE_API AttackAction applyWeapon(const AttackAction& action, const Weapon& weapon);

} // namespace forge
