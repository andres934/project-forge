#include "forge/EnemySounds.h"

#include <algorithm>
#include <cmath>

namespace forge {
namespace {

constexpr double kPi = 3.14159265358979323846;

// s que dura cada voz: mientras, el animal no empieza otra igual o menos urgente.
double lasts(VoiceEvent e) {
    switch (e) {
    case VoiceEvent::Idle: return 1.2;
    case VoiceEvent::Threat: return 1.2;
    case VoiceEvent::Alert: return 0.6;
    case VoiceEvent::Hurt: return 0.4;
    case VoiceEvent::Attack: return 0.5;
    case VoiceEvent::Windup: return 0.95;
    case VoiceEvent::Charge: return 0.9;
    default: return 60;
    }
}

double between(Random& rng, double min, double max) { return min + (max - min) * rng.unit(); }

// ¿Pasa la fase por un múltiplo de 2π entre un fotograma y el siguiente? Los saltos grandes no son pasos.
bool lands(double before, double now) {
    double moved = std::fmod(now - before, 2 * kPi);
    if (moved < 0) moved += 2 * kPi;
    if (moved <= 0 || moved > kPi) return false;
    double at = std::fmod(before, 2 * kPi);
    if (at < 0) at += 2 * kPi;
    return at + moved >= 2 * kPi;
}

} // namespace

const char* voiceSound(CreatureKind kind, VoiceEvent event) {
    using E = VoiceEvent;
    switch (kind) {
    case CreatureKind::Wolf:
        switch (event) {
        case E::Idle: case E::Threat: return "lobo_grunido";
        case E::Alert: return "lobo_ladrido";
        case E::Attack: case E::Windup: case E::Charge: return "lobo_ataque";
        case E::Hurt: return "lobo_dolor";
        case E::Death: return "lobo_muerte";
        default: return "";
        }
    case CreatureKind::Boar:
        switch (event) {
        case E::Idle: return "jabali_grunido";
        case E::Threat: case E::Alert: case E::Attack: return "jabali_bufido";
        case E::Windup: return "jabali_furia";
        case E::Charge: return "jabali_carga";
        case E::Hurt: return "jabali_dolor";
        case E::Death: return "jabali_muerte";
        default: return "";
        }
    case CreatureKind::Deer:
        switch (event) {
        case E::Idle: return "ciervo_balido";
        case E::Threat: case E::Alert: return "ciervo_alarma";
        case E::Hurt: return "ciervo_dolor";
        case E::Death: return "ciervo_muerte";
        default: return "";
        }
    case CreatureKind::Larva:
        switch (event) {
        case E::Idle: case E::Threat: return "larva_chasquido";
        case E::Alert: return "larva_siseo";
        case E::Attack: case E::Windup: case E::Charge: return "larva_ataque";
        case E::Hurt: return "larva_dolor";
        case E::Death: return "larva_muerte";
        default: return "";
        }
    default: return "";
    }
}

CreatureVoice::CreatureVoice(CreatureKind kind, std::uint64_t seed, const VoiceConfig& cfg) : kind_(kind), cfg_(cfg), rng_(seed) {
    pitch_ = 1 + cfg_.personal * (rng_.unit() * 2 - 1);
    reset();
}

void CreatureVoice::reset() {
    // El primer rato, al azar: una manada recién aparecida no habla a coro.
    wait_ = cfg_.idleMax * rng_.unit();
    busy_ = 0;
    saying_ = VoiceEvent::Idle;
    mode_ = EnemyMode::Idle;
    telegraphing_ = charging_ = false;
}

SoundPlay CreatureVoice::say(VoiceEvent event) {
    SoundPlay out;
    if (busy_ > 0 && event <= saying_) return out;
    out.id = voiceSound(kind_, event);
    if (out.id.empty()) return out;
    out.pitch = pitch_;
    saying_ = event;
    busy_ = lasts(event);
    if (event == VoiceEvent::Idle) out.volume = 0.7;
    if (event == VoiceEvent::Idle && kind_ == CreatureKind::Wolf && rng_.unit() < cfg_.howlChance) {
        out.id = "lobo_aullido";
        out.volume = 1;
        busy_ = 2.6;
    }
    return out;
}

SoundPlay CreatureVoice::tick(double dt, const VoiceInput& in) {
    busy_ = std::max(0.0, busy_ - dt);
    wait_ -= dt;
    const EnemyMode was = mode_;
    const bool startsStrike = in.telegraphing && !telegraphing_, startsCharge = in.charging && !charging_;
    mode_ = in.mode;
    telegraphing_ = in.telegraphing;
    charging_ = in.charging;

    if (startsCharge) return say(VoiceEvent::Charge);
    if (startsStrike) return say(in.strike == 'C' ? VoiceEvent::Windup : VoiceEvent::Attack);

    const bool calm = in.mode == EnemyMode::Idle || in.mode == EnemyMode::Return;
    const bool wasCalm = was == EnemyMode::Idle || was == EnemyMode::Return;
    const bool threat = in.mode == EnemyMode::Alert || in.mode == EnemyMode::Chase || in.mode == EnemyMode::Circle || in.mode == EnemyMode::Recover || in.mode == EnemyMode::Flee;
    if (wasCalm && threat) {
        wait_ = between(rng_, cfg_.threatMin, cfg_.threatMax);
        return say(VoiceEvent::Alert);
    }
    if (calm && !wasCalm) wait_ = between(rng_, cfg_.idleMin, cfg_.idleMax);
    if (wait_ > 0 || !(calm || threat)) return {};
    wait_ = calm ? between(rng_, cfg_.idleMin, cfg_.idleMax) : between(rng_, cfg_.threatMin, cfg_.threatMax);
    return say(calm ? VoiceEvent::Idle : VoiceEvent::Threat);
}

SoundPlay CreatureVoice::hurt(bool staggered) {
    if (staggered) busy_ = 0;
    return say(VoiceEvent::Hurt);
}

SoundPlay CreatureVoice::die() {
    busy_ = 0;
    return say(VoiceEvent::Death);
}

FootKind footFor(CreatureKind kind) {
    switch (kind) {
    case CreatureKind::Boar: return FootKind::HeavyHoof;
    case CreatureKind::Deer: return FootKind::Hoof;
    case CreatureKind::Larva: return FootKind::Claws;
    default: return FootKind::Paw;
    }
}

FootKind footFor(OutfitKind kind) {
    return kind == OutfitKind::Wallbreaker || kind == OutfitKind::Warlord ? FootKind::HeavyBoot : FootKind::Boot;
}

FootSound footSound(FootKind foot, Surface surface) {
    const char* hoof = surface == Surface::Stone || surface == Surface::Wood ? "pezuna_dura" : "pezuna";
    switch (foot) {
    case FootKind::HeavyBoot: return {"bota_pesada", 1, 1, 0.8};
    case FootKind::Paw: return {"pata", 1, 1, 0.45};
    case FootKind::Hoof: return {hoof, 0.75, 1.18, 0.4};
    case FootKind::HeavyHoof: return {hoof, 1, 0.84, 0.55};
    case FootKind::Claws: return {"patitas", 1, 1, 0};
    default: return {};
    }
}

unsigned creatureFootfalls(CreatureKind kind, const CreatureState& before, const CreatureState& now) {
    if (now.fall > 0 || now.run < 0.05) return 0;
    unsigned feet = 0;
    for (int i = 0; i < 4; ++i) {
        // Con las dos fases en el compás de ahora: pasar del trote al galope no inventa pisadas.
        CreatureState then = now;
        then.gait = before.gait;
        then.time = before.time;
        if (lands(creatureStepPhase(kind, then, i), creatureStepPhase(kind, now, i))) feet |= 1u << i;
    }
    return feet;
}

unsigned bossFootfalls(double gaitBefore, double gaitNow, double speed) {
    unsigned feet = 0;
    for (int i = 0; i < 4; ++i) {
        if (lands(bossStepPhase(gaitBefore, speed, i), bossStepPhase(gaitNow, speed, i))) feet |= 1u << i;
    }
    return feet;
}

const char* hitSound(CreatureKind kind) {
    switch (kind) {
    case CreatureKind::Wolf: return "mordisco";
    case CreatureKind::Boar: return "cornada";
    case CreatureKind::Larva: return "mordisco_larva";
    default: return "";
    }
}

const char* hitSound(OutfitKind kind) {
    switch (kind) {
    case OutfitKind::Wallbreaker: return "mazazo";
    case OutfitKind::Javelineer: return "jabalina_clava";
    default: return "corte";
    }
}

HitMaterial bodyMaterial(CreatureKind kind) {
    switch (kind) {
    case CreatureKind::Boar: return HitMaterial::Armour;  // Acorazado
    case CreatureKind::Larva: return HitMaterial::Chitin;
    default: return HitMaterial::Fur;
    }
}

HitMaterial bodyMaterial(OutfitKind kind) { return kind == OutfitKind::Wallbreaker ? HitMaterial::Armour : HitMaterial::Cloth; }

} // namespace forge
