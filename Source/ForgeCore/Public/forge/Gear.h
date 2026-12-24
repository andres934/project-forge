// Equipo (GDD 1.2.4.2, 1.5.2, 1.5.4 y bloque 3, hito 10): objetos concretos con calidad, rareza y propiedades,
// lo que se lleva puesto y lo que suma. La rareza decide cuántas propiedades hay; la calidad, la base del objeto.
// Las propiedades repetidas se suman hasta un tope por tipo. Las ocultas ya funcionan, pero no se ven hasta
// pelear un rato con el objeto o enseñárselo al herrero.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Attributes.h"
#include "forge/Export.h"
#include "forge/Progression.h"
#include "forge/Random.h"
#include "forge/Weapons.h"

#include <array>
#include <string>
#include <vector>

namespace forge {

// Cinco piezas de armadura (Paola, 23 dic). La de brazos cubre del codo hacia arriba: las manos son de los guanteletes.
enum class GearSlot { Gauntlets, Blade, Grip, Head, Shoulders, Chest, Arms, Legs, Count };
constexpr std::size_t kGearSlotCount = static_cast<std::size_t>(GearSlot::Count);
FORGECORE_API const char* gearSlotName(GearSlot s);  // «Guanteletes», «Hoja»… (pantalla)
FORGECORE_API const char* gearSlotKey(GearSlot s);   // «guanteletes», «hoja»… (guardado)
FORGECORE_API bool isArmour(GearSlot s);

enum class Rarity { Common, Uncommon, Rare, Epic, Legendary, Unique };
FORGECORE_API const char* rarityName(Rarity r);
FORGECORE_API int propertyCount(Rarity r);  // Común 0 … Único 5

// ---- Propiedades ----

enum class PropertyType {
    // Armas
    CritChance, CritDamage, AttackSpeed, Impact, Cooldown, BlockStability,
    // Armadura
    Defence, Health, Stamina, StaminaRegen, Poise,
    Count
};
constexpr std::size_t kPropertyCount = static_cast<std::size_t>(PropertyType::Count);

struct PropertyDef {
    PropertyType type;
    const char* key;   // Estable para el guardado
    const char* name;  // Pantalla
    bool weapon;       // De arma o de armadura
    bool percent;      // Se enseña como porcentaje
    double min, max;   // Tirada en un objeto T1
    double cap;        // Tope de la suma de todo el equipo
};
FORGECORE_API const std::array<PropertyDef, kPropertyCount>& propertyCatalog();
FORGECORE_API const PropertyDef& propertyDef(PropertyType t);

struct GearProperty {
    PropertyType type = PropertyType::CritChance;
    double value = 0;
};

// ---- Objetos ----

// Peso de la armadura (Paola, 24 dic): decide el aspecto. La clase de peso sigue saliendo del peso sumado (1.5.4).
enum class ArmourStyle { Medium, Light, Heavy };

struct GearDef {
    std::string id;    // Las hojas y empuñaduras usan el mismo id que su pieza de forge/Weapons.h
    std::string name;
    GearSlot slot = GearSlot::Gauntlets;
    int tier = 1;
    int level = 1;       // Nivel que pide para equiparse: Ataque en armas y Defensa en armadura
    double defence = 0;  // Solo armadura
    double weight = 1;
    std::vector<GearProperty> base;  // Lo que da siempre, aparte de las propiedades sorteadas
    ArmourStyle style = ArmourStyle::Medium;  // Solo armadura
};
FORGECORE_API const std::vector<GearDef>& gearCatalog();
FORGECORE_API const GearDef* findGear(const std::string& id);
FORGECORE_API Skill equipSkill(GearSlot s);

struct GearItem {
    int uid = 0;
    std::string def;
    double quality = 0.5;  // 0–1
    Rarity rarity = Rarity::Common;
    std::vector<GearProperty> properties;
    bool revealed = true;
    bool crafted = false;      // Hecho por el jugador
    double combatSeconds = 0;  // Peleado con el objeto mientras las propiedades siguen ocultas
    bool stored = false;       // En el almacén del pueblo: hay que sacarlo para equiparlo (3.4)
};

struct GearConfig {
    double qualityMin = 0.92, qualityMax = 1.08;  // Lo que multiplica la calidad a la base del objeto
    double uniqueBase = 1.15;                     // Base mejorada de un Único
    double gripQualityShare = 0.5;                // La empuñadura modifica «moderadamente»
    double propertyTierGrowth = 0.25;             // Por tier por encima del 1
    double revealCombatSeconds = 30;
    double bareHandsDamage = 0.5;                 // Sin guanteletes
};

FORGECORE_API const char* qualityName(double quality);
FORGECORE_API double baseMultiplier(const GearItem& item, const GearConfig& cfg = {});
// Sortea las propiedades que pide la rareza: distintas entre sí y del grupo del objeto (arma o armadura). favoured
// inclina el sorteo hacia una (Count = ninguna). Quedan ocultas si hay alguna.
FORGECORE_API void rollProperties(GearItem& item, Random& rng, PropertyType favoured = PropertyType::Count, double favouredWeight = 1.0,
                                  const GearConfig& cfg = {});

// ---- Equipo que sueltan los enemigos (3.7 y 3.8, hito 11) ----

struct GearDropSource {
    std::string item;                // Nombre en el botín del enemigo
    std::vector<std::string> parts;  // Equipo que da
    bool pickOne = false;            // Solo una de las piezas, todas con la misma probabilidad
};

struct GearDropConfig {
    // La espada entera son sus dos piezas; la armadura pesada, una de las cinco.
    std::vector<GearDropSource> sources = {
        {"Espada corta de bronce", {"hoja_bronce", "empunadura_pino_una_mano"}, false},
        {"Espada de bronce", {"hoja_bronce", "empunadura_pino_una_mano"}, false},
        {"Guanteletes grandes de bronce", {"guanteletes_bronce"}, false},
        {"Armadura pesada de bronce", {"yelmo_bronce", "hombreras_bronce", "coraza_bronce", "brazales_bronce", "grebas_bronce"}, true},
    };
    // Común a legendario, en pesos: lo que sueltan los enemigos rara vez trae propiedades.
    std::array<double, 5> rarity{95, 4, 0.8, 0.19, 0.01};
    std::array<double, 5> rarityElite{80, 15, 4, 0.9, 0.1};
    double qualityMin = 0.05, qualityMax = 0.60;  // Usado: en general, peor que lo fabricado
    double uniqueChance = 0.0001;                 // Fija e independiente (3.7)
    double uniqueQualityMin = 0.75;
    int uniqueLevelWindow = 20;                   // Solo si el nivel del objeto está a 20 o menos por debajo del tuyo
};
// Vacío si ese botín no es una pieza de equipo.
FORGECORE_API std::vector<GearItem> rollGearDrop(const std::string& lootItem, bool elite, const Progression& p, Random& rng,
                                                 const GearDropConfig& drops = {}, const GearConfig& cfg = {});

class FORGECORE_API GearBag {
public:
    // Guanteletes comunes con las cifras de siempre (suposición de 4.1).
    static GearItem starterGauntlets();

    int add(GearItem item);  // Devuelve el uid asignado
    const GearItem* find(int uid) const;
    GearItem* find(int uid);
    const std::vector<GearItem>& items() const { return items_; }
    bool remove(int uid);  // Vendido; quien llama comprueba antes que no esté puesto
    void restore(std::vector<GearItem> items);

private:
    std::vector<GearItem> items_;
    int next_ = 1;
};

// Lo que se lleva puesto, por uid (0 = vacío). La espada es la hoja más la empuñadura elegidas: combinar y separar no
// cuesta nada ni cambia las piezas (1.2.4).
struct Loadout {
    std::array<int, kGearSlotCount> slots{};
    int& operator[](GearSlot s) { return slots[static_cast<std::size_t>(s)]; }
    int operator[](GearSlot s) const { return slots[static_cast<std::size_t>(s)]; }
    bool swordReady() const { return (*this)[GearSlot::Blade] != 0 && (*this)[GearSlot::Grip] != 0; }
    FORGECORE_API bool wears(int uid) const;
};

enum class EquipBlock { None, Unknown, Level, Stored };
struct EquipCheck {
    EquipBlock block = EquipBlock::Unknown;
    int level = 1;
    Skill skill = Skill::Attack;
    bool ok() const { return block == EquipBlock::None; }
};
FORGECORE_API EquipCheck checkEquip(const GearItem& item, const Progression& p);
FORGECORE_API EquipCheck equip(const GearBag& bag, Loadout& loadout, int uid, const Progression& p);
// Quita de las ranuras lo que ya no existe o no encaja (al cargar una partida).
FORGECORE_API void sanitizeLoadout(const GearBag& bag, Loadout& loadout);

// ---- Lo que suma el equipo ----

struct LoadoutStats {
    std::array<double, kPropertyCount> properties{};  // Lo sorteado, con tope por tipo, más la base de cada pieza
    double defence = 0;       // Base de las armaduras más la propiedad de defensa
    double armourWeight = 0;  // Sin el arma
    double operator[](PropertyType t) const { return properties[static_cast<std::size_t>(t)]; }
};
// Suma a cada atributo lo que da el equipo, detrás de lo que dan las disciplinas y con su propio nombre en el desglose
// (1.5.4). No toca niveles ni experiencia.
FORGECORE_API StatValue withGear(StatValue fromSkills, const LoadoutStats& gear, PropertyType type);
// Solo cuenta el arma activa (guanteletes, u hoja y empuñadura) más la armadura.
FORGECORE_API LoadoutStats loadoutStats(const GearBag& bag, const Loadout& loadout, WeaponFamily active, const GearConfig& cfg = {});
// Arma lista para usar: piezas equipadas con su calidad y las propiedades de velocidad, impacto y bloqueo.
FORGECORE_API Weapon buildWeapon(const GearBag& bag, const Loadout& loadout, WeaponFamily family, const GauntletConfig& gauntlets = {},
                                 const GearConfig& cfg = {}, const AttributeConfig& attributes = {});

// ---- Propiedades ocultas ----

// Tiempo de combate con lo puesto; devuelve los uid que se acaban de revelar.
FORGECORE_API std::vector<int> tickReveal(GearBag& bag, const Loadout& loadout, WeaponFamily active, double combatSeconds, const GearConfig& cfg = {});
FORGECORE_API int revealAll(GearBag& bag);  // El herrero, gratis

} // namespace forge
