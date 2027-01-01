// Cómo suena cada enemigo (Paola, 23 dic): la voz de cada animal según lo que hace, los pasos según sus patas y lo que se
// oye cuando te alcanza. Los sonidos los fabrica Tools/Audio/make_sounds.py. Es puro aspecto. Cifras PROVISIONALES.
#pragma once

#include "forge/CreatureModel.h"
#include "forge/Enemy.h"
#include "forge/EnemyOutfit.h"
#include "forge/Export.h"
#include "forge/Feel.h"
#include "forge/Random.h"

#include <string>

namespace forge {

// ---- Voz ----

// De menos a más urgente: lo urgente corta a lo que estuviera sonando.
enum class VoiceEvent { Idle, Threat, Alert, Hurt, Attack, Windup, Charge, Death, Count };
// Vacío = ese animal calla en ese momento.
FORGECORE_API const char* voiceSound(CreatureKind kind, VoiceEvent event);

struct VoiceInput {
    EnemyMode mode = EnemyMode::Idle;
    bool telegraphing = false;
    char strike = 'N';      // Del golpe que avisa; 'C' = embestida
    bool charging = false;
};

struct VoiceConfig {
    double idleMin = 6, idleMax = 16;          // s entre voces estando tranquilo
    double threatMin = 2.2, threatMax = 4.8;   // …y mientras te rodea o huye
    double howlChance = 0.25;                  // Lobo tranquilo: parte de las veces que aúlla en lugar de gruñir
    double personal = 0.07;                    // ± de tono propio de cada ejemplar
};

// Decide cuándo habla un animal, sin pisarse a sí mismo. id vacío = nada nuevo este fotograma.
class FORGECORE_API CreatureVoice {
public:
    explicit CreatureVoice(CreatureKind kind = CreatureKind::Wolf, std::uint64_t seed = 1, const VoiceConfig& cfg = {});
    SoundPlay tick(double dt, const VoiceInput& in);
    // staggered: el golpe le corta lo que estuviera haciendo, y también la voz.
    SoundPlay hurt(bool staggered);
    SoundPlay die();
    void reset();

private:
    SoundPlay say(VoiceEvent event);

    CreatureKind kind_;
    VoiceConfig cfg_;
    Random rng_;
    double pitch_ = 1;
    double wait_ = 0;   // s hasta la próxima voz suelta
    double busy_ = 0;   // s que le quedan a la que suena
    VoiceEvent saying_ = VoiceEvent::Idle;
    EnemyMode mode_ = EnemyMode::Idle;
    bool telegraphing_ = false;
    bool charging_ = false;
};

// ---- Pasos ----

enum class FootKind { Boot, HeavyBoot, Paw, Hoof, HeavyHoof, Claws, Count };
FORGECORE_API FootKind footFor(CreatureKind kind);
FORGECORE_API FootKind footFor(OutfitKind kind);

struct FootSound {
    std::string sound;    // Encima de la pisada del suelo; vacío = solo el suelo
    double volume = 1;
    double pitch = 1;
    double ground = 1;    // Cuánto suena el suelo; 0 = nada, y sin polvo
};
FORGECORE_API FootSound footSound(FootKind foot, Surface surface);

// Patas que se apoyan entre dos fotogramas, según la misma animación que se ve: un bit por pata (0 delantera izquierda …
// 3 trasera derecha) o, en la larva, por anillo con patas (0 la cabeza … 3).
FORGECORE_API unsigned creatureFootfalls(CreatureKind kind, const CreatureState& before, const CreatureState& now);
// Lo mismo para la bestia; speed como en BossPoseInput.
FORGECORE_API unsigned bossFootfalls(double gaitBefore, double gaitNow, double speed);

// ---- Golpes que recibes ----

FORGECORE_API const char* hitSound(CreatureKind kind);
FORGECORE_API const char* hitSound(OutfitKind kind);

// De qué está hecho su cuerpo, para los golpes que le das.
FORGECORE_API HitMaterial bodyMaterial(CreatureKind kind);
FORGECORE_API HitMaterial bodyMaterial(OutfitKind kind);

} // namespace forge
