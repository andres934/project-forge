#include "forge/GuardFit.h"

#include "forge/ArmourModel.h"
#include "forge/LowReach.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {
constexpr double kPi = 3.14159265358979323846;

RigPoint add(const RigPoint& a, const RigPoint& b, double t = 1) { return {a.x + b.x * t, a.y + b.y * t, a.z + b.z * t}; }
RigPoint sub(const RigPoint& a, const RigPoint& b) { return add(a, b, -1); }
RigPoint cross(const RigPoint& a, const RigPoint& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double dot(const RigPoint& a, const RigPoint& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double length(const RigPoint& a) { return std::sqrt(dot(a, a)); }

// v girado con el giro más corto que lleva from a to.
RigPoint turned(const RigPoint& v, const RigPoint& from, const RigPoint& to) {
    const double size = length(from) * length(to);
    if (size < 1e-6) return v;
    const RigPoint axis = cross(from, to);
    const double c = dot(from, to) / size;
    if (c < -0.9999) return v;
    const RigPoint k{axis.x / size, axis.y / size, axis.z / size};
    return add(add({v.x * c, v.y * c, v.z * c}, cross(k, v)), k, dot(k, v) / (1 + c));
}

void cover(HeadShape& head, double x, double y, double z) {
    const int row = static_cast<int>(std::lround((z - HeadShape::kBottom) / HeadShape::kStep));
    if (row < 0 || row >= HeadShape::kRows) return;
    const double turn = std::atan2(y, x - HeadShape::kAxis) / (2 * kPi) * HeadShape::kAround;
    const int col = (static_cast<int>(std::lround(turn)) + HeadShape::kAround) % HeadShape::kAround;
    double& cell = head.reach[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)];
    cell = std::max(cell, std::hypot(x - HeadShape::kAxis, y));
}

bool hasThumb(const GuardArm& arm) { return arm.thumb.z > 0; }

// El brazo con el codo y la muñeca en otro sitio. La mano sigue al antebrazo con los dos giros que hace el motor: el del brazo
// y el del codo.
GuardArm placed(const GuardArm& arm, const RigPoint& elbow, const RigPoint& wrist) {
    const RigPoint upper = sub(arm.elbow, arm.shoulder), upperNow = sub(elbow, arm.shoulder);
    const RigPoint fore = turned(sub(arm.wrist, arm.elbow), upper, upperNow), foreNow = sub(wrist, elbow);
    // La mano entera gira con el antebrazo.
    const auto held = [&](const RigPoint& p) { return add(wrist, turned(turned(sub(p, arm.wrist), upper, upperNow), fore, foreNow)); };
    return {arm.shoulder, elbow, wrist, held(arm.knuckles), hasThumb(arm) ? held(arm.thumb) : RigPoint{}};
}

GuardArm moved(const GuardArm& arm, const RigPoint& dir, double cm) {
    if (cm <= 0) return arm;
    RigPoint wrist = add(arm.wrist, dir, cm);
    const double longest = (length(sub(arm.elbow, arm.shoulder)) + length(sub(arm.wrist, arm.elbow))) * 0.995;
    const RigPoint reach = sub(wrist, arm.shoulder);
    if (length(reach) > longest) wrist = add(arm.shoulder, reach, longest / length(reach));
    return placed(arm, bentJoint(arm.shoulder, arm.elbow, arm.wrist, arm.shoulder, wrist), wrist);
}

// Punto a esa distancia del centro: across fija dos coordenadas (se acorta si no llega) y dir, hacia dónde va la que falta.
RigPoint onSphere(const RigPoint& center, double radius, const RigPoint& dir, const RigPoint& across) {
    const double wide = length(across), most = radius * 0.98, fit = wide > most ? most / wide : 1;
    return add(add(center, across, fit), dir, std::sqrt(std::max(0.0, radius * radius - wide * wide * fit * fit)));
}

// Distancia entre dos segmentos.
double segmentGap(const RigPoint& a0, const RigPoint& a1, const RigPoint& b0, const RigPoint& b1) {
    const RigPoint u = sub(a1, a0), v = sub(b1, b0), w = sub(a0, b0);
    const double a = std::max(1e-9, dot(u, u)), b = dot(u, v), c = std::max(1e-9, dot(v, v)), d = dot(u, w), e = dot(v, w), det = a * c - b * b;
    double s = det > 1e-6 ? std::clamp((b * e - c * d) / det, 0.0, 1.0) : 0.0;
    const double t = std::clamp((b * s + e) / c, 0.0, 1.0);
    s = std::clamp((b * t - d) / a, 0.0, 1.0);
    return length(sub(add(a0, u, s), add(b0, v, t)));
}

// El menor desplazamiento (cm) que cumple ok, buscando de cero al máximo.
template <class Check>
double leastMove(double most, const Check& ok) {
    double near = 0, far = 0;
    while (far < most && !ok(far)) {
        near = far;
        far = std::min(most, far + 1);
    }
    for (int i = 0; far > 0 && i < 6; ++i) {
        const double half = (near + far) / 2;
        (ok(half) ? far : near) = half;
    }
    return far;
}
} // namespace

double HeadShape::at(double z, double angle) const {
    const double row = (z - kBottom) / kStep, turn = angle / (2 * kPi) * kAround;
    if (row < 0 || row > kRows - 1) return 0;
    const int r0 = static_cast<int>(row), r1 = std::min(r0 + 1, kRows - 1);
    const double fr = row - r0, base = std::floor(turn), fc = turn - base;
    const std::size_t c0 = static_cast<std::size_t>(((static_cast<int>(base) % kAround) + kAround) % kAround), c1 = (c0 + 1) % kAround;
    const auto line = [&](int r) { const auto& cells = reach[static_cast<std::size_t>(r)]; return cells[c0] * (1 - fc) + cells[c1] * fc; };
    return line(r0) * (1 - fr) + line(r1) * fr;
}

HeadShape bareHeadShape() {
    // Medidas de la cabeza del maniquí: altura, medio ancho, cara y nuca.
    struct Slice { double z, half, front, back; };
    constexpr Slice kHead[] = {{148, 7.0, 7.0, -7.0}, {158, 7.2, 13.2, -7.0}, {163, 8.0, 13.8, -6.4}, {170, 8.8, 13.8, -8.6}, {175, 8.1, 12.7, -8.1}, {178, 7.3, 10.3, -6.6}, {181, 3.5, 4.3, -2.0}};
    HeadShape head;
    for (std::size_t s = 0; s + 1 < std::size(kHead); ++s) {
        for (int i = 0; i <= 10; ++i) {
            const double t = i / 10.0;
            const auto mix = [&](double Slice::*m) { return kHead[s].*m + (kHead[s + 1].*m - kHead[s].*m) * t; };
            for (int a = 0; a < 96; ++a) {
                const double w = 2 * kPi * a / 96, front = mix(&Slice::front), back = mix(&Slice::back);
                cover(head, (front + back) / 2 + (front - back) / 2 * std::cos(w), mix(&Slice::half) * std::sin(w), mix(&Slice::z));
            }
        }
    }
    return head;
}

HeadShape headShape(ArmourStyle style) {
    HeadShape head = bareHeadShape();
    for (const OutfitPiece& piece : buildArmour(GearSlot::Head, style)) {
        if (piece.bone != OutfitBone::Head) continue;  // La esclavina va con el pecho
        for (std::size_t i = 0; i + 2 < piece.triangles.size(); i += 3) {
            const auto corner = [&](std::size_t k) { return piece.vertices[static_cast<std::size_t>(piece.triangles[i + k])]; };
            const ModelPoint a = corner(0), b = corner(1), c = corner(2);
            for (int u = 0; u <= 3; ++u) {
                for (int v = 0; u + v <= 3; ++v) {
                    const double s = u / 3.0, t = v / 3.0, r = 1 - s - t;
                    // La malla lleva x a la izquierda e y delante.
                    cover(head, a.y * r + b.y * s + c.y * t, a.x * r + b.x * s + c.x * t, a.z * r + b.z * s + c.z * t);
                }
            }
        }
    }
    return head;
}

double armThickness(ArmourStyle style) {
    // Muñeca y codo izquierdos del maniquí en reposo, como en ArmourModel.cpp: x a la izquierda e y delante.
    constexpr RigPoint kWrist{47.8, 15.7, 104.5}, kElbow{35.0, -1.9, 120.9};
    constexpr double kFrom = 4, kTo = 11;  // cm desde la muñeca: donde se cruzan los antebrazos
    const RigPoint line = sub(kElbow, kWrist), dir = add({}, line, 1 / length(line));
    double most = 0;
    for (const OutfitPiece& piece : buildArmour(GearSlot::Arms, style)) {
        if (piece.bone != OutfitBone::ElbowLeft && piece.bone != OutfitBone::ForearmLeft) continue;
        for (const ModelPoint& v : piece.vertices) {
            const RigPoint from = sub({v.x, v.y, v.z}, kWrist);
            const double along = dot(from, dir);
            if (along > kFrom && along < kTo) most = std::max(most, length(add(from, dir, -along)));
        }
    }
    return most;
}

double guardClearance(const HeadShape& head, const GuardArm& arm, const GuardFitConfig& cfg) {
    double least = 1e9;
    const auto ball = [&](const RigPoint& p, double radius) {
        const double out = std::hypot(p.x - HeadShape::kAxis, p.y), angle = std::atan2(p.y, p.x - HeadShape::kAxis);
        for (const double up : {-0.9, -0.5, 0.0, 0.5, 0.9}) {
            const double reach = head.at(p.z + up * radius, angle);
            if (reach > 0) least = std::min(least, out - reach - radius * std::sqrt(1 - up * up));
        }
    };
    for (int i = 3; i <= 8; ++i) ball(add(arm.elbow, sub(arm.wrist, arm.elbow), i / 8.0), cfg.forearm);
    for (const double t : {0.5, 1.0}) ball(add(arm.wrist, sub(arm.knuckles, arm.wrist), t), cfg.fist);
    if (hasThumb(arm)) ball(arm.thumb, cfg.thumb);
    return least;
}

GuardArm fitGuard(const HeadShape& head, const GuardArm& arm, bool left, const GuardFitConfig& cfg) {
    if (guardClearance(head, arm, cfg) >= cfg.gap) return arm;
    const double own = std::clamp(((left ? arm.wrist.y : -arm.wrist.y) + 6) / 6, 0.0, 1.0);  // 0 si está cruzado
    const double open = own * own * (3 - 2 * own), angle = cfg.sideAngle * kPi / 180, side = left ? 1 : -1;
    // Cruzado: adelante, algo hacia su lado y abajo. Solo hacia delante, el codo se cierra sobre la cara y apenas gana sitio.
    RigPoint dir = add({0.77 * (1 - open), side * 0.45 * (1 - open), -0.45 * (1 - open)}, {std::cos(angle), side * std::sin(angle), 0}, open);
    dir = add({}, dir, 1 / length(dir));
    return moved(arm, dir, leastMove(cfg.maxMove, [&](double cm) { return guardClearance(head, moved(arm, dir, cm), cfg) >= cfg.gap; }));
}

double armGap(const GuardArm& a, const GuardArm& b) {
    return std::min({segmentGap(a.elbow, a.wrist, b.elbow, b.wrist), segmentGap(a.elbow, a.wrist, b.wrist, b.knuckles),
                     segmentGap(a.wrist, a.knuckles, b.elbow, b.wrist), segmentGap(a.wrist, a.knuckles, b.wrist, b.knuckles)});
}

RigPoint elbowToward(const RigPoint& shoulder, const RigPoint& wrist, double upper, double fore, const RigPoint& hint) {
    const RigPoint line = sub(wrist, shoulder);
    const double reach = length(line);
    if (reach < 1 || upper < 1 || fore < 1) return hint;
    const RigPoint dir = add({}, line, 1 / reach);
    const double shut = std::clamp(reach, std::abs(upper - fore) + 0.01, upper + fore), at = (upper * upper - fore * fore + shut * shut) / (2 * shut);
    RigPoint side = sub(hint, shoulder);
    side = add(side, dir, -dot(side, dir));
    const double size = length(side);
    if (size < 1e-6) return add(shoulder, dir, at);
    return add(add(shoulder, dir, at), side, std::sqrt(std::max(0.0, upper * upper - at * at)) / size);
}

GuardPair fitGuards(const HeadShape& head, const GuardPair& arms, const GuardFitConfig& cfg) {
    GuardPair out{fitGuard(head, arms.left, true, cfg), fitGuard(head, arms.right, false, cfg)};
    // Poco a poco según se cruzan las muñecas, para que no haya un salto al entrar en la postura.
    const double over = std::clamp((arms.right.wrist.y - arms.left.wrist.y) / 12, 0.0, 1.0), crossed = over * over * (3 - 2 * over);
    if (crossed <= 0) return out;
    // La X: vistos de frente, los dos antebrazos van en espejo con la misma inclinación, y uno por delante del otro. Los codos van
    // abiertos: así se cruzan cerca de las muñecas, donde el brazo es más fino y hay más fondo entre los dos.
    const double slope = cfg.crossAngle * kPi / 180, thick = cfg.cross + std::max(0.0, cfg.bracer - cfg.cross) * cfg.bracerShare;
    const auto posed = [&](const GuardArm& arm, double side, double ahead) {
        const double upper = length(sub(arm.elbow, arm.shoulder)), fore = length(sub(arm.wrist, arm.elbow));
        const RigPoint elbow = onSphere(arm.shoulder, upper, {1, 0, 0}, {0, side * cfg.crossElbowSide - arm.shoulder.y, cfg.crossElbow - arm.shoulder.z});
        return placed(arm, elbow, onSphere(elbow, fore, {0, -side * std::cos(slope), std::sin(slope)}, {ahead - elbow.x, 0, 0}));
    };
    // El izquierdo siempre delante, como en la guardia: si dependiera de la postura, un empate los haría cambiar de sitio.
    const double nearest = HeadShape::kAxis + 10;
    const double close = nearest + leastMove(cfg.maxMove, [&](double cm) { return guardClearance(head, posed(arms.right, -1, nearest + cm), cfg) >= cfg.gap; });
    const GuardArm behind = posed(arms.right, -1, close);
    const double far = close + leastMove(cfg.maxMove, [&](double cm) { return armGap(posed(arms.left, 1, close + cm), behind) >= 2 * thick; });
    const GuardArm ahead = posed(arms.left, 1, far);
    const auto blend = [&](const GuardArm& from, const GuardArm& to) {
        const RigPoint wrist = add(from.wrist, sub(to.wrist, from.wrist), crossed), hint = add(from.elbow, sub(to.elbow, from.elbow), crossed);
        return placed(from, elbowToward(from.shoulder, wrist, length(sub(from.elbow, from.shoulder)), length(sub(from.wrist, from.elbow)), hint), wrist);
    };
    out.left = blend(out.left, ahead);
    out.right = blend(out.right, behind);
    return out;
}

} // namespace forge
