// Encargo guiado del herrero (GDD 4.1): enseña el ciclo entero, de talar un pino a combinar la primera espada.
// El paso no se guarda: se deduce de lo que llevas y de lo que ya has hecho, así que nunca se queda atascado aunque
// se haga en otro orden. Solo cuentan las piezas hechas por el jugador (una partida antigua ya trae una espada).
// Mide el tiempo desde que se acepta hasta que se equipa la espada (métrica de la Parte IV).
#pragma once

#include "forge/Crafting.h"

#include <string>

namespace forge {

enum class SmithStep { Talk, Wood, Ore, Smelt, Blade, Planks, Grip, Combine, Return, Done };

struct SmithQuest {
    bool accepted = false;
    bool finished = false;
    double acceptedAt = 0;   // s de juego jugado
    double combinedAt = -1;  // <0: todavía no se ha combinado
};

struct SmithQuestConfig {
    int giftIngots = 1;  // Con él bastan las 3 vetas de cobre y las 3 de estaño del pie de la montaña
};

struct SmithProgress {
    SmithStep step = SmithStep::Talk;
    std::string text;  // Qué toca, para la pantalla
};
FORGECORE_API SmithProgress smithProgress(const SmithQuest& q, const Expedition& bag, const GearBag& gear);

// Hablar con el herrero. Acepta el encargo o lo cierra; Nothing si no toca ninguna de las dos cosas.
enum class SmithTalk { Accepted, Finished, Nothing };
FORGECORE_API SmithTalk talkToSmith(SmithQuest& q, Expedition& bag, double playedSeconds, const SmithQuestConfig& cfg = {});
// Llamar al equipar: true la primera vez que hay una espada propia combinada con el encargo en marcha.
FORGECORE_API bool noteSwordCombined(SmithQuest& q, const GearBag& gear, const Loadout& loadout, double playedSeconds);

} // namespace forge
