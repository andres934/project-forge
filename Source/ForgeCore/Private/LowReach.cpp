#include "forge/LowReach.h"

#include <algorithm>
#include <cmath>

namespace forge {
namespace {

constexpr double kDegrees = 180.0 / 3.14159265358979323846;

RigPoint sub(const RigPoint& a, const RigPoint& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
RigPoint along(const RigPoint& a, const RigPoint& dir, double t) { return {a.x + dir.x * t, a.y + dir.y * t, a.z + dir.z * t}; }
double dot(const RigPoint& a, const RigPoint& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double length(const RigPoint& a) { return std::sqrt(dot(a, a)); }

} // namespace

LowReach lowReach(double bottom, double top, const LowReachConfig& cfg) {
    LowReach out;
    if (top >= cfg.lowTop || top <= bottom) return out;
    out.aim = std::max(10.0, bottom + (top - bottom) * cfg.aimShare);
    const double lower = std::max(0.0, cfg.usualFist - out.aim);
    out.active = lower > 0;
    out.drop = std::min(cfg.dropMax, lower * cfg.dropShare);
    out.bend = std::min(cfg.bendMax, lower * cfg.bendPerCm);
    return out;
}

double armPitch(const RigPoint& shoulder, const RigPoint& hand, double reach, double aim, double maxDegrees) {
    const RigPoint arm = sub(hand, shoulder);
    const double span = std::hypot(arm.x, arm.z);
    if (span < 1 || arm.x <= 0 || hand.z <= aim) return 0;
    double share = std::clamp((reach - 0.4) / 0.4, 0.0, 1.0);
    share = share * share * (3 - 2 * share);
    const double wanted = std::clamp((hand.z + (aim - hand.z) * share - shoulder.z) / span, -0.97, 0.97);
    return std::clamp((std::asin(wanted) - std::atan2(arm.z, arm.x)) * kDegrees, -maxDegrees, 0.0);
}

RigPoint bentKnee(const RigPoint& hip, const RigPoint& knee, const RigPoint& foot, const RigPoint& newHip) {
    const double thigh = length(sub(knee, hip)), calf = length(sub(foot, knee));
    const RigPoint leg = sub(foot, newHip);
    const double reach = length(leg);
    if (thigh < 1 || calf < 1 || reach < 1) return knee;
    const RigPoint dir{leg.x / reach, leg.y / reach, leg.z / reach};
    // Hacia dónde dobla: la rodilla de ahora respecto a la línea cadera-pie; con la pierna recta, hacia delante.
    const RigPoint old = sub(foot, hip);
    const double t = dot(sub(knee, hip), old) / std::max(1.0, dot(old, old));
    RigPoint side = sub(knee, along(hip, old, t));
    if (length(side) < 0.5) side = {1, 0, 0};
    side = along(side, dir, -dot(side, dir));
    const double size = length(side);
    if (size < 1e-6) return knee;
    const double shut = std::clamp(reach, std::abs(thigh - calf) + 0.01, thigh + calf);
    const double at = (thigh * thigh - calf * calf + shut * shut) / (2 * shut);
    const double out = std::sqrt(std::max(0.0, thigh * thigh - at * at));
    return along(along(newHip, dir, at), side, out / size);
}

} // namespace forge
