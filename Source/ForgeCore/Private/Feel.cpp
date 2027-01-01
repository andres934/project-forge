#include "forge/Feel.h"

#include "forge/Combat.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace forge {

ImpactTier impactTier(const ImpactInput& in, const FeelConfig& cfg) {
    if (in.finisher) return ImpactTier::Finisher;
    if (in.impact >= cfg.heavyImpact) return ImpactTier::Heavy;
    return in.impact >= cfg.mediumImpact ? ImpactTier::Medium : ImpactTier::Light;
}

bool isLightning(const std::string& action) { return action.rfind("relampago", 0) == 0; }

ImpactFeel impactFeel(const ImpactInput& in, const FeelConfig& cfg) {
    ImpactFeel f;
    f.tier = impactTier(in, cfg);
    const double weight = std::clamp((in.impact - cfg.heavyImpact) / std::max(1.0, cfg.heavySpan), 0.0, 1.0);
    // Encadenar sube el tono: cada golpe suena un poco más arriba que el anterior y el cuerpo pide el siguiente.
    const double pitch = 1 + std::min(cfg.chainPitchMax, cfg.chainPitch * std::max(0, in.chain));
    switch (f.tier) {
    case ImpactTier::Light:
        f.effects = {"golpe_ligero"};
        f.sounds = {{"golpe_ligero", 0.85, pitch}};
        f.kick = 2.5;
        f.fovPunch = 0;
        f.flash = 0.55;
        break;
    case ImpactTier::Medium:
        f.effects = {"golpe_medio"};
        f.sounds = {{"golpe_medio", 0.95, pitch}};
        f.kick = 5;
        f.fovPunch = 0.8;
        f.flash = 0.75;
        break;
    case ImpactTier::Heavy:
        f.effects = {"golpe_pesado"};
        f.sounds = {{"golpe_pesado", 1.0, 1.0}};
        f.kick = 11 + cfg.heavyKick * weight;
        f.fovPunch = 2.5 + cfg.heavyFov * weight;
        f.scale = 1 + cfg.heavyScale * weight;
        f.flash = 1;
        break;
    case ImpactTier::Finisher:
        f.effects = {"golpe_remate"};
        f.sounds = {{"golpe_remate", 1.0, 1.0}};
        f.kick = 18;
        f.fovPunch = 5;
        f.flash = 1;
        break;
    }
    if (isLightning(in.action) && !in.finisher) {
        // El rayo cambia la forma y el color; lo fuerte que se nota sigue saliendo del impacto.
        const bool heavy = f.tier == ImpactTier::Heavy, light = f.tier == ImpactTier::Light;
        f.effects = {heavy ? "rayo_final" : light ? "rayo_toque" : "rayo_costado"};
        f.sounds.push_back({heavy ? "rayo" : "chispazo", light ? 0.7 : 1.0, heavy ? 1.0 : pitch});
        f.bolt = heavy ? 330 : light ? 45 : 110;
    }
    const bool answer = isAnswer(in.action) && in.counter && !in.finisher;
    if (answer) {
        // La respuesta a un parry o a un esquive perfecto: aire, sin elemento, como el esquive a ras de suelo.
        f.effects = {in.action == "contragolpe_parry" ? "contra_directo" : "contra_gancho"};
        f.sounds.push_back({"contragolpe", 1.0, 1.0});
        f.kick = std::max(f.kick, 12.0);
        f.fovPunch = std::max(f.fovPunch, 3.0);
    }
    // Capas que se suman encima. El remate ya es crítico y dorado: no repite el destello.
    if (in.critical && !in.finisher) {
        f.effects.push_back("critico");
        f.sounds.push_back({"critico", 0.8, pitch});
        f.kick *= 1.25;
        f.fovPunch += 0.7;
        f.flash = 1;
    }
    if (in.counter && !in.finisher) {
        if (!answer) f.effects.push_back("contraataque");
        f.scale = std::max(f.scale, 1.15);
        f.kick *= 1.2;
    }
    if (in.brokeGuard) {
        f.effects.push_back("ruptura");
        f.sounds.push_back({"ruptura", 1.0, 1.0});
        f.kick = std::max(f.kick, 13.0);
        f.fovPunch = std::max(f.fovPunch, 3.5);
        f.flash = 1;
    }
    if (in.killed) {
        f.effects.push_back("muerte_enemigo");
        f.sounds.push_back({"enemigo_cae", 1.0, 1.0});
        f.kick = std::max(f.kick * 1.15, 7.0);
        f.fovPunch = std::max(f.fovPunch, 1.4);
    }
    if (!in.finisher) f.kick = std::min(f.kick, cfg.kickMax);
    // De qué es: suena siempre, más cuanto más fuerte; los trozos saltan desde los golpes medios o si es duro.
    const bool hard = in.material == HitMaterial::Armour || in.material == HitMaterial::Chitin || in.material == HitMaterial::Wood;
    const double loud = f.tier == ImpactTier::Light ? 0.55 : f.tier == ImpactTier::Medium ? 0.8 : 1.0;
    f.sounds.push_back({materialSound(in.material), loud * (in.burst ? 0.6 : 1.0), 1.0});
    if (!in.burst && (hard || f.tier != ImpactTier::Light)) f.effects.push_back(materialEffect(in.material));
    return f;
}

const char* materialSound(HitMaterial m) {
    switch (m) {
    case HitMaterial::Fur: return "toca_pelo";
    case HitMaterial::Armour: return "toca_placa";
    case HitMaterial::Chitin: return "toca_quitina";
    case HitMaterial::Wood: return "toca_madera";
    default: return "toca_tela";
    }
}

const char* materialEffect(HitMaterial m) {
    switch (m) {
    case HitMaterial::Fur: return "trozos_pelo";
    case HitMaterial::Armour: return "trozos_placa";
    case HitMaterial::Chitin: return "trozos_quitina";
    case HitMaterial::Wood: return "trozos_madera";
    default: return "trozos_tela";
    }
}

void CameraShake::hit(double strength, double side, double up) {
    if (strength <= strength_) return;
    const double l = std::hypot(side, up);
    side_ = l > 1e-6 ? side / l : 0;
    up_ = l > 1e-6 ? up / l : 1;
    strength_ = std::min(strength, 2.0);
    phase_ = 0;
    from_ = now_;
    blend_ = 1;
}

ShakeOffset CameraShake::tick(double dt, bool held, const ShakeConfig& cfg) {
    if (strength_ <= 0) return now_ = {};
    const double step = std::max(0.0, dt) * (held ? cfg.heldPace : 1.0);
    strength_ *= std::exp(-step * cfg.decay);
    if (strength_ < 0.01) {
        strength_ = 0;
        return now_ = {};
    }
    // Más lenta según se apaga: lo último es un balanceo, no un zumbido.
    phase_ += step * 2 * 3.14159265358979 * cfg.frequency * (0.55 + 0.45 * std::min(1.0, strength_));
    blend_ *= std::exp(-std::max(0.0, dt) * 30);
    const double amount = strength_ * strength_ * cfg.distance, main = std::sin(phase_), cross = 0.35 * std::sin(phase_ * 0.73 + 0.0);
    now_ = {(side_ * main - up_ * cross) * amount + from_.side * blend_, (up_ * main + side_ * cross) * amount + from_.up * blend_,
            strength_ * strength_ * cfg.roll * std::sin(phase_ * 0.61) * (side_ < 0 ? -1 : 1) + from_.roll * blend_};
    return now_;
}

double hitShudder(double t, double seconds, double centimeters) {
    if (t < 0 || seconds <= 0 || t >= seconds) return 0;
    const double left = 1 - t / seconds;
    return centimeters * left * std::cos(t * 2 * 3.14159265358979 * 24);
}

void strikeLightning(FxSystem& fx, const FxVec& at, const FxVec& axis, double reach) {
    if (reach <= 0) return;
    const auto along = [&](double cm, double side, double up) {
        return FxVec{at.x + axis.x * cm - axis.y * side, at.y + axis.y * cm + axis.x * side, at.z + axis.z * cm + up};
    };
    const double back = -30 - reach * 0.25;
    const bool big = reach > 200;
    const int redraws = big ? 5 : 2, forks = big ? 6 : reach > 80 ? 4 : 3;
    // La cámara va detrás: lo que sale recto se ve casi de punta, así que son las ramas hacia los lados las que dibujan el rayo.
    const double fork = 60 + reach * 0.55, thick = 15 + reach * 0.075;
    for (int i = 0; i < redraws; ++i) {
        const double fade = 1 - 0.14 * i, delay = i * 0.045;
        fx.bolt(along(back, 0, 0), along(reach, 0, 0), thick * 1.3 * fade, 0.09, 5 + reach * 0.06, fxcolor::Volt, 3, delay);
        for (int k = 0; k < forks; ++k) {
            const double turn = (k + 0.37 * i) * 6.2832 / forks + 0.5 * std::sin(k * 2.3 + i), far = fork * (0.7 + 0.3 * std::sin(k * 4.1 + i * 1.7)) * fade;
            fx.bolt(along(0, 0, 0), along(far * 0.3, std::cos(turn) * far, std::sin(turn) * far * 0.85), thick * fade, 0.085, 5 + fork * 0.11, fxcolor::Volt, 2.6, delay + 0.008 * k);
        }
    }
}

FxVec strikeAxis(const std::string& a) {
    FxVec v{1, 0, 0};
    if (a == "directo_al_cuerpo") v = {1, 0, -0.18};
    else if (a == "gancho") v = {0.55, 0.85, 0.05};           // Gancho de izquierda: cruza hacia la derecha
    else if (a == "directo_diagonal") v = {1, 0, 0.55};
    else if (a == "relampago_costado") v = {0.6, -0.8, 0};     // Gancho de derecha: cruza hacia la izquierda
    else if (a == "uppercut_contraataque") v = {0.45, 0, 1};
    else if (a == "contragolpe_parry") v = {1, 0, -0.12};
    else if (a == "hacha_invertida") v = {0.3, 0, 1};
    else if (a == "rueda_de_torsion") v = {0.6, 0.8, 0.1};
    else if (a == "remate_marcial_suelo") v = {0.4, 0, 1};
    const double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return {v.x / l, v.y / l, v.z / l};
}

ReleaseFeel releaseFeel(const std::string& a, double charge) {
    if (a == "punetazo_cargado") return {"pisoton", "", "pisoton", 0.25 + 0.35 * std::clamp(charge, 0.0, 1.0)};
    if (a == "uppercut_contraataque") return {"ras_salida", "", "", 0.15};
    if (a == "rueda_de_torsion") return {"", "torsion", "torsion", 0.15};
    if (a == "hacha_invertida") return {"", "hacha", "torsion", 0.15};
    if (a == "doble_palma") return {"", "palma", "palma", 0.3};
    if (a == "golpe_al_aire") return {"", "onda_lanzar", "onda_lanzar", 0.12};
    if (a == "mil_direcciones") return {"", "mil_direcciones", "onda_lanzar", 0.3};
    if (a == "remate_marcial_suelo") return {"suelo_roto", "", "suelo_roto", 1.0};
    if (a == "rafaga_remate") return {"pisoton", "", "pisoton", 0.4};
    return {};
}

std::string whooshFor(double impact, const FeelConfig& cfg) { return impact >= cfg.heavyImpact - 8 ? "aire_pesado" : "aire_ligero"; }

DefenseFeel defenseFeel(DefenseResult result, bool guardBroken, double severity) {
    const double s = std::clamp(severity, 0.0, 1.0);
    if (guardBroken) return {"guardia_rota", "guardia_rota", 12, std::min(1.0, 0.35 + s * 2), 0.06};
    switch (result) {
    case DefenseResult::Hit: {
        const bool heavy = s >= 0.15;  // Un sexto de la vida de un golpe ya es para asustarse
        return {heavy ? "recibido_pesado" : "recibido_ligero", heavy ? "recibido_pesado" : "recibido_ligero",
                heavy ? 14.0 : 6.0, std::min(1.0, 0.35 + s * 2.2), heavy ? 0.05 : 0.0};
    }
    case DefenseResult::Blocked: return {"bloqueo", "bloqueo", 4, s > 0 ? 0.15 : 0, 0};
    case DefenseResult::PerfectBlock: return {"bloqueo_perfecto", "bloqueo_perfecto", 5, 0, 0};
    case DefenseResult::Parried: return {"parry", "parry", 7, 0, 0};
    case DefenseResult::PerfectDodge: return {"esquiva_perfecta", "esquiva_perfecta", 0, 0, 0};
    default: return {};
    }
}

const std::vector<SoundCue>& soundCatalog() {
    // id, variantes, volumen, ±tono, cerca, lejos, voces a la vez
    static const std::vector<SoundCue> cues = {
        // Golpes
        {"golpe_ligero", 5, 0.80, 0.05, 900, 3500, 5},
        {"golpe_medio", 4, 0.90, 0.05, 900, 4000, 4},
        {"golpe_pesado", 3, 1.00, 0.04, 1000, 5000, 3},
        {"golpe_remate", 2, 1.00, 0.02, 1200, 6000, 2},
        {"chispazo", 5, 0.50, 0.08, 900, 3500, 5},
        {"rayo", 3, 0.95, 0.03, 1200, 6000, 2},
        {"contragolpe", 2, 0.95, 0.03, 1200, 5000, 2},
        {"critico", 3, 0.55, 0.04, 900, 3500, 3},
        {"ruptura", 2, 0.85, 0.03, 1200, 5000, 2},
        {"enemigo_cae", 3, 0.60, 0.06, 800, 3000, 3},
        // Tus acciones
        {"aire_ligero", 5, 0.45, 0.08, 800, 2000, 4},
        {"aire_pesado", 3, 0.60, 0.06, 800, 2500, 3},
        {"carga", 1, 0.45, 0.00, 800, 2000, 1},
        {"carga_lista", 1, 0.60, 0.02, 800, 2500, 1},
        {"pisoton", 2, 0.85, 0.05, 1000, 4500, 2},
        {"suelo_roto", 1, 1.00, 0.03, 1200, 6000, 1},
        {"torsion", 2, 0.75, 0.04, 900, 3500, 2},
        {"palma", 1, 0.90, 0.03, 1000, 4500, 1},
        {"onda_lanzar", 3, 0.65, 0.05, 900, 3500, 3},
        {"onda_choque", 3, 0.75, 0.06, 900, 4000, 3},
        {"embestida", 2, 0.70, 0.05, 900, 3000, 2},
        {"postura", 1, 0.45, 0.02, 800, 2000, 1},
        {"definitiva", 1, 0.90, 0.00, 1500, 6000, 1},
        // Defensa
        {"esquiva", 3, 0.50, 0.06, 800, 2000, 2},
        {"deslizar", 3, 0.50, 0.06, 800, 2200, 2},
        {"esquiva_perfecta", 1, 0.75, 0.02, 1000, 3000, 1},
        {"bloqueo", 4, 0.75, 0.06, 900, 3500, 3},
        {"bloqueo_perfecto", 2, 0.85, 0.03, 1000, 4000, 2},
        {"parry", 2, 0.95, 0.03, 1200, 5000, 2},
        {"guardia_rota", 1, 0.95, 0.02, 1000, 4500, 1},
        {"recibido_ligero", 3, 0.80, 0.06, 900, 3500, 3},
        {"recibido_pesado", 3, 1.00, 0.04, 1000, 4500, 2},
        // Enemigos
        {"enemigo_aire", 4, 0.50, 0.08, 500, 2200, 4},
        {"enemigo_aire_pesado", 2, 0.65, 0.06, 600, 2800, 2},
        {"enemigo_suelo", 2, 0.95, 0.05, 900, 5000, 2},
        {"aviso_imparable", 1, 0.65, 0.00, 900, 3500, 2},
        {"jefe_rugido", 2, 1.00, 0.03, 1800, 9000, 1},
        {"jefe_paso", 3, 0.70, 0.06, 900, 5000, 12},  // Al galope son unas 18 pisadas por segundo
        {"jefe_caida", 1, 1.00, 0.03, 1500, 8000, 1},
        {"jefe_furia", 2, 0.95, 0.03, 1500, 7000, 1},
        // Voces de los animales
        {"lobo_aullido", 2, 0.70, 0.04, 1500, 9000, 2},
        {"lobo_grunido", 3, 0.60, 0.06, 600, 2600, 3},
        {"lobo_ladrido", 3, 0.75, 0.06, 900, 4500, 3},
        {"lobo_ataque", 3, 0.75, 0.05, 700, 3000, 3},
        {"lobo_dolor", 3, 0.60, 0.06, 700, 3000, 3},
        {"lobo_muerte", 2, 0.70, 0.04, 800, 3500, 2},
        {"jabali_grunido", 4, 0.55, 0.07, 600, 2600, 3},
        {"jabali_bufido", 3, 0.75, 0.05, 800, 3500, 3},
        {"jabali_furia", 2, 0.95, 0.03, 1100, 5000, 2},
        {"jabali_carga", 2, 0.95, 0.04, 1200, 5500, 2},
        {"jabali_dolor", 3, 0.65, 0.05, 800, 3500, 2},
        {"jabali_muerte", 2, 0.75, 0.03, 900, 4000, 2},
        {"ciervo_balido", 3, 0.45, 0.06, 700, 3200, 2},
        {"ciervo_alarma", 3, 0.75, 0.05, 1000, 5000, 3},
        {"ciervo_dolor", 2, 0.60, 0.05, 800, 3500, 2},
        {"ciervo_muerte", 2, 0.65, 0.03, 800, 3500, 2},
        {"larva_chasquido", 4, 0.35, 0.10, 450, 1800, 4},
        {"larva_siseo", 3, 0.45, 0.08, 600, 2500, 4},
        {"larva_ataque", 3, 0.50, 0.08, 600, 2500, 4},
        {"larva_dolor", 3, 0.45, 0.09, 600, 2500, 4},
        {"larva_muerte", 2, 0.50, 0.08, 700, 2800, 4},
        // De qué está hecho lo que golpeas (encima del golpe)
        {"toca_tela", 3, 0.40, 0.08, 800, 3000, 4},
        {"toca_pelo", 3, 0.45, 0.08, 800, 3000, 4},
        {"toca_placa", 4, 0.55, 0.07, 900, 3800, 4},
        {"toca_quitina", 3, 0.50, 0.08, 900, 3400, 4},
        {"toca_madera", 3, 0.50, 0.07, 900, 3400, 4},
        // Lo que se oye cuando te alcanzan
        {"corte", 3, 0.65, 0.06, 900, 3000, 2},
        {"mazazo", 2, 0.90, 0.04, 1000, 4500, 2},
        {"jabalina_clava", 2, 0.75, 0.05, 900, 3500, 2},
        {"mordisco", 3, 0.75, 0.06, 900, 3000, 3},
        {"cornada", 2, 0.95, 0.04, 1000, 4500, 2},
        {"mordisco_larva", 3, 0.60, 0.08, 800, 2500, 3},
        {"zarpazo", 2, 0.90, 0.04, 1000, 4500, 2},
        // Pasos
        {"paso_hierba", 6, 0.34, 0.07, 600, 1800, 12},
        {"paso_tierra", 6, 0.38, 0.07, 600, 1800, 12},
        {"paso_piedra", 6, 0.40, 0.06, 600, 2200, 12},
        {"paso_madera", 5, 0.40, 0.06, 600, 2000, 6},
        {"pata", 5, 0.30, 0.08, 600, 1800, 8},
        {"pezuna", 5, 0.45, 0.07, 700, 2400, 8},
        {"pezuna_dura", 5, 0.45, 0.07, 700, 2800, 8},
        {"bota_pesada", 4, 0.55, 0.06, 700, 2600, 4},
        {"patitas", 6, 0.22, 0.12, 400, 1400, 10},
        {"salto", 2, 0.35, 0.06, 600, 1500, 1},
        {"aterrizaje", 3, 0.60, 0.06, 700, 2500, 2},
        // Pueblo (los volúmenes se bajan juntos con AmbienceVolume de ForgeSoundSpot)
        {"yunque_golpe", 4, 0.42, 0.04, 500, 3200, 2},
        {"sierra", 4, 0.30, 0.05, 400, 2200, 2},
        {"fuego", 3, 0.20, 0.04, 250, 1200, 3},
        {"gallina", 5, 0.24, 0.08, 300, 1700, 2},
        {"taberna_murmullo", 3, 0.16, 0.03, 400, 1700, 3},
        {"taberna_crujido", 3, 0.20, 0.08, 300, 1300, 1},
        {"campana", 1, 0.50, 0.00, 2500, 16000, 1},
    };
    return cues;
}

const SoundCue* findSound(const std::string& id) {
    for (const SoundCue& c : soundCatalog()) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

SoundPicker::Pick SoundPicker::pick(const SoundCue& cue) {
    Pick p;
    int& last = last_[cue.id];
    if (cue.variants > 1) {
        // Entre las demás: nunca dos veces seguidas la misma.
        p.variant = last == 0 ? rng_.range(1, cue.variants) : rng_.range(1, cue.variants - 1);
        if (last != 0 && p.variant >= last) ++p.variant;
    }
    last = p.variant;
    p.pitch = 1 + cue.pitchJitter * (rng_.unit() * 2 - 1);
    p.volume = cue.volume * (0.92 + 0.08 * rng_.unit());
    return p;
}

Surface surfaceFromName(const std::string& name) {
    std::string n;
    for (const char c : name) n.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    auto has = [&n](std::initializer_list<const char*> words) {
        return std::any_of(words.begin(), words.end(), [&n](const char* w) { return n.find(w) != std::string::npos; });
    };
    if (has({"wood", "madera", "plank", "tablon", "timber", "tronco"})) return Surface::Wood;
    if (has({"piedra", "stone", "rock", "roca", "cliff", "boulder", "mazmorra", "cantera", "montana", "veta", "brick"})) return Surface::Stone;
    if (has({"tierra", "dirt", "mud", "path", "sand"})) return Surface::Dirt;
    return Surface::Grass;
}

const char* stepSound(Surface s) {
    switch (s) {
    case Surface::Dirt: return "paso_tierra";
    case Surface::Stone: return "paso_piedra";
    case Surface::Wood: return "paso_madera";
    default: return "paso_hierba";
    }
}

const char* stepEffect(Surface s) {
    switch (s) {
    case Surface::Dirt: return "paso_polvo";
    case Surface::Grass: return "paso_hierba";
    default: return "paso_piedra";
    }
}

bool Footfall::tick(double dt, double height, const FootfallConfig& cfg) {
    since_ += dt;
    if (!known_) {
        known_ = true;
        lowest_ = height;
        return false;
    }
    lowest_ = std::min(height, lowest_ + cfg.relearn * dt);
    if (!raised_) {
        raised_ = height > lowest_ + cfg.lift;
        return false;
    }
    if (height > lowest_ + cfg.contact) return false;
    raised_ = false;
    if (since_ < cfg.minGap) return false;
    since_ = 0;
    return true;
}

} // namespace forge
