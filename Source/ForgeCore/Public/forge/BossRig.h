// Cuerpo y animaciones de la bestia de la anomalía (hito 14), propias y hechas por código: un esqueleto de huesos, las
// piezas que cuelgan de ellos y una función que da la postura de cada momento a partir del estado del jefe.
// El motor solo coloca cada pieza; así se dibuja y se prueba también fuera de él (Core/tools/forge_boss.cpp).
// Medidas en cm con el suelo en z = 0, mirando hacia +X y con +Y a su derecha. Giros como en Unreal: cabeceo positivo
// sube el morro (y adelanta una pata que cuelga). Aspecto PROVISIONAL hasta el arte del hito 15.
#pragma once

#include "forge/Boss.h"
#include "forge/Export.h"

#include <array>
#include <cstdint>
#include <vector>

namespace forge {

enum class RigBone : std::uint8_t {
    Root, Body, Hips, Neck, Jaw,
    ArmL, ForeL, PawL, ArmR, ForeR, PawR,
    ThighL, ShinL, FootL, ThighR, ShinR, FootR,
    Tail1, Tail2, Tail3,
    ShellL, ShellR, Core,
    Count
};
inline constexpr std::size_t kRigBones = static_cast<std::size_t>(RigBone::Count);

enum class RigShape : std::uint8_t { Cube, Sphere, Cylinder, Cone };
enum class RigPaint : std::uint8_t { Hide, Plate, Claw, Crystal, Core, Eye };

struct RigJoint {
    RigBone parent = RigBone::Root;
    double x = 0, y = 0, z = 0;  // Respecto al padre, en reposo
};

struct RigPart {
    RigBone bone = RigBone::Root;
    RigShape shape = RigShape::Cube;
    RigPaint paint = RigPaint::Hide;
    double x = 0, y = 0, z = 0;
    double sx = 0, sy = 0, sz = 0;
    double pitch = 0, yaw = 0, roll = 0;
};

FORGECORE_API const std::array<RigJoint, kRigBones>& bossJoints();  // Cada hueso va después de su padre
FORGECORE_API const std::vector<RigPart>& bossParts();

struct BonePose {
    double pitch = 0, yaw = 0, roll = 0;
    double x = 0, y = 0, z = 0;  // Se suma a la posición en reposo
    double scale = 1;
};
struct BossPose {
    std::array<BonePose, kRigBones> bones{};
    double glow = 1;  // Brillo del núcleo y los cristales
    BonePose& operator[](RigBone b) { return bones[static_cast<std::size_t>(b)]; }
    const BonePose& operator[](RigBone b) const { return bones[static_cast<std::size_t>(b)]; }
};

struct BossPoseInput {
    BossMode mode = BossMode::Asleep;
    BossAttack attack = BossAttack::None;
    char strikeKind = 'N';
    int strikeIndex = 0;      // En Telegraph, el golpe que prepara; en Follow, el siguiente al que acaba de dar
    double telegraph = 0;     // 0–1
    double modeTime = 0;      // s en el estado actual
    double modeLength = 1;    // s que dura (rugido, salto, ventana de castigo)
    double time = 0;          // s, para la respiración
    double gait = 0;          // Fase del paso, en radianes
    double speed = 0;         // 0 quieta, 1 a la carrera
};
// Fase del paso de una pata (0 delantera izquierda … 3 trasera derecha): se apoya al pasar por un múltiplo de 2π.
FORGECORE_API double bossStepPhase(double gait, double speed, int leg);
FORGECORE_API BossPose bossPose(const BossPoseInput& in);
// Mezcla hacia b (alpha 1 = b).
FORGECORE_API BossPose blendPose(const BossPose& a, const BossPose& b, double alpha);

// Posición de un punto de un hueso en el espacio del cuerpo (para las láminas y los tests).
struct RigPoint {
    double x = 0, y = 0, z = 0;
};
FORGECORE_API RigPoint rigToBody(const BossPose& pose, RigBone bone, const RigPoint& local);

inline constexpr double kBossPawSole = 14;   // De la muñeca a la planta de la garra
inline constexpr double kBossFootSole = 14;  // Del tobillo a la planta del pie

} // namespace forge
