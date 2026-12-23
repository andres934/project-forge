#include "forge/GroundFeet.h"

#include <algorithm>
#include <cmath>

namespace forge {

GroundedFoot groundFoot(const RigPoint& ankle, const RigPoint& ball, const GroundSpot& spot, double weight, const GroundFeetConfig& cfg) {
    GroundedFoot out;
    out.ankle = ankle;
    const RigPoint n = spot.normal;
    const double size = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (!spot.found || weight <= 0 || size < 1e-6 || n.z / size < 0.3) return out;
    // Altura del suelo justo bajo la bola: el punto medido puede ser de donde estaba el pie un fotograma antes.
    const double ground = spot.at.z - (n.x * (ball.x - spot.at.x) + n.y * (ball.y - spot.at.y)) / n.z;
    out.rise = std::clamp(ground, -cfg.climbMax, cfg.climbMax) * weight;
    RigPoint arm{ankle.x - ball.x, ankle.y - ball.y, ankle.z - ball.z};
    const double flat = std::hypot(n.x, n.y);
    if (flat > 1e-6) {
        constexpr double kDegrees = 180 / 3.14159265358979323846;
        out.axis = {-n.y / flat, n.x / flat, 0};
        out.degrees = std::min(cfg.tiltMax, std::atan2(flat, n.z) * kDegrees) * weight;
        const double a = out.degrees / kDegrees, c = std::cos(a), s = std::sin(a), along = (out.axis.x * arm.x + out.axis.y * arm.y) * (1 - c);
        arm = {arm.x * c + out.axis.y * arm.z * s + out.axis.x * along, arm.y * c - out.axis.x * arm.z * s + out.axis.y * along,
               arm.z * c + (out.axis.x * arm.y - out.axis.y * arm.x) * s};
    }
    out.ankle = {ball.x + arm.x, ball.y + arm.y, ball.z + out.rise + arm.z};
    return out;
}

double groundHip(const GroundedFoot& left, const GroundedFoot& right, const GroundFeetConfig& cfg) {
    return std::clamp(std::min(left.rise, right.rise), -cfg.hipMax, 0.0);
}

} // namespace forge
