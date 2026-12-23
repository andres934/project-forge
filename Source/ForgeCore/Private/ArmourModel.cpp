#include "forge/ArmourModel.h"

#include "OutfitBuilder.h"

namespace forge {

using namespace model;

OutfitLook armourLook(int tier, OutfitPaint paint) {
    const bool steel = tier >= 2;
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

        const Shell fore{limb(side, {35, -1.9, 120.9}, {47.8, 15.7, 104.5}), [](double x) {
            const double t = std::clamp(x / 27.2, 0.0, 1.0);
            return std::array<double, 4>{5.1 - 1.5 * t, 5.9 - 2.0 * t, 4.8 - 1.0 * t, 5.7 - 1.5 * t};
        }};
        o.on(elbow, kPadding).plate([=](double u, double v) { return fore.at(1.5 + 12.5 * u, 2 * kPi * v, 0.75); }, 5, 22, 0.3, true, [=](double u) { return fore.f.at(1.5 + 12.5 * u, 0, 0); });
        // Codo y rodilla llevan una bola de acolchado: al doblarse no se abre hueco.
        o.ball(elbow, kPadding, fore.f.at(0.2, -0.4, -0.6), {6.5, 6.6, 6.6}, 8, 16);
        // El hueco de dentro del codo queda libre: el brazo se dobla hacia delante.
        lame(o, elbow, fore, 3.0, 8.6, -kPi, 1.05, 1.0, 0.1);
        lame(o, elbow, fore, 7.6, 13.0, -kPi, kPi, 0.75, 0.1);
        // Codera: concha con nervio, hacia atrás y hacia fuera.
        const P tip = unit({side * 0.62, -0.74, -0.10}), at{side * 35.2, -2.6, 121.0};
        const Frame cup = makeFrame(at, add(at, tip), {0, 0, 1}, {side, 0, 0});
        const auto shell = [=](double u, double v, double extra) {
            const double a = 0.5 * kPi * u, b = 2 * kPi * v;
            return cup.at((7.6 + extra) * std::cos(a) - 0.6, (6.7 + extra) * std::sin(a) * std::cos(b), (7.2 + extra) * std::sin(a) * std::sin(b));
        };
        const auto centre = [=](double) { return cup.at(-1, 0, 0); };
        o.on(elbow, kMetal).plate([=](double u, double v) { return shell(0.02 + 0.98 * u, v, 0); }, 8, 24, 0.4, true, centre);
        o.on(elbow, kTrim).plate([=](double u, double v) { return shell(0.92 + 0.09 * u, v, 0.25); }, 1, 24, 0.5, true, centre);
        o.on(elbow, kTrim).rivet(shell(0.0, 0, 0), tip, 1.5);
    }
}

// ---- Grebas: quijote, rodillera, espinillera y escarpe. ----

void buildGreaves(Outfit& o) {
    for (const double side : {1.0, -1.0}) {
        const bool left = side > 0;
        const auto thigh = left ? OutfitBone::ThighLeft : OutfitBone::ThighRight;
        const auto calf = left ? OutfitBone::CalfLeft : OutfitBone::CalfRight;
        const double front = 0.5 * kPi;
        const Shell leg{limb(side, {9.8, 0, 94}, {12.3, 2.6, 50.3}), [](double x) {
            const Section s = sectionAt({{44, 5.4, 7.0, -6.4}, {38, 6.2, 9.2, -5.2}, {30, 7.8, 11.0, -5.8}, {22, 8.7, 12.2, -6.4}, {14, 9.3, 13.0, -7.6}, {8, 9.8, 13.2, -9.8}, {4, 9.6, 13.0, -11.4}}, x);
            return std::array<double, 4>{s.width, s.width * 0.98, s.front, -s.back};
        }};
        o.on(thigh, kPadding).plate([=](double u, double v) { return leg.at(5 + 39 * u, 2 * kPi * v, 0.9); }, 11, 28, 0.3, true, [=](double u) { return leg.f.at(5 + 39 * u, 0, 2); });
        lame(o, thigh, leg, 19.0, 31.0, front - 1.75, front + 1.45, 1.2, 0.0);
        lame(o, thigh, leg, 29.4, 37.4, front - 1.75, front + 1.45, 0.95, 0.15);
        for (const double x : {22.0, 32.6}) strap(o, thigh, leg, x, 2.0, 0.75);

        const Shell shin{limb(side, {12.3, 2.6, 50.3}, {14.1, -1.0, 8.2}), [](double x) {
            const Section s = sectionAt({{42, 4.6, 5.6, -4.6}, {37, 4.1, 4.2, -5.4}, {30, 5.4, 3.7, -8.2}, {22, 6.8, 3.9, -10.6}, {16, 7.3, 4.5, -11.4}, {8, 6.7, 5.7, -9.8}, {0, 6.0, 6.8, -7.4}}, x);
            return std::array<double, 4>{s.width, s.width * 0.88, s.front, -s.back};
        }};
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
} // namespace

std::vector<OutfitPiece> buildArmour(GearSlot slot) {
    Outfit o;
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
