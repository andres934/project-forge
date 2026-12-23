// Giro y desplazamiento de un hueso con los ejes de FRotationMatrix de Unreal. Interno del núcleo.
#pragma once

#include "forge/BossRig.h"

#include <cmath>

namespace forge {

// v, relativo al hueso, pasa al espacio de su padre. joint es la posición de reposo del hueso en ese espacio.
inline RigPoint toParent(const BonePose& b, const RigPoint& joint, const RigPoint& v) {
    constexpr double kDeg = 57.295779513082320876;
    const double sp = std::sin(b.pitch / kDeg), cp = std::cos(b.pitch / kDeg);
    const double sy = std::sin(b.yaw / kDeg), cy = std::cos(b.yaw / kDeg);
    const double sr = std::sin(b.roll / kDeg), cr = std::cos(b.roll / kDeg);
    const double x = v.x * b.scale, y = v.y * b.scale, z = v.z * b.scale;
    return {x * cp * cy + y * (sr * sp * cy - cr * sy) - z * (cr * sp * cy + sr * sy) + joint.x + b.x,
            x * cp * sy + y * (sr * sp * sy + cr * cy) + z * (cy * sr - cr * sp * sy) + joint.y + b.y,
            x * sp - y * sr * cp + z * cr * cp + joint.z + b.z};
}

} // namespace forge
