#include "forge/LowReach.h"

#include <algorithm>
#include <cmath>

namespace forge {
namespace {

RigPoint sub(const RigPoint& a, const RigPoint& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
RigPoint along(const RigPoint& a, const RigPoint& dir, double t) { return {a.x + dir.x * t, a.y + dir.y * t, a.z + dir.z * t}; }
double dot(const RigPoint& a, const RigPoint& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double length(const RigPoint& a) { return std::sqrt(dot(a, a)); }

} // namespace

LowReach lowReach(double bottom, double top, const LowReachConfig& cfg, double aimAt) {
    LowReach out;
    if (top <= bottom) return out;
    const bool tall = top - bottom >= cfg.lowTop;
    if (tall ? bottom >= -1 : top >= cfg.lowTop && cfg.upMax <= 0) return out;
    // Nunca por debajo de 10 cm sobre el suelo que pisa el enemigo; a uno alto se le da donde siempre, tan abajo como esté.
    out.aim = tall ? cfg.usualFist + bottom : std::max(std::min(0.0, bottom) + 10, bottom + (aimAt != 0 ? aimAt : (top - bottom) * cfg.aimShare));
    out.aim = std::min(out.aim, cfg.usualFist + std::max(0.0, cfg.upMax));
    const double lower = std::max(0.0, cfg.usualFist - out.aim), down = std::clamp(-bottom / std::max(1.0, cfg.downFull), 0.0, 1.0);
    out.lower = tall ? lower : 0;
    out.active = !tall || lower > 0;
    const double body = std::max(0.0, lower - cfg.armShare);
    out.drop = std::min(cfg.dropMax, body * cfg.dropShare);
    out.bend = std::min(cfg.bendMax + cfg.downBend * down, body * cfg.bendPerCm);
    out.shift = out.drop * cfg.shiftShare;
    out.hipMin = cfg.hipMin - cfg.downHip * down + (cfg.dropMax - out.drop) * cfg.hipShare;
    // Si el cuerpo apenas baja, el talón se queda como en la animación.
    out.ankleAngle = cfg.ankleAngle * std::min(1.0, out.drop / 10);
    return out;
}

double lowCloser(double bottom, double top, const LowReachConfig& cfg) {
    if (top <= bottom || top - bottom >= cfg.lowTop) return 0;
    return std::clamp(-bottom * cfg.downClose, 0.0, std::max(0.0, cfg.downCloseMax));
}

double handAim(const LowReach& low, double hand) { return low.lower > 0 ? hand - low.lower : low.aim; }

double bodyOverhang(const LongBody& body, double x, double y, double usual) {
    if (!body.active()) return 0;
    const double inside = std::clamp(x, -std::max(0.0, body.tail - body.half), std::max(0.0, body.nose - body.half));
    return std::max(0.0, std::hypot(x, y) - (std::hypot(x - inside, y) - body.half) - usual);
}

LongBody tiltedBody(const LongBody& body, double degrees) {
    if (!body.active()) return body;
    const double angle = std::clamp(degrees, -60.0, 60.0) * 3.14159265358979 / 180, c = std::cos(angle), s = std::sin(angle);
    LongBody out = body;
    // Gira sobre el suelo, bajo su centro. El morro nunca queda más atrás que el pecho.
    out.nose = std::max(body.half, body.nose * c - body.headZ * s);
    out.headZ = body.headZ * c + body.nose * s;
    out.tail = std::max(body.half, body.tail * c + body.flankZ * s);
    out.flankZ = body.flankZ * c;
    return out;
}

double bodyAim(const LongBody& body, double x, double y) {
    const double facing = x / std::max(1.0, std::hypot(x, y));
    double share = std::clamp((facing - 0.35) / 0.45, 0.0, 1.0);
    share = share * share * (3 - 2 * share);
    return body.flankZ + (body.headZ - body.flankZ) * share;
}

double hipDrop(const LowReach& low, double hip) { return std::clamp(hip - low.hipMin, 0.0, std::max(0.0, low.drop)); }

RigPoint lowHand(const RigPoint& shoulder, const RigPoint& hand, double reach, double reachX, double aim, double armLength) {
    double share = std::clamp((reach - 0.4) / 0.4, 0.0, 1.0);
    share = share * share * (3 - 2 * share);
    if (share <= 0 || armLength < 1) return hand;
    // Con el hombro más alto que lo que da el brazo, la altura manda y se llega hasta donde se pueda hacia delante.
    const double longest = armLength * 0.985;
    const double dz = std::clamp(aim - shoulder.z, -longest * 0.95, longest * 0.95);
    const double flat = std::sqrt(longest * longest - dz * dz);
    double dx = std::max(1.0, reachX - shoulder.x), dy = hand.y - shoulder.y;
    const double size = std::hypot(dx, dy);
    if (size > flat) {
        dx *= flat / size;
        dy *= flat / size;
    }
    const RigPoint goal{shoulder.x + dx, shoulder.y + dy, shoulder.z + dz};
    return along(hand, sub(goal, hand), share);
}

RigPoint bentJoint(const RigPoint& root, const RigPoint& joint, const RigPoint& end, const RigPoint& newRoot, const RigPoint& newEnd) {
    const double upper = length(sub(joint, root)), lower = length(sub(end, joint));
    const RigPoint limb = sub(newEnd, newRoot);
    const double reach = length(limb);
    if (upper < 1 || lower < 1 || reach < 1) return joint;
    const RigPoint dir{limb.x / reach, limb.y / reach, limb.z / reach};
    // Hacia dónde dobla: la articulación de ahora respecto a la línea entre extremos; recta, hacia delante.
    const RigPoint old = sub(end, root);
    const double t = dot(sub(joint, root), old) / std::max(1.0, dot(old, old));
    RigPoint side = sub(joint, along(root, old, t));
    if (length(side) < 0.5) side = {1, 0, 0};
    side = along(side, dir, -dot(side, dir));
    const double size = length(side);
    if (size < 1e-6) return joint;
    const double shut = std::clamp(reach, std::abs(upper - lower) + 0.01, upper + lower);
    const double at = (upper * upper - lower * lower + shut * shut) / (2 * shut);
    const double out = std::sqrt(std::max(0.0, upper * upper - at * at));
    return along(along(newRoot, dir, at), side, out / size);
}


FootLift footLift(const RigPoint& hip, const RigPoint& knee, const RigPoint& ankle, const RigPoint& ball, const RigPoint& newHip, double minAngle) {
    FootLift out;
    out.ankle = ankle;
    const RigPoint foot = sub(ankle, ball);
    const double flat = std::hypot(foot.x, foot.y);
    if (flat < 0.5) return out;
    out.axis = {foot.y / flat, -foot.x / flat, 0};  // El giro positivo sube el tobillo sobre la bola
    const auto turned = [&](double degrees) {
        const double a = degrees * 3.14159265358979323846 / 180, along0 = flat * std::cos(a) - foot.z * std::sin(a);
        return RigPoint{ball.x + foot.x / flat * along0, ball.y + foot.y / flat * along0, ball.z + flat * std::sin(a) + foot.z * std::cos(a)};
    };
    const auto angle = [&](const RigPoint& at) {
        const RigPoint shin = sub(bentJoint(hip, knee, ankle, newHip, at), at), toe = sub(ball, at);
        return std::acos(std::clamp(dot(shin, toe) / std::max(1e-6, length(shin) * length(toe)), -1.0, 1.0)) * 180 / 3.14159265358979323846;
    };
    if (angle(ankle) >= minAngle) return out;
    double low = 0, high = 70;
    for (int i = 0; i < 12; ++i) {
        const double half = (low + high) / 2;
        (angle(turned(half)) < minAngle ? low : high) = half;
    }
    out.degrees = high;
    out.ankle = turned(high);
    return out;
}

} // namespace forge
