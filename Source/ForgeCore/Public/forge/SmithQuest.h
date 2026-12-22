// Encargo guiado del herrero (GDD 4.1): el jugador elige su primera arma y el herrero le enseña el ciclo entero, desde
// los materiales hasta llevarla puesta. Los guanteletes son una sola pieza; la espada, hoja más empuñadura.
// El paso no se guarda: se deduce de lo que llevas y de lo que ya has hecho, así que nunca se queda atascado aunque
// se haga en otro orden. Solo cuentan las piezas hechas por el jugador (los guanteletes de inicio no valen).
// Se puede cambiar de arma mientras no se haya terminado la elegida.
// Mide el tiempo desde que se acepta hasta que se equipa el arma (métrica de la Parte IV).
#pragma once

#include "forge/Crafting.h"

#include <string>
#include <vector>

namespace forge {

// Una fila por arma que el herrero enseña a hacer: con otra familia nueva basta con añadir la suya.
struct FirstWeapon {
    WeaponFamily family = WeaponFamily::Gauntlets;
    std::string forged;  // Receta del yunque
    std::string carved;  // Receta del banco de carpintero; vacía si el arma es de una sola pieza
    std::string name;    // «unos guanteletes de bronce»
    std::string summary; // Para la pantalla de elección
    std::string equip;   // Qué hacer con las piezas acabadas
};
FORGECORE_API const std::vector<FirstWeapon>& firstWeapons();
FORGECORE_API const FirstWeapon* findFirstWeapon(WeaponFamily family);
FORGECORE_API MaterialList firstWeaponCost(const FirstWeapon& w);  // Materiales de todas sus piezas

enum class SmithStep { Talk, Wood, Ore, Smelt, Forge, Planks, Carve, Equip, Return, Done };

struct SmithQuest {
    bool accepted = false;
    bool finished = false;
    WeaponFamily weapon = WeaponFamily::Sword;  // Las partidas de antes de poder elegir iban por la espada
    double acceptedAt = 0;   // s de juego jugado
    double equippedAt = -1;  // <0: todavía no se ha equipado
};

struct SmithQuestConfig {
    int giftIngots = 1;  // Con él bastan las 3 vetas de cobre y las 3 de estaño del pie de la montaña
};

struct SmithProgress {
    SmithStep step = SmithStep::Talk;
    std::string text;  // Qué toca, para la pantalla
};
FORGECORE_API SmithProgress smithProgress(const SmithQuest& q, const Expedition& bag, const GearBag& gear);

// Hablar con el herrero: Choose si hay que elegir arma (o todavía se puede cambiar), Finished si cierra el encargo.
enum class SmithTalk { Choose, Finished, Nothing };
FORGECORE_API SmithTalk talkToSmith(SmithQuest& q);
// Elegir arma. La primera vez acepta el encargo y entrega los lingotes; después solo cambia el arma.
enum class SmithChoice { Accepted, Changed, Nothing };
FORGECORE_API SmithChoice chooseFirstWeapon(SmithQuest& q, WeaponFamily family, Expedition& bag, double playedSeconds, const SmithQuestConfig& cfg = {});
// Llamar al equipar: true la primera vez que se lleva puesta el arma elegida, hecha por el jugador.
FORGECORE_API bool noteFirstWeapon(SmithQuest& q, const GearBag& gear, const Loadout& loadout, double playedSeconds);

} // namespace forge
