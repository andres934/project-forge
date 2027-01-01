// Cuerpos y animación de las criaturas (23 dic), propios y hechos por código: el lobo, el jabalí y el ciervo llevan encima
// el lugar donde viven, y la larva es la cría de la bestia de la mazmorra (el violeta queda reservado a la anomalía).
// Como en BossRig: huesos rígidos, sus piezas y una función que da la postura; el motor solo las coloca. Se dibuja fuera
// del motor con Core/tools/forge_creature.cpp. En cm, suelo en z = 0, mirando a +X y con +Y a su derecha.
// Medidas y colores PROVISIONALES.
#pragma once

#include "forge/BossRig.h"
#include "forge/Export.h"
#include "forge/LowReach.h"
#include "forge/ModelMesh.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace forge {

enum class CreatureKind { Wolf, Boar, Deer, Larva, Count };
// Por el nombre de la configuración: Lobo, Jabali, Ciervo, Larva. false si no existe.
FORGECORE_API bool parseCreatureKind(const std::string& name, CreatureKind& out);

// Patas: 0 delantera izquierda, 1 delantera derecha, 2 trasera izquierda, 3 trasera derecha.
enum class CreatureBone : std::uint8_t {
    Body, Neck, Head, Jaw, Tail,
    Upper0, Upper1, Upper2, Upper3, Lower0, Lower1, Lower2, Lower3,
    Segment0, Segment1, Segment2, Segment3, Segment4,  // Larva: de la cabeza a la cola
    Count
};
inline constexpr std::size_t kCreatureBones = static_cast<std::size_t>(CreatureBone::Count);

struct CreatureJoint {
    bool used = false;
    CreatureBone parent = CreatureBone::Body;
    RigPoint at;  // En reposo, en el espacio del modelo (no respecto al padre)
};
FORGECORE_API const std::array<CreatureJoint, kCreatureBones>& creatureJoints(CreatureKind kind);  // Cada hueso, tras su padre

enum class CreaturePaint { Fur, Dark, Light, Horn, Bone, Skin, Plate, Groove, Moss, Flower, Eye, Crystal, Glow, Count };
struct CreatureLook {
    const char* name = "";
    unsigned rgb = 0xffffff;  // sRGB
    double roughness = 0.9;
    double glow = 0;
};
FORGECORE_API CreatureLook creatureLook(CreatureKind kind, CreaturePaint paint);

struct CreaturePiece : ModelMesh {  // En el espacio del modelo, en reposo
    CreatureBone bone = CreatureBone::Body;
    CreaturePaint paint = CreaturePaint::Fur;
};
FORGECORE_API std::vector<CreaturePiece> buildCreature(CreatureKind kind);
FORGECORE_API double creatureHalfWidth(CreatureKind kind);  // cm; muerta, descansa sobre el costado
// Hasta dónde llega en reposo, para que el jugador no se meta dentro de su cabeza. La larva, que es baja, no lo necesita.
FORGECORE_API LongBody creatureBody(CreatureKind kind);

// Lo que hace la criatura. Los valores 0–1 los suaviza quien llama.
struct CreatureState {
    double gait = 0;       // Fase del paso, en radianes
    double run = 0;        // 0 quieta, 1 a la carrera
    double time = 0;       // s
    double seed = 0;       // Para que no vayan todas a la vez
    bool gallop = false;   // Delanteras y traseras por parejas; si no, al trote
    double graze = 0;      // Pasta o husmea el suelo
    double stalk = 0;      // Cabeza baja al acechar
    double charge = 0;     // Embistiendo
    double fall = 0;       // Muerta
    double telegraph = 0;  // Aviso del golpe
    char strike = 0;       // 'C' = embestida
    double lunge = 0;      // Mordisco o cornada: 1 al golpear y baja solo
    double hurt = 0;       // Encaja un golpe: 1 al recibirlo y baja solo
    double hurtSide = 0;   // Por dónde entra: -1 por su izquierda, 0 de frente, 1 por su derecha
    double dazed = 0;      // Rota o tambaleándose: cabeza colgando
};
using CreaturePose = std::array<BonePose, kCreatureBones>;
FORGECORE_API CreaturePose creaturePose(CreatureKind kind, const CreatureState& state);
// Fase del paso de una pata (0-3; en la larva, el par de patas de un anillo): se apoya al pasar por un múltiplo de 2π.
FORGECORE_API double creatureStepPhase(CreatureKind kind, const CreatureState& state, int leg);

// Un punto del modelo en reposo, llevado a la postura (para las láminas y los tests).
FORGECORE_API RigPoint creatureToWorld(CreatureKind kind, const CreaturePose& pose, CreatureBone bone, const RigPoint& rest);

} // namespace forge
