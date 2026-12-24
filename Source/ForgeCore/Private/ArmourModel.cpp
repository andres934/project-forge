#include "forge/ArmourModel.h"

#include "OutfitBuilder.h"

#include <tuple>

namespace forge {

using namespace model;

OutfitLook armourLook(int tier, OutfitPaint paint, ArmourStyle style) {
    if (style == ArmourStyle::Light) {
        switch (paint) {
            case OutfitPaint::Metal: case OutfitPaint::Brass: return armourLook(tier, paint);
            case OutfitPaint::Hood: return {"capucha", 0x47545c, 0.95, 0};
            case OutfitPaint::Tunic: return {"lino", 0xa3957a, 0.95, 0};
            case OutfitPaint::Leather: return {"cuero", 0x70482f, 0.65, 0};
            case OutfitPaint::Trim: return {"ribete", 0x4a3023, 0.7, 0};
            case OutfitPaint::Sack: return {"pantalon", 0x3f3732, 0.9, 0};
            case OutfitPaint::Wrap: return {"venda", 0xc4b596, 0.95, 0};
            default: return {"sombra", 0x15110f, 1.0, 0};
        }
    }
    const bool steel = tier >= 2;
    if (style == ArmourStyle::Heavy && paint == OutfitPaint::Metal && !steel) return {"placas", 0xbf8450, 0.42, 0};
    switch (paint) {
        case OutfitPaint::Metal: return {"armadura", steel ? 0xa0a4a9u : 0xca8f5au, steel ? 0.34 : 0.40, 0};
        case OutfitPaint::Brass: return {"reborde", steel ? 0x7b7e86u : 0xe4b57bu, 0.36, 0};
        case OutfitPaint::Leather: return {"correa", 0x573826, 0.7, 0};
        case OutfitPaint::Tunic: return {"acolchado", steel ? 0x2f3a46u : 0x5a2f26u, 0.95, 0};
        default: return {"sombra", 0x15110f, 1.0, 0};
    }
}

namespace {
constexpr auto kMetal = OutfitPaint::Metal;
constexpr auto kTrim = OutfitPaint::Brass;
constexpr auto kStrap = OutfitPaint::Leather;
constexpr auto kPadding = OutfitPaint::Tunic;

// Medidas del maniquí sin ropa.
Section body(double z) {
    return sectionAt({{152, 17.0, 9.5, -11.6}, {148, 17.4, 11.6, -12.8}, {144, 17.6, 13.8, -13.4}, {140, 17.6, 15.2, -14.5}, {136, 17.6, 16.2, -14.4}, {132, 17.4, 16.5, -13.8},
                      {128, 17.2, 16.5, -12.4}, {124, 16.4, 15.8, -10.8}, {120, 15.0, 15.2, -8.8}, {116, 14.2, 14.8, -7.4}, {112, 14.2, 14.4, -7.2}, {108, 14.6, 14.1, -7.9},
                      {104, 16.2, 13.8, -9.4}, {100, 16.6, 13.6, -10.7}, {92, 17.8, 13.0, -11.2}, {84, 19.0, 12.4, -9.0}}, z);
}
P middleOf(double z) {
    const Section s = body(z);
    return {0, (s.front + s.back) / 2, z};
}
double bump(double x, double at, double width) { return std::exp(-std::pow((x - at) / width, 2)); }
double wrapped(double a) { return std::atan2(std::sin(a), std::cos(a)); }  // -pi…pi, 0 delante

// Marco de un miembro: x hacia abajo, y hacia fuera del cuerpo y z hacia delante.
Frame limb(double side, const P& from, const P& to) { return makeFrame({side * from.x, from.y, from.z}, {side * to.x, to.y, to.z}, {0, 1, 0}, {side, 0, 0}); }

// Lámina curva alrededor de un miembro. Ángulo 0 = hacia fuera, 90° = delante; radii da fuera, dentro, delante y detrás.
using Around = std::function<std::array<double, 4>(double)>;
struct Shell {
    Frame f;
    Around radii;
    P at(double x, double a, double extra) const {
        const auto [out, in, front, back] = radii(x);
        const double c = std::cos(a), s = std::sin(a);
        return f.at(x, c * ((c > 0 ? out : in) + extra), s * ((s > 0 ? front : back) + extra));
    }
};
// Lámina con su reborde en el canto de abajo y un remache en cada extremo.
void lame(Outfit& o, OutfitBone bone, const Shell& s, double x0, double x1, double a0, double a1, double extra, double flare, bool rivets = true) {
    const bool closed = a1 - a0 > 2 * kPi - 1e-6;
    const int nv = std::max(8, static_cast<int>(26 * (a1 - a0) / (2 * kPi)));
    const auto surface = [=](double u, double v) {
        const double x = x0 + (x1 - x0) * u;
        return s.at(x, a0 + (a1 - a0) * v, extra + flare * u + 0.25 * std::sin(kPi * u));
    };
    const auto axis = [=](double u) { return s.f.at(x0 + (x1 - x0) * u, 0, 0); };
    o.on(bone, kMetal).plate(surface, 5, nv, 0.35, closed, axis);
    o.on(bone, kTrim).plate([=](double u, double v) { return s.at(x1 - 1.0 + 1.15 * u, a0 + (a1 - a0) * v, extra + flare + 0.22); }, 1, nv, 0.5, closed, axis);
    if (closed || !rivets) return;
    for (const double t : {0.07, 0.93}) {
        const double a = a0 + (a1 - a0) * t, x = x0 + (x1 - x0) * 0.45;
        const P p = s.at(x, a, extra + flare * 0.45 + 0.25);
        o.on(bone, kTrim).rivet(p, unit(sub(p, s.f.at(x, 0, 0))), 0.62);
    }
}
void strap(Outfit& o, OutfitBone bone, const Shell& s, double x, double wide, double extra) {
    o.on(bone, kStrap).plate([=](double u, double v) { return s.at(x + wide * u, 2 * kPi * v, extra); }, 1, 24, 0.45, true, [=](double) { return s.f.at(x + wide / 2, 0, 0); });
}

// ---- Yelmo: casco redondo con cresta, frente reforzada, carrilleras y cubrenuca. La cara queda a la vista. ----

void buildHelm(Outfit& o) {
    const auto head = OutfitBone::Head;
    const auto shell = [](double a, double z, double extra) {
        return onSection(sectionAt({{184.6, 0.0, 3.4, 2.4}, {183.6, 5.6, 8.8, -3.2}, {181.0, 8.2, 12.4, -6.8}, {177, 9.9, 14.6, -9.4}, {171, 10.6, 15.9, -10.5}, {164, 10.6, 15.8, -10.4}, {156, 9.8, 15.2, -9.2}}, z), a, extra, 0.92);
    };
    const auto inside = [](double) { return P{0, 2.8, 168}; };
    o.on(head, kMetal).plate([=](double u, double v) { return shell(2 * kPi * v, 184.6 - 12.4 * std::pow(u, 1.5), 0); }, 12, 40, 0.5, true, inside);
    // Lados y nuca: el borde de delante deja libres los ojos y avanza por la mejilla.
    const auto opening = [](double z) { return 1.18 - 0.52 * smooth((168.5 - z) / 6.5) + 0.10 * smooth((158.5 - z) / 3); };
    const auto lower = [=](double u, double v) {
        const double z0 = 172.6, t = 2 * v - 1, a = kPi + t * (kPi - 0.66);
        const double cheek = smooth((std::abs(t) - 0.52) / 0.35);
        const double low = 160.5 - 4.6 * cheek;
        const double z = z0 + (low - z0) * u, edge = kPi - opening(z);
        return shell(kPi + std::clamp(a - kPi, -edge, edge), z, 0.1 + 0.5 * u * (1 - cheek));
    };
    o.on(head, kMetal).plate(lower, 14, 44, 0.45, false, inside);
    for (const double side : {1.0, -1.0}) {
        o.rope(head, kTrim, [=](double u) { return shell(side * opening(172.0 - 15.8 * u), 172.0 - 15.8 * u, 0.25); }, [](double) { return 0.42; }, 18, 7);
        o.on(head, kTrim).rivet(shell(side * 1.36, 170.0, 0.15), unit(sub(shell(side * 1.36, 170.0, 1), {0, 2.8, 170})), 0.8);
    }
    // Banda de la frente, en pico sobre la nariz, y cresta de delante atrás.
    o.on(head, kTrim).plate([=](double u, double v) {
        const double a = 2 * kPi * v, peak = bump(wrapped(a), 0, 0.22);
        return shell(a, 173.6 + 0.4 * peak - (2.6 + 2.6 * peak) * u, 0.55);
    }, 3, 48, 0.55, true, inside);
    const auto crest = [=](double u) {
        const double t = kPi * (0.07 + 0.93 * u);  // De la frente a la nuca por arriba
        const double c = std::cos(t), z = 172.4 + 12.2 * std::pow(std::sin(t), 0.62);
        const Section s = sectionAt({{184.6, 0, 3.4, 2.4}, {183.6, 0, 8.8, -3.2}, {181.0, 0, 12.4, -6.8}, {177, 0, 14.6, -9.4}, {171, 0, 15.9, -10.5}}, z);
        return P{0, c > 0 ? s.front : s.back, z};
    };
    o.on(head, kMetal).plate([=](double u, double v) {
        const P p = crest(u), n = unit(sub(p, {0, 2.8, 170}));
        const double t = 2 * v - 1, tall = 0.4 + 2.1 * std::pow(std::sin(kPi * std::min(1.0, u + 0.04)), 0.6);
        const P q = add(p, mul(n, tall * (1 - t * t)));
        return P{1.5 * t, q.y, q.z};
    }, 22, 6, 0.1, false, [=](double u) { return add(crest(u), mul(unit(sub(crest(u), {0, 2.8, 170})), -3)); });
    // Cubrenuca: dos láminas que se abren.
    for (int i = 0; i < 2; ++i) {
        const auto nape = [=](double u, double v, double extra) {
            const double t = 2 * v - 1, z = 161.6 - 2.9 * i - 3.7 * u;
            P p = shell(kPi + t * (1.28 - 0.1 * i), std::max(160.0, z), 0.9 + 0.9 * i + 1.3 * u + extra);
            p.z = z + 0.8 * t * t;
            return p;
        };
        o.on(head, kMetal).plate([=](double u, double v) { return nape(u, v, 0); }, 3, 20, 0.4, false, [](double) { return P{0, 2.8, 158}; });
        o.on(head, kTrim).plate([=](double u, double v) { return nape(0.8 + 0.22 * u, v, 0.2); }, 1, 20, 0.5, false, [](double) { return P{0, 2.8, 157}; });
    }
}

// ---- Coraza: peto y espaldar unidos, tirantes, tres láminas en el vientre, cinturón y escarcelas. ----

void buildCuirass(Outfit& o) {
    const auto chest = OutfitBone::Chest;
    const auto axis = [](double from, double to) { return [=](double u) { return middleOf(from + (to - from) * u); }; };
    // Acolchado debajo, en dos tramos. El del vientre acaba bajo la primera lámina: más arriba atravesaba el espaldar al
    // inclinarse, porque cada tramo sigue a un hueso distinto.
    const auto padding = [](double from, double to, double extra) {
        return [=](double u, double v) { return onSection(body(from + (to - from) * u), 2 * kPi * v, extra + 0.2 * std::sin(2 * kPi * v * 16)); };
    };
    o.on(OutfitBone::Waist, kPadding).plate(padding(117, 98, 0.55), 5, 32, 0.3, true, axis(117, 98));
    o.on(OutfitBone::Pelvis, kPadding).plate(padding(103, 86, 0.9), 4, 32, 0.3, true, axis(103, 86));
    // Jubón del cuello al pecho, con cuello alto.
    const auto yoke = [](double u, double v) {
        const double z = 158.5 - 40.5 * u, a = 2 * kPi * v;
        return onSection(sectionAt({{158.5, 7.6, 6.6, -7.6}, {156.5, 8.6, 6.8, -8.6}, {154.4, 14.0, 7.2, -10.4}, {151.5, 18.4, 8.6, -12.0}, {147, 18.9, 12.6, -13.4}, {142, 18.6, 15.2, -14.6}, {134, 18.0, 16.6, -14.4}, {128, 17.3, 16.3, -12.4}, {123, 16.0, 15.6, -10.4}, {118, 14.6, 15.0, -8.0}}, z), a,
                         0.55 + 0.12 * std::sin(a * 16), 0.82);
    };
    o.on(chest, kPadding).plate(yoke, 20, 44, 0.3, true, axis(158.5, 118));
    // Axilas: tapan el músculo que une brazo y espalda al mover los brazos.
    for (const double side : {1.0, -1.0}) o.ball(chest, kPadding, {side * 16.6, -3.6, 140.5}, {6.9, 10.7, 12.6}, 10, 18);
    // Peto: sisas para los brazos y escote; una arista suave baja por el centro.
    const auto top = [](double a) {
        const double w = wrapped(a), side = std::pow(std::abs(std::sin(w)), 1.6), front = std::max(0.0, std::cos(w));
        return 149.5 - 17.5 * side - 3.6 * front * bump(w, 0, 0.30);
    };
    const auto plate = [](double a, double z) {
        const double w = wrapped(a), high = smooth((z - 118) / 12);
        const double keel = 0.9 * bump(w, 0, 0.09) * high;
        const double pecs = 0.9 * (bump(w, 0.42, 0.26) + bump(w, -0.42, 0.26)) * bump(z, 136, 7);
        const double blades = 0.7 * (bump(std::abs(w), 2.55, 0.3)) * bump(z, 139, 8);
        Section s = body(z);
        s.width = std::min(s.width, 17.2);
        return onSection(s, a, 1.75 + keel + pecs + blades, 0.80);
    };
    o.on(chest, kMetal).plate([=](double u, double v) {
        const double a = 2 * kPi * v, z = top(a) + (116.5 - top(a)) * u;
        return plate(a, z);
    }, 16, 48, 0.45, true, axis(142, 116.5));
    o.on(chest, kTrim).plate([=](double u, double v) {  // Canto de arriba
        const P p = plate(2 * kPi * u, top(2 * kPi * u));
        const P out = unit(sub(p, {0, p.y * 0.2, p.z}));
        const double a = 2 * kPi * v;
        return add(p, add(mul(out, 0.6 * std::cos(a)), {0, 0, 0.6 * std::sin(a)}));
    }, 56, 7, 0.1, true, [=](double u) { return plate(2 * kPi * u, top(2 * kPi * u)); });
    o.on(chest, kTrim).plate([=](double u, double v) {  // Y el de abajo
        const P p = plate(2 * kPi * v, 118.2 - 1.8 * u);
        return add(p, mul(unit(sub(p, middleOf(p.z))), 0.3));
    }, 1, 48, 0.5, true, axis(118.2, 116.4));
    for (const double side : {1.0, -1.0}) {
        // Tirantes de cuero con hebilla, del peto al espaldar.
        o.on(chest, kStrap).plate([=](double u, double v) {
            const double t = kPi * u, c = std::cos(t);
            return P{side * (10.6 + 4.6 * (v - 0.5)), -0.6 + (c > 0 ? 13.6 : 13.4) * std::copysign(std::pow(std::abs(c), 0.75), c), 143.5 + 12.2 * std::pow(std::sin(t), 0.7)};
        }, 22, 2, 0.6, false, [](double) { return P{0, 0, 130}; });
        for (const double a : {0.62, 2.55}) {
            const double z = top(side * a) - 3.0;
            const P p = plate(side * a, z);
            o.on(chest, kTrim).rivet(p, unit(sub(p, middleOf(z))), 1.0);
        }
    }
    // Vientre articulado: cada lámina monta sobre la siguiente.
    for (int i = 0; i < 3; ++i) {
        const double z0 = 119.0 - 4.7 * i, z1 = z0 - 6.0, extra = 1.45 - 0.05 * i;
        o.on(OutfitBone::Waist, kMetal).plate([=](double u, double v) { return onSection(body(z0 + (z1 - z0) * u), 2 * kPi * v, extra + 0.35 * u, 0.88); }, 4, 40, 0.35, true, axis(z0, z1));
        o.on(OutfitBone::Waist, kTrim).plate([=](double u, double v) { return onSection(body(z1 + 0.9 - 1.0 * u), 2 * kPi * v, extra + 0.6, 0.88); }, 1, 40, 0.45, true, axis(z1 + 0.9, z1));
    }
    // Cinturón y hebilla.
    o.on(OutfitBone::Pelvis, kStrap).plate([](double u, double v) { return onSection(body(104.2 - 5.4 * u), 2 * kPi * v, 2.1 + 0.3 * std::sin(kPi * u), 0.9); }, 3, 36, 0.6, true, axis(104.2, 98.8));
    const double front = body(101.5).front + 2.7;
    o.stroke(OutfitBone::Pelvis, kTrim, {{-3.4, front, 98.9}, {-3.4, front, 104.2}, {3.4, front, 104.2}, {3.4, front, 98.9}, {-3.4, front, 98.9}}, {0, 1, 0}, 1.1, 0.5);
    // Escarcelas: tres láminas por muslo, por delante y por fuera, sobre un paño.
    for (const double side : {1.0, -1.0}) {
        const auto thigh = side > 0 ? OutfitBone::ThighLeft : OutfitBone::ThighRight;
        const auto hip = [=](double z, double a, double extra) {
            P p = onSection(body(std::max(86.0, z)), side * a, extra + (0.10 + 0.10 * smooth((a - 1.7) / 0.8)) * (103 - z), 0.9);
            p.z = z;
            return p;
        };
        const auto centre = [=](double) { return P{side * 7.0, 1.5, 92}; };
        o.on(thigh, kPadding).plate([=](double u, double v) { const double a = -0.10 + 3.3 * v; return hip(102 - (20.5 - 3.0 * smooth((a - 1.7) / 0.8)) * u, a, 1.0 + 0.25 * std::sin(v * 40)); }, 5, 30, 0.35, false, centre);
        for (int i = 0; i < 3; ++i) {
            const double z0 = 100.8 - 5.0 * i, z1 = z0 - 6.2, a0 = 0.20 + 0.03 * i, a1 = 1.72 - 0.08 * i;
            o.on(thigh, kMetal).plate([=](double u, double v) { return hip(z0 + (z1 - z0) * u, a0 + (a1 - a0) * v, 2.0 + 0.25 * u); }, 4, 18, 0.35, false, centre);
            o.on(thigh, kTrim).plate([=](double u, double v) { return hip(z1 + 0.9 - 1.0 * u, a0 + (a1 - a0) * v, 2.45); }, 1, 18, 0.45, false, centre);
            for (const double t : {0.08, 0.92}) {
                const P p = hip(z0 - 3.2, a0 + (a1 - a0) * t, 2.2);
                o.on(thigh, kTrim).rivet(p, unit(sub(p, centre(0))), 0.6);
            }
        }
    }
}

// ---- Hombreras: cúpula y tres láminas que bajan por el brazo. ----

Shell upperArm(double side) {
    return {limb(side, {19.9, -1.9, 146}, {35, -1.9, 120.9}), [](double x) {
        const double t = std::clamp(x / 29.3, 0.0, 1.0);
        return std::array<double, 4>{5.6 - 1.8 * smooth(t * 1.2), 7.6 - 0.6 * t, 9.0 - 3.9 * smooth(t * 1.25), 10.4 - 3.7 * smooth(t * 1.05)};
    }};
}
Shell forearm(double side) {
    return {limb(side, {35, -1.9, 120.9}, {47.8, 15.7, 104.5}), [](double x) {
        const double t = std::clamp(x / 27.2, 0.0, 1.0);
        return std::array<double, 4>{5.1 - 1.5 * t, 5.9 - 2.0 * t, 4.8 - 1.0 * t, 5.7 - 1.5 * t};
    }};
}
Shell upperLeg(double side) {
    return {limb(side, {9.8, 0, 94}, {12.3, 2.6, 50.3}), [](double x) {
        const Section s = sectionAt({{44, 5.4, 7.0, -6.4}, {38, 6.2, 9.2, -5.2}, {30, 7.8, 11.0, -5.8}, {22, 8.7, 12.2, -6.4}, {14, 9.3, 13.0, -7.6}, {8, 9.8, 13.2, -9.8}, {4, 9.6, 13.0, -11.4}}, x);
        return std::array<double, 4>{s.width, s.width * 0.98, s.front, -s.back};
    }};
}
Shell lowerLeg(double side) {
    return {limb(side, {12.3, 2.6, 50.3}, {14.1, -1.0, 8.2}), [](double x) {
        const Section s = sectionAt({{42, 4.6, 5.6, -4.6}, {37, 4.1, 4.2, -5.4}, {30, 5.4, 3.7, -8.2}, {22, 6.8, 3.9, -10.6}, {16, 7.3, 4.5, -11.4}, {8, 6.7, 5.7, -9.8}, {0, 6.0, 6.8, -7.4}}, x);
        return std::array<double, 4>{s.width, s.width * 0.88, s.front, -s.back};
    }};
}
void buildPauldrons(Outfit& o) {
    for (const double side : {1.0, -1.0}) {
        const auto bone = side > 0 ? OutfitBone::UpperarmLeft : OutfitBone::UpperarmRight;
        const Shell arm = upperArm(side);
        const double half = 2.15;  // Abierta por debajo, para que el brazo baje
        const auto dome = [=](double u, double v, double extra) {
            const double x = -10.6 + 14.4 * u, round = std::sqrt(std::max(0.0, 1 - std::pow(1 - u, 2.6)));
            const double a = -half + 2 * half * v, c = std::cos(a), s = std::sin(a);
            const auto [out, in, front, back] = arm.radii(std::max(0.0, x));
            return arm.f.at(x, 1.4 * (1 - u) + c * ((c > 0 ? out + 2.4 : in) * (0.55 + 0.45 * round) + extra), s * ((s > 0 ? front : back) + 1.7) * (0.30 + 0.70 * round) + s * extra);
        };
        const auto axis = [=](double u) { return arm.f.at(-6 + 9 * u, -2, 0); };
        o.on(bone, kMetal).plate([=](double u, double v) { return dome(u, v, 0); }, 12, 28, 0.45, false, axis);
        o.on(bone, kTrim).plate([=](double u, double v) { return dome(0.93 + 0.08 * u, v, 0.25); }, 1, 28, 0.55, false, axis);
        o.rope(bone, kTrim, [=](double u) { return dome(0.02, u, 0.1); }, [](double) { return 0.55; }, 24, 7);
        // Forro que cierra la boca de la cúpula por el lado del cuello.
        o.on(bone, kPadding).plate([=](double u, double v) {
            const P rim = dome(0.05, v, -0.5), core = arm.f.at(-7.6, 1.0, 0);
            return add(rim, mul(sub(core, rim), 0.97 * u));
        }, 4, 28, 0.2, false, [=](double) { return arm.f.at(6, 0, 0); });
        // Nervio central, como la cresta del yelmo.
        o.rope(bone, kMetal, [=](double u) { return dome(0.06 + 0.86 * u, 0.5, 0.1); }, [](double u) { return 0.35 + 0.75 * std::sin(kPi * u); }, 14, 8);
        lame(o, bone, arm, 2.4, 8.4, -1.75, 1.75, 1.95, 0.35);
        lame(o, bone, arm, 7.0, 12.4, -1.62, 1.62, 1.75, 0.35);
        strap(o, bone, arm, 9.2, 2.0, 0.75);
    }
}

// ---- Brazales: lámina del brazo, codera y media caña del antebrazo. Las manos y las muñecas son del guantelete. ----

void buildBracers(Outfit& o) {
    for (const double side : {1.0, -1.0}) {
        const bool left = side > 0;
        const auto upper = left ? OutfitBone::UpperarmLeft : OutfitBone::UpperarmRight;
        const auto elbow = left ? OutfitBone::ElbowLeft : OutfitBone::ElbowRight;
        const Shell arm = upperArm(side);
        o.on(upper, kPadding).plate([=](double u, double v) { return arm.at(-1.0 + 29.5 * u, 2 * kPi * v, 1.0 + 0.15 * std::sin(u * 40)); }, 20, 22, 0.3, true, [=](double u) { return arm.f.at(-1.0 + 29.5 * u, 0, 0); });
        o.ball(upper, kPadding, {side * 20.6, -3.0, 145.0}, {6.6, 10.9, 9.4}, 10, 18);
        lame(o, upper, arm, 14.2, 19.6, -1.9, 1.9, 1.25, 0.2);
        lame(o, upper, arm, 18.4, 23.8, -1.9, 1.9, 1.05, 0.2);

        const Shell fore = forearm(side);
        o.on(elbow, kPadding).plate([=](double u, double v) { return fore.at(1.5 + 12.5 * u, 2 * kPi * v, 0.75); }, 5, 22, 0.3, true, [=](double u) { return fore.f.at(1.5 + 12.5 * u, 0, 0); });
        // Codo y rodilla llevan una bola de acolchado: al doblarse no se abre hueco.
        o.ball(elbow, kPadding, fore.f.at(0.4, -1.3, 0.5), {5.9, 6.0, 5.9}, 8, 16);
        // El hueco de dentro del codo queda libre: el brazo se dobla hacia delante.
        lame(o, elbow, fore, 3.0, 8.6, -kPi, 1.05, 1.0, 0.1);
        lame(o, elbow, fore, 7.6, 13.0, -kPi, kPi, 0.75, 0.1);
        // Codera: concha con nervio, hacia atrás y hacia fuera.
        const P tip = unit({side * 0.62, -0.74, -0.10}), at{side * 35.2, -2.6, 121.0};
        const Frame cup = makeFrame(at, add(at, tip), {0, 0, 1}, {side, 0, 0});
        const auto shell = [=](double u, double v, double extra) {
            const double a = 0.5 * kPi * u, b = 2 * kPi * v;
            return cup.at((7.9 + extra) * std::cos(a) - 0.6, (7.2 + extra) * std::sin(a) * std::cos(b), (7.6 + extra) * std::sin(a) * std::sin(b));
        };
        const auto centre = [=](double) { return cup.at(-1, 0, 0); };
        o.on(elbow, kMetal).plate([=](double u, double v) { return shell(0.02 + 0.98 * u, v, 0); }, 8, 24, 0.4, true, centre);
        o.on(elbow, kTrim).plate([=](double u, double v) { return shell(0.92 + 0.09 * u, v, 0.25); }, 1, 24, 0.5, true, centre);
        o.on(elbow, kTrim).rivet(shell(0.0, 0, 0), tip, 1.5);
    }
}

// ---- Grebas: quijote, rodillera, espinillera y escarpe. ----

void buildGreaves(Outfit& o) {
    o.ball(OutfitBone::Pelvis, kPadding, {0, 0.8, 88}, {9.0, 9.6, 9.0}, 10, 18);  // Entrepierna: al abrir las piernas asomaba el cuerpo
    for (const double side : {1.0, -1.0}) {
        const bool left = side > 0;
        const auto thigh = left ? OutfitBone::ThighLeft : OutfitBone::ThighRight;
        const auto calf = left ? OutfitBone::CalfLeft : OutfitBone::CalfRight;
        const double front = 0.5 * kPi;
        const Shell leg = upperLeg(side);
        o.on(thigh, kPadding).plate([=](double u, double v) { return leg.at(5 + 39 * u, 2 * kPi * v, 0.9); }, 11, 28, 0.3, true, [=](double u) { return leg.f.at(5 + 39 * u, 0, 2); });
        lame(o, thigh, leg, 19.0, 31.0, front - 1.75, front + 1.45, 1.2, 0.0);
        lame(o, thigh, leg, 29.4, 37.4, front - 1.75, front + 1.45, 0.95, 0.15);
        for (const double x : {22.0, 32.6}) strap(o, thigh, leg, x, 2.0, 0.75);

        const Shell shin = lowerLeg(side);
        o.on(calf, kPadding).plate([=](double u, double v) { return shin.at(1.5 + 37 * u, 2 * kPi * v, 0.55); }, 14, 28, 0.3, true, [=](double u) { return shin.f.at(1.5 + 37 * u, 0, -2); });
        o.ball(calf, kPadding, shin.f.at(-0.6, 0.1, -0.2), {6.3, 7.4, 8.0}, 8, 18);
        // Espinillera con arista.
        const auto greave = [=](double u, double v, double extra) {
            const double x = 6.5 + 30.5 * u, a = front - 2.15 + 4.3 * v;
            const double flare = 0.9 * std::pow(u, 6) + 0.5 * std::pow(1 - u, 4);
            return shin.at(x, a, 1.0 + flare + 0.9 * bump(a, front, 0.16) + extra);
        };
        const auto axis = [=](double u) { return shin.f.at(6.5 + 30.5 * u, 0, -2); };
        o.on(calf, kMetal).plate([=](double u, double v) { return greave(u, v, 0); }, 16, 32, 0.4, false, axis);
        for (const double u0 : {0.0, 0.965}) o.on(calf, kTrim).plate([=](double u, double v) { return greave(u0 + 0.036 * u, v, 0.25); }, 1, 32, 0.5, false, [=](double) { return axis(u0); });
        for (const double x : {12.0, 27.0}) strap(o, calf, shin, x, 2.0, 0.95);
        // Rodillera: concha con dos aletas.
        const P at{side * 12.4, 3.6, 51.0};
        const Frame cup = makeFrame(at, add(at, {side * 0.05, 1, -0.02}), {0, 0, 1}, {side, 0, 0});
        const auto shell = [=](double u, double v, double extra) {
            const double a = 0.5 * kPi * u, b = 2 * kPi * v;
            const double wing = 1.0 + 0.16 * std::pow(std::max(0.0, std::cos(b)), 8) * u;
            return cup.at((8.0 + extra) * std::cos(a) - 0.5, (6.9 + extra) * wing * std::sin(a) * std::cos(b), (7.8 + extra) * std::sin(a) * std::sin(b));
        };
        const auto centre = [=](double) { return cup.at(-1, 0, 0); };
        o.on(calf, kMetal).plate([=](double u, double v) { return shell(0.02 + 0.98 * u, v, 0); }, 8, 28, 0.4, true, centre);
        o.on(calf, kTrim).plate([=](double u, double v) { return shell(0.92 + 0.09 * u, v, 0.25); }, 1, 28, 0.5, true, centre);
        o.on(calf, kTrim).rivet(shell(0.0, 0, 0), cup.x, 1.5);
        // Escarpe: calzado de cuero con láminas por encima.
        const auto foot = left ? OutfitBone::FootLeft : OutfitBone::FootRight;
        const auto toes = left ? OutfitBone::ToeLeft : OutfitBone::ToeRight;
        const auto shoe = [=](double y, double a, double extra) {
            const Section s = sectionAt({{26, 15.9, 0.0, 2.0}, {24.5, 15.9, 4.0, 4.0}, {21, 16.0, 5.4, 5.3}, {16, 16.1, 6.1, 6.4}, {12, 16.0, 6.3, 8.2}, {4, 15.3, 5.5, 10.6}, {-4, 14.3, 4.9, 11.2}, {-8, 14.0, 4.0, 9.6}, {-10, 14.0, 0.0, 2.0}}, y);
            const double c = std::cos(a), grow = extra * std::min(1.0, s.front);
            const double z = c > 0 ? 2.0 + (s.back - 2.0 + grow) * std::pow(c, 0.8) : 2.0 + 2.3 * c * std::min(1.0, s.front);
            return P{side * s.width + (s.front + grow) * std::copysign(std::pow(std::abs(std::sin(a)), 0.7), std::sin(a)), y, z};
        };
        const auto sole = [=](double from, double to) { return [=](double u) { return P{side * 15, from + (to - from) * u, 2.5}; }; };
        o.ball(foot, kStrap, {side * 14.1, -2.0, 10.0}, {5.0, 6.4, 6.0}, 8, 16);  // Tobillo
        o.on(foot, kStrap).plate([=](double u, double v) { return shoe(-10 + 25 * u, 2 * kPi * v, 0); }, 9, 18, 0.35, true, sole(-10, 15));
        o.on(toes, kStrap).plate([=](double u, double v) { return shoe(11.5 + 14.5 * u, 2 * kPi * v, 0.2); }, 7, 18, 0.35, true, sole(11.5, 26));
        const auto scale = [&](OutfitBone bone, double y0, double y1, double extra) {
            const auto s = [=](double u, double v, double more) { return shoe(y0 + (y1 - y0) * u, 1.42 * (2 * v - 1), extra + more); };
            o.on(bone, kMetal).plate([=](double u, double v) { return s(u, v, 0); }, 4, 16, 0.3, false, sole(y0, y1));
            o.on(bone, kTrim).plate([=](double u, double v) { return s(0.84 + 0.17 * u, v, 0.2); }, 1, 16, 0.4, false, sole(y0, y1));
        };
        scale(foot, 1.0, 6.8, 1.05);
        scale(foot, 5.8, 11.4, 0.9);
        scale(foot, 10.4, 15.4, 0.75);
        scale(toes, 14.4, 25.6, 0.6);
    }
}

// ---- Ligera (Paola, 24 dic): mezcla de luchador y explorador. Cuero, tela y algo de bronce, sin nada que cuelgue. ----

constexpr auto kHood = OutfitPaint::Hood;
constexpr auto kHide = OutfitPaint::Leather;
constexpr auto kLinen = OutfitPaint::Tunic;
constexpr auto kHem = OutfitPaint::Trim;
constexpr auto kTrousers = OutfitPaint::Sack;
constexpr auto kWrap = OutfitPaint::Wrap;

// Lo que comparte con la mediana: la tela ceñida de debajo y, si se pide, el calzado (la ligera, sin sus láminas).
void borrow(Outfit& o, void (*build)(Outfit&), OutfitPaint padding, bool shoes, bool skirt = true) {
    Outfit medium;
    build(medium);
    for (OutfitPiece& p : medium.pieces) {
        const bool foot = p.bone == OutfitBone::FootLeft || p.bone == OutfitBone::FootRight || p.bone == OutfitBone::ToeLeft || p.bone == OutfitBone::ToeRight;
        if (!skirt && (p.bone == OutfitBone::ThighLeft || p.bone == OutfitBone::ThighRight)) continue;
        if (p.paint == kPadding) p.paint = !skirt && p.bone == OutfitBone::Pelvis ? kTrousers : padding;
        else if (!shoes || !foot || (padding != kPadding && p.paint != kStrap)) continue;
        o.pieces.push_back(std::move(p));
    }
}
P around(double z, double a, double extra, double power = 0.85) { return onSection(body(z), a, extra, power); }
double frontHalf(double x) { return std::asin(std::clamp(x / 18.5, -1.0, 1.0)); }

// Vendas: vueltas algo torcidas que se montan unas sobre otras.
void wraps(Outfit& o, OutfitBone bone, const Shell& s, double x0, double x1, int turns, double extra) {
    const double step = (x1 - x0) / turns;
    for (int i = 0; i < turns; ++i) {
        o.on(bone, kWrap).plate([=](double u, double v) {
            const double a = 2 * kPi * v, x = x0 + step * i + step * 1.25 * u + std::sin(a + i * 1.1);
            return s.at(x, a, extra + 0.35 * std::sin(kPi * u) + 0.12 * (i % 2));
        }, 3, 22, 0.35, true, [=](double) { return s.f.at(x0 + step * i, 0, 0); });
    }
}

void buildHood(Outfit& o) {
    // Arco de la cara: sube recto por un lado, rodea por arriba y baja por el otro.
    const auto arch = [](double v, double radius, double from) {
        const double leg = 172 - from, along = v * (2 * leg + kPi * radius);
        if (along < leg) return P{radius, 0, from + along};
        if (along > leg + kPi * radius) return P{-radius, 0, from + 2 * leg + kPi * radius - along};
        const double t = (along - leg) / radius;
        return P{radius * std::cos(t), 0, 172 + radius * std::sin(t) * 1.10};
    };
    // Pegada a la cabeza: en guardia, el puño queda a la altura de la sien y una capucha más honda lo cortaba.
    const auto cloth = [=](double u, double v) {
        const P rim = arch(v, 11.4, 154.5);
        const double back = std::max(0.0, u - 0.35) / 0.65, t = 0.5 * kPi * (1 - std::pow(1 - back, 1.5)), keep = std::cos(t), top = smooth((rim.z - 172) / 12), middle = 167;
        const double y = u < 0.35 ? 12.0 + 1.5 * top - 11.0 * u / 0.35 : 1.0 + 1.5 * top - 13.5 * std::sin(t);
        return P{rim.x * keep * (0.95 + 0.05 * smooth(u * 3)), y, middle + (rim.z - middle) * (rim.z > middle ? keep : 1.08 - 0.08 * keep)};
    };
    o.on(OutfitBone::Head, kHood).plate(cloth, 30, 48, 0.8, false, [](double u) { return P{0, 8 - 14 * u, 166}; });
    o.rope(OutfitBone::Head, kHood, [=](double v) { return add(cloth(0, v), {0, 0.1, 0}); }, [](double) { return 0.8; }, 40, 8);
    // Esclavina corta y cuello enrollado: van con el pecho, no con la cabeza.
    const auto axis = [](double u) { return middleOf(157 - 14 * u); };
    o.on(OutfitBone::Chest, kHood).plate([](double u, double v) {
        const double a = 2 * kPi * v, z = 157.5 - (7 + 7 * std::pow(std::abs(std::cos(a)), 3)) * std::pow(u, 1.25);
        return onSection(sectionAt({{158, 9.8, 9.0, -9.8}, {155, 11.8, 9.8, -11.6}, {152.5, 17.8, 11.0, -13.6}, {149, 21.0, 13.8, -15.8}, {144, 22.0, 17.2, -17.6}, {136, 22.0, 19.0, -18.0}}, z), a, 1.0 + 1.3 * u + 0.35 * std::sin(a * 9) * u, 0.88);
    }, 12, 60, 0.6, true, axis);
    o.rope(OutfitBone::Chest, kHood, [](double u) { const double a = 2 * kPi * u; return onSection({156.5 + 0.8 * std::cos(a), 11.0, 10.0, -11.0}, a, 1.0, 0.9); }, [](double) { return 1.8; }, 36, 9);
}

void buildVest(Outfit& o) {
    borrow(o, buildCuirass, kLinen, false, false);
    // Paño de lino delante; lo demás de la cadera es pantalón, para que al correr no asome tela clara.
    o.on(OutfitBone::Pelvis, kLinen).plate([](double u, double v) { return around(102 - 16.5 * u, -0.5 + v, 2.4 + 1.2 * u); }, 6, 12, 0.4, false, [](double) { return P{0, 0, 94}; });
    const auto axis = [](double from, double to) { return [=](double u) { return middleOf(from + (to - from) * u); }; };
    const auto top = [](double a) {
        const double w = wrapped(a), side = std::pow(std::abs(std::sin(w)), 1.6), front = std::max(0.0, std::cos(w));
        return 149 - 15.5 * side - 3.6 * front * bump(w, 0, 0.35);
    };
    o.on(OutfitBone::Chest, kHide).plate([=](double u, double v) { const double a = 2 * kPi * v, z = top(a); return around(z + (116 - z) * u, a, 1.7, 0.82); }, 14, 48, 0.5, true, axis(147, 116));
    o.on(OutfitBone::Waist, kHide).plate([](double u, double v) { return around(120 - 20 * u, 2 * kPi * v, 1.75, 0.86); }, 6, 48, 0.5, true, axis(120, 100));
    // Cierre cruzado: un solo borde en diagonal con dos broches.
    const auto seam = [](double u, double extra) { return around(145 - 33 * u, frontHalf(7.5 - 15 * u), extra, 0.86); };
    for (const auto& [bone, from, to] : {std::tuple{OutfitBone::Chest, 0.0, 0.86}, std::tuple{OutfitBone::Waist, 0.80, 1.0}}) {
        o.on(bone, kHem).plate([=, f = from, t = to](double u, double v) { return add(seam(f + (t - f) * u, 2.5), {2.6 * (v - 0.5), 0, 1.1 * (v - 0.5)}); }, 14, 2, 0.5, false, axis(145 - 33 * from, 145 - 33 * to));
    }
    for (const double u : {0.38, 0.62}) {
        const P p = seam(u, 2.9);
        o.stroke(OutfitBone::Chest, kTrousers, {add(p, {-3.6, -0.4, 0.9}), add(p, {3.6, -0.2, -0.9})}, {0, 1, 0}, 1.5, 0.5);
        o.ball(OutfitBone::Chest, kTrim, add(p, {0, 0.7, 0}), {1.25, 0.7, 1.25}, 6, 12);
    }
    // Faja estrecha con el cinturón encima y una bolsa pequeña detrás.
    for (int i = 0; i < 2; ++i) {
        o.on(OutfitBone::Waist, kWrap).plate([=](double u, double v) {
            const double a = 2 * kPi * v;
            return around(109.5 - 3.6 * i - 4.8 * u + 0.5 * std::sin(a + i * 2), a, 2.3 + 0.45 * std::sin(kPi * u) + 0.15 * i, 0.9);
        }, 3, 40, 0.4, true, axis(109 - 4 * i, 104 - 4 * i));
    }
    o.on(OutfitBone::Pelvis, kTrousers).plate([](double u, double v) { return around(105.2 - 3.4 * u, 2 * kPi * v, 5.0, 0.9); }, 2, 36, 0.6, true, axis(105, 101));
    const double front = around(103.5, 0, 5.5, 0.9).y;
    o.stroke(OutfitBone::Pelvis, kTrim, {{-2.4, front, 101.4}, {-2.4, front, 105.6}, {2.4, front, 105.6}, {2.4, front, 101.4}, {-2.4, front, 101.4}}, {0, 1, 0}, 0.8, 0.5);
    const P pouch = around(98.5, 2.2, 5.6);
    o.ball(OutfitBone::Pelvis, kHide, pouch, {3.4, 2.6, 3.6}, 10, 14);
    o.ball(OutfitBone::Pelvis, kTrim, add(pouch, {1.2, -2.2, 0.6}), {0.7, 0.7, 0.7});
    // Detrás del faldón, un paño de cuero fijo a la cadera: al correr las dos mitades se separan y se veía el pantalón.
    o.on(OutfitBone::Pelvis, kHide).plate([](double u, double v) { return around(104 - 21 * u, kPi + 2.1 * (2 * v - 1), 2.4 + 0.8 * u, 0.9); }, 8, 32, 0.5, false, axis(104, 83));
    // Faldón abierto por delante, cada mitad con su muslo. Por detrás una monta sobre la otra.
    for (const double side : {1.0, -1.0}) {
        const auto thigh = side > 0 ? OutfitBone::ThighLeft : OutfitBone::ThighRight;
        const auto skirt = [=](double u, double v, double extra) {
            const double a = 0.30 + 3.10 * v, z = 102 - (20 + 2.5 * std::sin(kPi * v)) * u;
            P p = around(std::max(86.0, z), side * a, extra + (0.10 + 0.10 * smooth((a - 1.7) / 0.8)) * (103 - z), 0.9);
            p.z = z;
            return p;
        };
        const auto centre = [=](double) { return P{side * 7.0, 1.5, 92}; };
        o.on(thigh, kHide).plate([=](double u, double v) { return skirt(u, v, side > 0 ? 4.4 : 3.6); }, 6, 28, 0.5, false, centre);
        o.on(thigh, kHem).plate([=](double u, double v) { return skirt(0.92 + 0.09 * u, v, side > 0 ? 4.75 : 3.95); }, 1, 28, 0.5, false, centre);
    }
}

void buildShoulderCaps(Outfit& o) {
    for (const double side : {1.0, -1.0}) {
        const auto bone = side > 0 ? OutfitBone::UpperarmLeft : OutfitBone::UpperarmRight;
        const Shell arm = upperArm(side);
        // La forma de la cúpula mediana, que ya cubre por arriba y por detrás con el brazo en movimiento, un poco más larga.
        const auto cap = [=](double u, double v, double extra) {
            const double x = -10.6 + 19.4 * u, along = std::max(0.0, 1 - (x + 10.6) / 14.4), round = std::sqrt(std::max(0.0, 1 - std::pow(along, 2.6)));
            const double a = -2.15 + 4.3 * v, c = std::cos(a), s = std::sin(a);
            const auto [out, in, front, back] = arm.radii(std::max(0.0, x));
            return arm.f.at(x, 1.4 * along + c * ((c > 0 ? out + 2.6 : in) * (0.55 + 0.45 * round) + extra), s * ((s > 0 ? front : back) + 1.9) * (0.30 + 0.70 * round) + s * extra);
        };
        const auto centre = [=](double u) { return arm.f.at(-6 + 12 * u, -2, 0); };
        o.on(bone, kHide).plate([=](double u, double v) {
            const P rim = cap(0.04, v, -0.5), core = arm.f.at(-9.6, 1.0, 0);
            return add(rim, mul(sub(core, rim), 0.97 * u));
        }, 4, 28, 0.2, false, [=](double) { return arm.f.at(6, 0, 0); });
        o.on(bone, kHide).plate([=](double u, double v) { return cap(u, v, 0); }, 14, 30, 0.6, false, centre);
        o.on(bone, kMetal).plate([=](double u, double v) { return cap(0.84 + 0.17 * u, v, 0.35); }, 2, 30, 0.6, false, centre);
        for (const double v : {0.22, 0.78}) o.on(bone, kTrim).rivet(cap(0.92, v, 0.5), unit(sub(cap(0.92, v, 1), arm.f.at(7, 0, 0))), 0.8);
    }
}

void buildVambraces(Outfit& o) {
    borrow(o, buildBracers, kLinen, false);
    for (const double side : {1.0, -1.0}) {
        const auto elbow = side > 0 ? OutfitBone::ElbowLeft : OutfitBone::ElbowRight;
        const Shell fore = forearm(side);
        // Codo de tela: aquí no hay codera que tape la articulación.
        o.ball(elbow, kLinen, {side * 35.6, -2.9, 120.8}, {7.0, 7.0, 7.2}, 10, 18);
        o.on(elbow, kLinen).plate([=](double u, double v) { return fore.at(0.5 + 7 * u, 2 * kPi * v, 1.5 - 0.6 * u); }, 4, 22, 0.3, true, [=](double) { return fore.f.at(3, 0, 0); });
        wraps(o, elbow, fore, 1.8, 9, 3, 1.1);
        o.on(elbow, kHide).plate([=](double u, double v) { return fore.at(6.5 + 11.7 * u, 2 * kPi * v, 1.5); }, 6, 22, 0.45, true, [=](double u) { return fore.f.at(6.5 + 11.5 * u, 0, 0); });
        lame(o, elbow, fore, 8.1, 16.8, -0.7, 0.7, 1.9, 0.0, false);
        for (const double x : {7.5, 15.2}) {
            o.on(elbow, kHem).plate([=](double u, double v) { return fore.at(x + 1.3 * u, 2 * kPi * v, 2.0); }, 1, 24, 0.45, true, [=](double) { return fore.f.at(x, 0, 0); });
        }
    }
}

void buildBoots(Outfit& o) {
    borrow(o, buildGreaves, kTrousers, true);
    for (const double side : {1.0, -1.0}) {
        const bool left = side > 0;
        const auto thigh = left ? OutfitBone::ThighLeft : OutfitBone::ThighRight;
        const auto calf = left ? OutfitBone::CalfLeft : OutfitBone::CalfRight;
        const Shell leg = upperLeg(side), shin = lowerLeg(side);
        // Pantalón con algo de vuelo, metido en la bota.
        o.on(thigh, kTrousers).plate([=](double u, double v) {
            const double a = 2 * kPi * v;
            return leg.at(-3 + 48 * u, a, 0.3 + 1.9 * smooth((u - 0.3) / 0.35) * (1 - 0.7 * smooth((u - 0.8) / 0.2)) + 0.25 * std::sin(a * 6 + u * 3) * u);
        }, 14, 40, 0.4, true, [=](double u) { return leg.f.at(-3 + 48 * u, 0, 2); });
        o.on(calf, kTrousers).plate([=](double u, double v) {
            const double a = 2 * kPi * v;
            return shin.at(1 + 9 * u, a, 1.0 * std::sqrt(std::max(0.0, 1 - std::pow(std::abs(2 * u - 0.9) / 1.12, 2.6))) + 0.3 + 0.25 * std::sin(a * 6));
        }, 9, 40, 0.4, true, [=](double u) { return shin.f.at(1 + 9 * u, 0, -1); });
        o.ball(calf, kTrousers, {side * 12.4, 1.8, 50.5}, {7.9, 9.4, 8.6}, 12, 22);  // Con la rodilla doblada se veía hueco
        o.ball(calf, kHide, {side * 12.4, 8.0, 50.5}, {6.2, 4.8, 6.8}, 10, 18);      // Rodillera cosida
        // Bota hasta media pantorrilla, vendas que asoman por arriba y espinillera pequeña.
        o.on(calf, kWrap).plate([=](double u, double v) { return shin.at(6.5 + 9 * u, 2 * kPi * v, 1.9); }, 3, 28, 0.3, true, [=](double) { return shin.f.at(11, 0, -2); });
        wraps(o, calf, shin, 7.5, 17, 4, 2.1);
        o.on(calf, kStrap).plate([=](double u, double v) { return shin.at(14 + 28 * u, 2 * kPi * v, 1.5 + 0.5 * std::pow(1 - u, 6)); }, 14, 28, 0.4, true, [=](double u) { return shin.f.at(14 + 28 * u, 0, -2); });
        o.ball(calf, kStrap, {side * 14.0, -0.8, 11.5}, {5.4, 6.6, 6.2}, 8, 16);
        o.on(calf, kTrousers).plate([=](double u, double v) { return shin.at(13.6 + 2.4 * u, 2 * kPi * v, 3.0); }, 1, 28, 0.5, true, [=](double) { return shin.f.at(14, 0, -2); });
        o.on(calf, kMetal).plate([=](double u, double v) {
            const double a = 0.5 * kPi - 0.62 + 1.24 * v;
            return shin.at(18 + 17 * u, a, 2.1 + 0.5 * bump(a, 0.5 * kPi, 0.2));
        }, 8, 12, 0.5, false, [=](double u) { return shin.f.at(18 + 17 * u, 0, -2); });
        for (const double x : {20.0, 32.0}) strap(o, calf, shin, x, 1.4, 2.75);
    }
}

// ---- Pesada (Paola, 24 dic): la mediana llevada a placas completas, con yelmo cerrado y cuello protegido. ----

// Lámina que da la vuelta entera o deja un hueco para doblar la articulación.
void plateRing(Outfit& o, OutfitBone bone, const Shell& s, double x0, double x1, double extra, double flare) { lame(o, bone, s, x0, x1, -kPi, kPi, extra, flare); }

void buildGreatHelm(Outfit& o) {
    const auto head = OutfitBone::Head;
    const auto skull = [](double a, double z, double extra) {
        return onSection(sectionAt({{184.6, 0.0, 3.4, 2.4}, {183.6, 5.6, 8.8, -3.2}, {181.0, 8.2, 12.4, -6.8}, {177, 9.9, 14.6, -9.4}, {171, 10.6, 15.9, -10.5}, {164, 10.6, 15.8, -10.4}, {156, 9.8, 15.2, -9.2}, {150, 9.6, 14.6, -9.0}}, z), a, extra, 0.92);
    };
    const auto inside = [](double) { return P{0, 2.8, 167}; };
    o.on(head, kMetal).plate([=](double u, double v) { return skull(2 * kPi * v, 185.0 - 12.0 * std::pow(u, 1.5), 0.5); }, 12, 44, 0.6, true, inside);
    o.on(head, OutfitPaint::Shadow).plate([=](double u, double v) { return skull(1.3 * (2 * v - 1), 173.5 - 6.5 * u, 0.3); }, 3, 24, 0.4, false, inside);  // Fondo de la ranura
    // Visera en proa: deja una ranura para los ojos y baja hasta la gola.
    const auto prow = [=](double a, double z, double extra) { return skull(a, z, 0.6 + extra + 1.5 * bump(wrapped(a), 0, 0.42) * (1 - 0.35 * std::abs(z - 164) / 8)); };
    o.on(head, kMetal).plate([=](double u, double v) {
        const double a = 2 * kPi * v, w = std::abs(wrapped(a)), z0 = w < 1.25 ? 169.6 - 1.6 * bump(w, 0, 0.3) : 173.2;
        return prow(a, z0 + (154.0 - z0) * u - 1.5 * u * bump(w, 0, 0.5), 0);
    }, 10, 72, 0.6, true, inside);
    o.on(head, kTrim).plate([=](double u, double v) { return prow(2 * kPi * v, 174.4 - 2.2 * u, 0.4); }, 2, 60, 0.6, true, inside);
    for (const double side : {1.0, -1.0}) {
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 2; ++j) o.ball(head, OutfitPaint::Shadow, prow(side * (0.42 + 0.2 * i), 163.5 - 3.0 * j, 0.35), {0.6, 0.6, 0.9}, 5, 8);  // Respiraderos
        }
    }
    o.rope(head, kTrim, [](double u) {
        const double t = kPi * (0.05 + 0.9 * u), c = std::cos(t), z = 173 + 13 * std::pow(std::sin(t), 0.62);
        const Section s = sectionAt({{184.6, 0, 3.4, 2.4}, {183.6, 0, 8.8, -3.2}, {181, 0, 12.4, -6.8}, {177, 0, 14.6, -9.4}, {171, 0, 15.9, -10.5}}, z);
        return P{0, c > 0 ? s.front + 0.9 : s.back - 0.9, z};
    }, [](double u) { return 0.5 + 0.9 * std::sin(kPi * u); }, 24, 9);
}

void buildPlate(Outfit& o) {
    borrow(o, buildCuirass, kPadding, false);
    const auto chest = OutfitBone::Chest;
    const auto axis = [](double from, double to) { return [=](double u) { return middleOf(from + (to - from) * u); }; };
    // Gola de tres láminas.
    for (int i = 0; i < 3; ++i) {
        o.on(chest, i == 0 ? kTrim : kMetal).plate([=](double u, double v) {
            return onSection(sectionAt({{160, 12.6, 12.6, -12.4}, {156, 13.4, 13.2, -12.8}, {152, 16.8, 14.4, -14.0}, {148, 20, 16.0, -15.2}}, 159.5 - 3.6 * i - 4.4 * u), 2 * kPi * v, 0.6 * i, 0.92);
        }, 3, 44, 0.6, true, axis(159, 148));
    }
    // Peto abombado con arista.
    const auto plate = [](double a, double z, double extra) {
        const double w = wrapped(a);
        return around(z, a, 3.0 + extra + 2.6 * std::max(0.0, std::cos(w)) * bump(z, 126, 13) + 0.9 * bump(w, 0, 0.1), 0.84);
    };
    const auto top = [](double a) { return 151.5 - 13.5 * std::pow(std::abs(std::sin(wrapped(a))), 1.8); };
    o.on(chest, kMetal).plate([=](double u, double v) { const double a = 2 * kPi * v; return plate(a, top(a) + (114 - top(a)) * u, 0); }, 16, 52, 0.6, true, axis(148, 114));
    o.rope(chest, kTrim, [=](double u) { return plate(2 * kPi * u, top(2 * kPi * u), 0.1); }, [](double) { return 0.95; }, 56, 7);
    o.on(chest, kTrim).plate([=](double u, double v) { return plate(2 * kPi * v, 116.2 - 2.4 * u, 0.5); }, 1, 52, 0.6, true, axis(116, 114));
    for (const double a : {0.55, 0.95, -0.55, -0.95}) o.on(chest, kTrim).rivet(plate(a, 121, 0.2), unit(sub(plate(a, 121, 0.2), middleOf(121))), 0.9);
    for (int i = 0; i < 3; ++i) {
        const double z0 = 115.5 - 4.6 * i, z1 = z0 - 6;
        o.on(OutfitBone::Waist, kMetal).plate([=](double u, double v) { return around(z0 + (z1 - z0) * u, 2 * kPi * v, 2.9 + 0.3 * i + 0.4 * u, 0.88); }, 3, 44, 0.5, true, axis(z0, z1));
        o.on(OutfitBone::Waist, kTrim).plate([=](double u, double v) { return around(z1 + 0.9 - 1.1 * u, 2 * kPi * v, 3.5 + 0.3 * i, 0.88); }, 1, 44, 0.5, true, axis(z1 + 1, z1));
    }
    // Detrás del faldón, láminas fijas a la cadera: al correr las dos mitades se separan y se veía la tela.
    for (int i = 0; i < 4; ++i) {
        const double z0 = 104.5 - 5.2 * i, z1 = z0 - 6.2;
        o.on(OutfitBone::Pelvis, kMetal).plate([=](double u, double v) { return around(z0 + (z1 - z0) * u, kPi + 2.1 * (2 * v - 1), 2.3 + 0.2 * i + 0.4 * u, 0.9); }, 3, 32, 0.5, false, axis(z0, z1));
        o.on(OutfitBone::Pelvis, kTrim).plate([=](double u, double v) { return around(z1 + 0.9 - 1.1 * u, kPi + 2.1 * (2 * v - 1), 2.9 + 0.2 * i, 0.9); }, 1, 32, 0.5, false, axis(z1 + 1, z1));
    }
    // Faldón de cinco láminas por muslo.
    for (const double side : {1.0, -1.0}) {
        const auto thigh = side > 0 ? OutfitBone::ThighLeft : OutfitBone::ThighRight;
        const auto hip = [=](double z, double a, double extra) {
            P p = around(std::max(86.0, z), side * a, extra + (0.10 + 0.10 * smooth((a - 1.7) / 0.8)) * (103 - z), 0.9);
            p.z = z;
            return p;
        };
        const auto centre = [=](double) { return P{side * 7.0, 1.5, 92}; };
        for (int i = 0; i < 5; ++i) {
            const double z0 = 101.5 - 4.7 * i, z1 = z0 - 6, a0 = 0.10 + 0.02 * i, a1 = 3.36, over = side > 0 ? 0.8 : 0.0;
            o.on(thigh, kMetal).plate([=](double u, double v) { return hip(z0 + (z1 - z0) * u, a0 + (a1 - a0) * v, 3.8 + over + 0.3 * u); }, 3, 30, 0.5, false, centre);
            o.on(thigh, kTrim).plate([=](double u, double v) { return hip(z1 + 0.9 - 1.1 * u, a0 + (a1 - a0) * v, 4.4 + over); }, 1, 30, 0.5, false, centre);
        }
    }
}

void buildGreatPauldrons(Outfit& o) {
    for (const double side : {1.0, -1.0}) {
        const auto bone = side > 0 ? OutfitBone::UpperarmLeft : OutfitBone::UpperarmRight;
        const Shell arm = upperArm(side);
        const auto dome = [=](double u, double v, double extra) {
            const double x = -13 + 20 * u, round = std::sqrt(std::max(0.0, 1 - std::pow(1 - u, 2.4)));
            const double a = -2.3 + 4.6 * v, c = std::cos(a), s = std::sin(a);
            const auto [out, in, front, back] = arm.radii(std::max(0.0, x));
            return arm.f.at(x, 2.0 * (1 - u) + c * ((c > 0 ? out + 6.2 : in + 0.5) * (0.5 + 0.5 * round) + extra), s * (((s > 0 ? front : back) + 4.4) * (0.35 + 0.65 * round) + extra));
        };
        const auto axis = [=](double u) { return arm.f.at(-7 + 12 * u, -2, 0); };
        o.on(bone, kMetal).plate([=](double u, double v) { return dome(u, v, 0); }, 13, 32, 0.6, false, axis);
        for (const double u0 : {0.92, 0.52}) o.on(bone, kTrim).plate([=](double u, double v) { return dome(u0 + 0.08 * u, v, 0.35); }, 1, 32, 0.7, false, axis);
        o.on(bone, kPadding).plate([=](double u, double v) {
            const P rim = dome(0.05, v, -0.6), core = arm.f.at(-8, 1, 0);
            return add(rim, mul(sub(core, rim), 0.97 * u));
        }, 4, 30, 0.2, false, [=](double) { return arm.f.at(6, 0, 0); });
        o.ball(bone, kPadding, {side * 20.6, -2.6, 146.5}, {8.4, 11.8, 9.8}, 10, 18);  // Con el brazo arriba se veía hueca
        lame(o, bone, arm, 4.5, 11, -1.95, 1.95, 4.0, 0.4);
        lame(o, bone, arm, 9.2, 15, -1.85, 1.85, 3.2, 0.4);
        // Guardacuello: va con el pecho para no girar hacia la cara al levantar el brazo.
        const auto guard = [=](double u, double v) {
            const double a = -1.25 + 2.5 * v, tall = 5.0 * std::pow(std::cos(a * 1.12), 0.8), up = -9.0 + (tall + 9.0) * u, low = std::max(0.0, -up);
            P p = add(dome(0.16, 0.5 + a / 4.6, -0.5), {-side * (0.24 * std::max(0.0, up) + 0.15 * low), 0, up});
            p.y = -2.5 + (p.y + 2.5) * (0.93 - 0.03 * low);  // La base entra en la hombrera; si no, asomaba dentada
            return p;
        };
        o.on(OutfitBone::Chest, kMetal).plate(guard, 8, 20, 0.7, false, [=](double) { return P{side * 34, -2, 150}; });
        o.rope(OutfitBone::Chest, kTrim, [=](double u) { return guard(1, u); }, [](double) { return 0.6; }, 22, 7);
    }
}

void buildPlateArms(Outfit& o) {
    borrow(o, buildBracers, kPadding, false);
    for (const double side : {1.0, -1.0}) {
        const auto upper = side > 0 ? OutfitBone::UpperarmLeft : OutfitBone::UpperarmRight;
        const auto elbow = side > 0 ? OutfitBone::ElbowLeft : OutfitBone::ElbowRight;
        const Shell arm = upperArm(side), fore = forearm(side);
        plateRing(o, upper, arm, 13, 19.5, 2.4, 0.4);
        plateRing(o, upper, arm, 18.2, 24, 2.1, 0.3);
        lame(o, elbow, fore, 3.2, 10, -kPi, 1.05, 2.2, 0.2);  // El hueco de dentro del codo queda libre
        plateRing(o, elbow, fore, 9, 18, 1.6, 0.3);  // Ceñido: en la guardia en X se cruza con el otro
        const P tip = unit({side * 0.62, -0.74, -0.1}), at = add({side * 35.2, -2.6, 121}, mul(tip, 1.5));
        o.ball(elbow, kMetal, at, {8.7, 8.7, 8.4}, 12, 24);
        o.on(elbow, kTrim).rivet(add(at, mul(tip, 8.4)), tip, 2.2);
    }
}

void buildPlateLegs(Outfit& o) {
    borrow(o, buildGreaves, kPadding, true);
    for (const double side : {1.0, -1.0}) {
        const auto thigh = side > 0 ? OutfitBone::ThighLeft : OutfitBone::ThighRight;
        const auto calf = side > 0 ? OutfitBone::CalfLeft : OutfitBone::CalfRight;
        const Shell leg = upperLeg(side), shin = lowerLeg(side);
        const double front = 0.5 * kPi;
        plateRing(o, thigh, leg, 14, 24, 2.2, 0.2);
        plateRing(o, thigh, leg, 22.8, 32, 2.1, 0.2);
        lame(o, thigh, leg, 30.8, 39, front - 1.75, front + 1.75, 1.9, 0.3);  // Corva libre para doblar la rodilla
        o.ball(side > 0 ? OutfitBone::FootLeft : OutfitBone::FootRight, kMetal, {side * 14.0, -5.6, 7.0}, {5.2, 5.6, 5.6}, 8, 16);  // Talón
        plateRing(o, calf, shin, 7, 38, 2.1, 0.9);
        o.ball(calf, kMetal, {side * 12.4, 5.0, 51}, {8.9, 8.8, 9.2}, 12, 24);
        o.ball(calf, kTrim, {side * 12.4, 13.4, 51}, {2.4, 1.2, 2.4}, 8, 16);
        o.on(calf, kTrim).plate([=](double u, double v) {
            const double b = 2 * kPi * v;
            return P{side * 12.4 + 9.15 * std::cos(b), 5.0 + 1.2 * u, 51 + 9.45 * std::sin(b)};
        }, 1, 28, 0.6, true, [=](double) { return P{side * 12.4, 5, 51}; });
    }
}
} // namespace

std::vector<OutfitPiece> buildArmour(GearSlot slot, ArmourStyle style) {
    Outfit o;
    if (style == ArmourStyle::Light) {
        switch (slot) {
            case GearSlot::Head: buildHood(o); break;
            case GearSlot::Shoulders: buildShoulderCaps(o); break;
            case GearSlot::Chest: buildVest(o); break;
            case GearSlot::Arms: buildVambraces(o); break;
            case GearSlot::Legs: buildBoots(o); break;
            default: break;
        }
        return std::move(o.pieces);
    }
    if (style == ArmourStyle::Heavy) {
        switch (slot) {
            case GearSlot::Head: buildGreatHelm(o); break;
            case GearSlot::Shoulders: buildGreatPauldrons(o); break;
            case GearSlot::Chest: buildPlate(o); break;
            case GearSlot::Arms: buildPlateArms(o); break;
            case GearSlot::Legs: buildPlateLegs(o); break;
            default: break;
        }
        return std::move(o.pieces);
    }
    switch (slot) {
        case GearSlot::Head: buildHelm(o); break;
        case GearSlot::Shoulders: buildPauldrons(o); break;
        case GearSlot::Chest: buildCuirass(o); break;
        case GearSlot::Arms: buildBracers(o); break;
        case GearSlot::Legs: buildGreaves(o); break;
        default: break;
    }
    return std::move(o.pieces);
}

} // namespace forge
