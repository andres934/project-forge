// Sensación de fuerza (GDD 2.2): qué efecto, qué sonido y cuánta cámara lleva cada golpe, en los dos sentidos.
// También el catálogo de sonidos propios (los fabrica Tools/Audio/make_sounds.py) y la detección de pisadas.
// Es puro aspecto: no cambia daño, tiempos ni micro-pausa. Cifras PROVISIONALES.
#pragma once

#include "forge/Defense.h"
#include "forge/Effects.h"
#include "forge/Export.h"
#include "forge/Random.h"

#include <map>
#include <string>
#include <vector>

namespace forge {

// ---- Golpes ----

enum class ImpactTier { Light, Medium, Heavy, Finisher };

struct ImpactInput {
    std::string action;      // Id de la acción: decide hacia dónde saltan las chispas
    double impact = 0;       // Impacto de la acción (no del arma): decide el escalón
    bool critical = false;
    bool finisher = false;
    bool brokeGuard = false;
    bool counter = false;
    bool killed = false;
    int chain = 0;           // Golpes seguidos (paso del combo o golpe de la Ráfaga): el tono va subiendo
};

struct SoundPlay {
    std::string id;
    double volume = 1;
    double pitch = 1;
};

// Todo lo que pasa en el fotograma del impacto.
struct ImpactFeel {
    ImpactTier tier = ImpactTier::Light;
    std::vector<std::string> effects;
    std::vector<SoundPlay> sounds;
    double scale = 1;       // De los efectos
    double kick = 0;        // cm que la cámara se va con el golpe
    double fovPunch = 0;    // grados que se cierra el campo de visión
    double flash = 0;       // 0–1: destello blanco del cuerpo golpeado
    double bolt = 0;        // cm que un rayo sigue por detrás del golpeado (0 = sin rayo)
};

struct FeelConfig {
    double mediumImpact = 18;   // Desde aquí el golpe es medio…
    double heavyImpact = 38;    // …y desde aquí, pesado
    double chainPitch = 0.035;  // Cuánto sube el tono por golpe seguido
    double chainPitchMax = 0.28;
};

FORGECORE_API ImpactTier impactTier(const ImpactInput& in, const FeelConfig& cfg = {});
// Golpes del combo Relámpago: dorados, con rayos.
FORGECORE_API bool isLightning(const std::string& action);
FORGECORE_API ImpactFeel impactFeel(const ImpactInput& in, const FeelConfig& cfg = {});
// Los rayos de ese golpe: entran por el puño y salen reach cm por la espalda del enemigo. Se redibujan un par de veces, como a mano.
FORGECORE_API void strikeLightning(FxSystem& fx, const FxVec& at, const FxVec& axis, double reach);

// Hacia dónde va el golpe, en ejes del personaje: x delante, y derecha, z arriba (normalizado).
FORGECORE_API FxVec strikeAxis(const std::string& action);

// Efecto y sonidos que una acción suelta al golpear aunque no toque a nadie (pisotón, onda, giro). Vacío = ninguno.
struct ReleaseFeel {
    std::string groundEffect;  // En el suelo, a los pies
    std::string bodyEffect;    // A la altura del cuerpo
    std::string sound;
    double shake = 0;          // 0–1
};
FORGECORE_API ReleaseFeel releaseFeel(const std::string& action, double charge = 0);
// Silbido del golpe antes de llegar: ligero o pesado.
FORGECORE_API std::string whooshFor(double impact, const FeelConfig& cfg = {});

// Lo que se ve y se oye al defenderse (o no) de un golpe enemigo.
struct DefenseFeel {
    std::string effect;
    std::string sound;
    double kick = 0;
    double hurt = 0;    // 0–1: borde rojo de la pantalla
    double freeze = 0;  // s de micro-pausa extra (solo al recibir un golpe fuerte)
};
// severity: parte de la vida máxima que ha quitado (0–1).
FORGECORE_API DefenseFeel defenseFeel(DefenseResult result, bool guardBroken, double severity);

// ---- Sonidos ----

struct SoundCue {
    std::string id;       // Archivo S_<id>_<n>.wav, n desde 1
    int variants = 1;
    double volume = 1;
    double pitchJitter = 0.05;  // ± al azar en cada reproducción
    double nearRadius = 700;    // cm a volumen completo (la cámara va a unos 4 m del personaje)
    double farRadius = 3000;    // cm hasta dejar de oírse
    int voices = 4;             // Cuántos a la vez
};

FORGECORE_API const std::vector<SoundCue>& soundCatalog();
FORGECORE_API const SoundCue* findSound(const std::string& id);

// Elige la variante sin repetir la anterior y un tono algo distinto cada vez.
class FORGECORE_API SoundPicker {
public:
    explicit SoundPicker(std::uint64_t seed = 1) : rng_(seed) {}
    struct Pick {
        int variant = 1;
        double pitch = 1;
        double volume = 1;
    };
    Pick pick(const SoundCue& cue);

private:
    Random rng_;
    std::map<std::string, int> last_;
};

// ---- Pasos ----

enum class Surface { Grass, Dirt, Stone, Wood };
// Por el nombre del material o de la malla que se pisa; sin pistas, hierba.
FORGECORE_API Surface surfaceFromName(const std::string& name);
FORGECORE_API const char* stepSound(Surface surface);
FORGECORE_API const char* stepEffect(Surface surface);

struct FootfallConfig {
    double lift = 7;         // cm que el pie tiene que subir sobre su punto más bajo para contar como levantado
    double contact = 3.5;    // cm sobre ese punto a los que ya se considera apoyado
    double minGap = 0.14;    // s entre dos pisadas del mismo pie
    double relearn = 12;     // cm/s a los que se olvida el punto más bajo (cuestas, otra animación)
};

// Mira la altura de un pie y dice cuándo se apoya, valga lo que valga la animación.
class FORGECORE_API Footfall {
public:
    // height: altura del tobillo sobre la base del personaje (cm). Devuelve true en el fotograma en que pisa.
    bool tick(double dt, double height, const FootfallConfig& cfg = {});
    void reset() { known_ = false; raised_ = false; since_ = 1; }

private:
    bool known_ = false;
    bool raised_ = false;
    double lowest_ = 0;
    double since_ = 1;
};

} // namespace forge
