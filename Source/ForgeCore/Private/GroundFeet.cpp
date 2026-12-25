#include "forge/GroundFeet.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {
// Altura del plano medido en la vertical de (x, y).
double heightAt(const GroundSpot& spot, double x, double y) {
    return spot.at.z - (spot.normal.x * (x - spot.at.x) + spot.normal.y * (y - spot.at.y)) / spot.normal.z;
}
constexpr double kToDegrees = 180 / 3.14159265358979323846;

// Giro alrededor de un eje horizontal que pasa por el origen.
RigPoint turned(const RigPoint& p, const RigPoint& axis, double degrees) {
    const double a = degrees / kToDegrees, c = std::cos(a), s = std::sin(a), along = (axis.x * p.x + axis.y * p.y) * (1 - c);
    return {p.x * c + axis.y * p.z * s + axis.x * along, p.y * c - axis.x * p.z * s + axis.y * along, p.z * c + (axis.x * p.y - axis.y * p.x) * s};
}
} // namespace

GroundLean leanOnGround(const RigPoint& normal, double weight, double most) {
    GroundLean out;
    const double flat = std::hypot(normal.x, normal.y);
    if (flat < 1e-6 || normal.z <= 0 || weight <= 0) return out;
    out.axis = {-normal.y / flat, normal.x / flat, 0};
    out.degrees = std::min(most, std::atan2(flat, normal.z) * kToDegrees) * std::min(1.0, weight);
    return out;
}

GroundSpot seenFrom(const GroundLean& lean, const GroundSpot& spot) {
    return {spot.found, turned(spot.at, lean.axis, -lean.degrees), turned(spot.normal, lean.axis, -lean.degrees)};
}

GroundSpot followGround(const GroundSpot& before, const GroundSpot& now, double step) {
    if (!now.found || !before.found || before.normal.z < 0.1) return now;
    const double k = std::clamp(step, 0.0, 1.0);
    const auto mix = [&](double a, double b) { return a + (b - a) * k; };
    GroundSpot out = now;
    out.at.z = mix(heightAt(before, now.at.x, now.at.y), now.at.z);
    out.normal = {mix(before.normal.x, now.normal.x), mix(before.normal.y, now.normal.y), mix(before.normal.z, now.normal.z)};
    return out;
}

double toeBend(const RigPoint& ball, const RigPoint& tip, const GroundFeetConfig& cfg) {
    const double ahead = std::hypot(tip.x - ball.x, tip.y - ball.y), drop = tip.z - ball.z, size = std::hypot(ahead, drop);
    if (size < 1e-6) return 0;
    const double floor = std::asin(std::clamp(-std::max(ball.z, cfg.soleHeight) / size, -1.0, 1.0));
    return std::max(0.0, floor - std::atan2(drop, ahead)) * 180 / 3.14159265358979323846;
}

GroundedFoot groundFoot(const RigPoint& ankle, const RigPoint& ball, const RigPoint& heel, const GroundSpot& spot, double weight,
                        const GroundFeetConfig& cfg) {
    GroundedFoot out;
    out.ankle = ankle;
    const RigPoint n = spot.normal;
    const double size = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (!spot.found || weight <= 0 || size < 1e-6 || n.z / size < 0.3) return out;
    // Un pie en alto (patada) no copia el suelo que tiene debajo.
    const double up = std::clamp((ball.z - cfg.liftFrom) / std::max(1e-6, cfg.liftTo - cfg.liftFrom), 0.0, 1.0);
    weight *= 1 - up * up * (3 - 2 * up);
    // Altura del suelo justo bajo la bola: el punto medido puede ser de donde estaba el pie un fotograma antes.
    out.rise = (std::clamp(heightAt(spot, ball.x, ball.y), -cfg.climbMax, cfg.climbMax) + std::max({0.0, cfg.soleHeight - ball.z, -heel.z})) * weight;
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

double hipReach(const RigPoint& hip, const RigPoint& ankle, double leg) {
    const double flat = std::hypot(ankle.x - hip.x, ankle.y - hip.y);
    if (flat >= leg) return 0;  // Ni bajando llega
    return std::min(0.0, ankle.z + std::sqrt(leg * leg - flat * flat) - hip.z);
}

} // namespace forge
