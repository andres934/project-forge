// Efectos visuales propios (chispas, ondas, fogonazos, polvo, esquirlas) sin depender del motor: recetas con
// emisores, simulación de partículas y colocación de cada una como un rectángulo. Unreal solo los dibuja
// (AForgeFeel) y Tools/Editor/preview_fx.py los pinta fuera del motor con la misma cuenta.
// Es puro aspecto: nada de esto cambia el daño ni las reglas. Cifras PROVISIONALES.
#pragma once

#include "forge/Export.h"
#include "forge/Random.h"

#include <string>
#include <vector>

namespace forge {

struct FxVec {
    double x = 0, y = 0, z = 0;
};

struct FxColor {
    double r = 1, g = 1, b = 1;
};

// Casillas de la textura (rejilla de 4 x 4 que dibuja Tools/Arte/make_fx_textures.py, en este orden).
enum class FxCell { Glow, Spark, Ring, Star, SmokeA, SmokeB, ShardA, ShardB, Crack, Arc, Speed, Trail, Splash, DustRing, Glint, Ember };
constexpr int kFxGrid = 4;

enum class FxBlend { Add, Alpha };  // Luz que se suma o materia que tapa (polvo, esquirlas)

enum class FxFacing {
    Camera,    // De cara a la cámara
    Velocity,  // Alargada en la dirección en que vuela
    Axis,      // Plana y perpendicular al golpe: la onda que atraviesa al enemigo
    Ground,    // Tumbada en el suelo
    Segment    // Une dos puntos: estela de un puño
};

struct FxRange {
    double min = 0, max = 0;
};

struct FxEmitter {
    FxCell cell = FxCell::Glow;
    FxCell altCell = FxCell::Glow;  // La mitad de las partículas usan esta (variedad); igual que cell = todas iguales
    FxBlend blend = FxBlend::Add;
    FxFacing facing = FxFacing::Camera;
    int count = 1;
    double delay = 0;             // s desde que empieza el efecto
    double spread = 0;            // s: las partículas nacen repartidas en este tiempo
    FxRange life{0.2, 0.2};
    FxRange size{40, 40};         // cm de lado al nacer
    double grow = 1;              // Tamaño final respecto al inicial
    double stretch = 1;           // Largo respecto al ancho (Velocity)
    FxRange speed{0, 0};          // cm/s
    double cone = 180;            // Grados alrededor del eje del golpe (180 = todas direcciones, 90 = plano perpendicular)
    double coneMin = 0;           // Deja hueco el centro del cono
    double lift = 0;              // cm/s hacia arriba, aparte del cono
    double drag = 0;              // 1/s
    double gravity = 0;           // cm/s²
    double radius = 0;            // cm: nacen en una esfera de este radio
    double along = 0;             // cm: desplazadas a lo largo del eje
    double height = 0;            // cm hacia arriba
    double spin = 0;              // grados/s (signo al azar salvo en Ground y Axis)
    bool randomAngle = true;
    double pull = 0;              // cm hacia la cámara, para que el cuerpo golpeado no lo tape
    bool inward = false;          // Nacen en el borde de radius y van hacia el centro (carga)
    FxColor from, to;
    double bright = 1;            // Intensidad (HDR) para que el brillo desborde
    double opacity = 1;
    double fade = 1;              // Exponente del desvanecido (mayor = se apaga antes)
    double erodeFrom = 0, erodeTo = 0;  // La textura se deshace en vez de solo aclararse
};

struct FxLight {
    FxColor color;
    double strength = 0;  // 0 = sin luz; 1 = golpe ligero
    double radius = 300;
    double life = 0.12;
};

struct FxRecipe {
    std::string id;
    std::vector<FxEmitter> emitters;
    FxLight light;
    bool ambient = false;  // De fondo (ceniza): solo usa parte del cupo, para no dejar sin efectos al combate
};
constexpr double kFxAmbientShare = 0.6;

FORGECORE_API const std::vector<FxRecipe>& fxCatalog();
FORGECORE_API const FxRecipe* findFx(const std::string& id);

struct FxParticle {
    FxVec at, velocity, axis, end;  // end: otro extremo (Segment)
    double age = 0;                 // Negativa: aún no ha nacido
    double life = 0.2;
    double size = 40, grow = 1, stretch = 1;
    double drag = 0, gravity = 0, floor = -1e9;
    double angle = 0, spin = 0, pull = 0;
    FxColor from, to;
    double bright = 1, opacity = 1, fade = 1, erodeFrom = 0, erodeTo = 0;
    FxCell cell = FxCell::Glow;
    FxBlend blend = FxBlend::Add;
    FxFacing facing = FxFacing::Camera;
};

// Un rectángulo listo para dibujar: centro y sus dos medios lados.
struct FxQuad {
    FxVec center, right, up;
    FxColor color;       // Ya multiplicado por la intensidad
    double opacity = 1;
    double erosion = 0;
    int cell = 0;
    FxBlend blend = FxBlend::Add;
};

struct FxSpawn {
    FxVec at;
    FxVec axis{1, 0, 0};    // Hacia dónde va el golpe
    double scale = 1;
    double floor = -1e9;    // Altura del suelo: ahí rebotan las esquirlas
    bool tinted = false;    // Sustituye el color (manteniendo blancos los núcleos)
    FxColor tint;
};

class FORGECORE_API FxSystem {
public:
    explicit FxSystem(std::uint64_t seed = 1, int budget = 900) : rng_(seed), budget_(budget) {}

    void spawn(const FxRecipe& recipe, const FxSpawn& where);
    // Tramo de estela entre dos posiciones seguidas del puño o del arma.
    void segment(const FxVec& a, const FxVec& b, double width, double life, const FxColor& color, double bright);
    // Rayo quebrado entre dos puntos: cada vez sale distinto. sway: cm que se aparta de la recta; delay: s hasta que aparece.
    void bolt(const FxVec& a, const FxVec& b, double width, double life, double sway, const FxColor& color, double bright, double delay = 0);
    void tick(double dt);
    void clear() { particles_.clear(); }
    void setBudget(int budget) { budget_ = budget; }

    const std::vector<FxParticle>& particles() const { return particles_; }
    // Rectángulos visibles vistos desde esa cámara, primero los de sumar y después los de tapar.
    void layout(const FxVec& camera, std::vector<FxQuad>& out) const;

private:
    Random rng_;
    int budget_;
    std::vector<FxParticle> particles_;
};

// Colores por contexto: lo tuyo es turquesa y blanco, lo crítico dorado, lo que te hace daño carmesí.
namespace fxcolor {
constexpr FxColor White{1.0, 1.0, 1.0};
constexpr FxColor Flow{0.10, 0.72, 1.0};
constexpr FxColor DeepFlow{0.03, 0.22, 0.95};
constexpr FxColor Gold{1.0, 0.66, 0.14};
constexpr FxColor Volt{1.0, 0.50, 0.05};  // Rayo del combo Relámpago
constexpr FxColor Wind{0.45, 1.0, 0.72};  // Aire del esquive a ras de suelo
constexpr FxColor Ember{1.0, 0.30, 0.05};
constexpr FxColor Hurt{1.0, 0.07, 0.10};
constexpr FxColor DarkHurt{0.45, 0.0, 0.05};
constexpr FxColor Steel{0.72, 0.86, 1.0};
constexpr FxColor Glass{0.45, 0.85, 1.0};
constexpr FxColor Dust{0.42, 0.36, 0.28};
constexpr FxColor Rock{0.20, 0.18, 0.17};
constexpr FxColor Anomaly{0.50, 0.12, 1.0};
} // namespace fxcolor

} // namespace forge
