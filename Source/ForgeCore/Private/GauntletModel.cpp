#include "forge/GauntletModel.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace forge {

namespace {
using P = ModelPoint;
constexpr double kPi = 3.14159265358979323846;

P add(const P& a, const P& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
P sub(const P& a, const P& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
P mul(const P& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(const P& a, const P& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
P cross(const P& a, const P& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(const P& a) { return std::sqrt(dot(a, a)); }
P unit(const P& a, const P& fallback = {1, 0, 0}) {
    const double n = length(a);
    return n > 1e-6 ? mul(a, 1.0 / n) : fallback;
}
double smooth(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

// Ejes de una pieza: x a lo largo del hueso, y hacia el lado del pulgar y z hacia el dorso.
struct Frame {
    P origin, x, y, z;
    P at(double a, double b, double c) const { return add(origin, add(mul(x, a), add(mul(y, b), mul(z, c)))); }
};
Frame makeFrame(const P& from, const P& to, const P& dorsal, const P& side) {
    Frame f;
    f.origin = from;
    f.x = unit(sub(to, from));
    f.z = unit(sub(dorsal, mul(f.x, dot(dorsal, f.x))), {0, 0, 1});
    f.y = cross(f.z, f.x);
    if (dot(f.y, side) < 0) f.y = mul(f.y, -1);  // La otra mano es su espejo
    return f;
}

// Superficie en rejilla: u a lo largo y v alrededor. Devuelve el punto exterior.
using Surface = std::function<P(double, double)>;

class Builder {
public:
    explicit Builder(GauntletPiece& piece) : out_(piece) {}

    // Lámina con grosor: cara de fuera, cara de dentro y cantos. centre indica hacia dónde queda «dentro».
    void plate(const Surface& surface, int nu, int nv, double thickness, bool closed, const std::function<P(double)>& centre) {
        const auto grid = [&](int i, int j) { return surface(static_cast<double>(i) / nu, static_cast<double>(j) / nv); };
        std::vector<P> outer, normal, inner;
        for (int i = 0; i <= nu; ++i) {
            const P c = centre(static_cast<double>(i) / nu);
            for (int j = 0; j <= nv; ++j) {
                const auto wrap = [&](int k) { return closed ? (k + nv) % nv : std::clamp(k, 0, nv); };
                const P du = sub(grid(std::min(i + 1, nu), j), grid(std::max(i - 1, 0), j));
                const P dv = sub(grid(i, wrap(j + 1)), grid(i, wrap(j - 1)));
                const P p = grid(i, j);
                P n = unit(cross(du, dv), unit(sub(p, c)));
                if (dot(n, sub(p, c)) < 0) n = mul(n, -1);
                outer.push_back(p);
                normal.push_back(n);
                inner.push_back(sub(p, mul(n, thickness)));
            }
        }
        const auto id = [nv](int i, int j) { return static_cast<std::size_t>(i * (nv + 1) + j); };
        const auto edge = [&](int i, int j) { 
            if (i == 0) return 0.12;  // El borde de atrás queda metido bajo la pieza anterior
            return i == nu || (!closed && (j == 0 || j == nv)) ? 0.9 : 0.5;
        };
        const int first = static_cast<int>(out_.vertices.size());
        for (int i = 0; i <= nu; ++i) {
            for (int j = 0; j <= nv; ++j) push(outer[id(i, j)], normal[id(i, j)], edge(i, j));
        }
        const int second = static_cast<int>(out_.vertices.size());
        for (int i = 0; i <= nu; ++i) {
            for (int j = 0; j <= nv; ++j) push(inner[id(i, j)], mul(normal[id(i, j)], -1), 0.05);
        }
        for (int i = 0; i < nu; ++i) {
            for (int j = 0; j < nv; ++j) {
                for (int base : {first, second}) {
                    const int a = base + static_cast<int>(id(i, j)), b = base + static_cast<int>(id(i + 1, j));
                    const int c = base + static_cast<int>(id(i + 1, j + 1)), d = base + static_cast<int>(id(i, j + 1));
                    face(a, b, c);
                    face(a, c, d);
                }
            }
        }
        // Cantos: con sus propios vértices para que se vean afilados.
        const auto rim = [&](int i0, int j0, int i1, int j1, const P& away) {
            const P a = outer[id(i0, j0)], b = outer[id(i1, j1)], c = inner[id(i1, j1)], d = inner[id(i0, j0)];
            P n = unit(cross(sub(b, a), sub(d, a)));
            if (dot(n, away) < 0) n = mul(n, -1);
            const int k = static_cast<int>(out_.vertices.size());
            for (const P& p : {a, b, c, d}) push(p, n, 1.0);
            face(k, k + 1, k + 2);
            face(k, k + 2, k + 3);
        };
        for (int j = 0; j < nv; ++j) {
            rim(0, j, 0, j + 1, sub(outer[id(0, j)], outer[id(1, j)]));
            rim(nu, j, nu, j + 1, sub(outer[id(nu, j)], outer[id(nu - 1, j)]));
        }
        for (int i = 0; i < nu && !closed; ++i) {
            rim(i, 0, i + 1, 0, sub(outer[id(i, 0)], outer[id(i, 1)]));
            rim(i, nv, i + 1, nv, sub(outer[id(i, nv)], outer[id(i, nv - 1)]));
        }
    }

    // Remache: media esfera achatada.
    void rivet(const P& at, const P& normal, double radius) {
        const P z = unit(normal);
        const P x = unit(cross(z, std::abs(z.x) < 0.9 ? P{1, 0, 0} : P{0, 1, 0}));
        const P y = cross(z, x);
        constexpr int kRings = 3, kSides = 10;
        const int first = static_cast<int>(out_.vertices.size());
        for (int i = 0; i <= kRings; ++i) {
            const double a = 0.5 * kPi * i / kRings;
            for (int j = 0; j <= kSides; ++j) {
                const double b = 2 * kPi * j / kSides;
                const P side = add(mul(x, std::cos(b)), mul(y, std::sin(b)));
                push(add(at, add(mul(side, radius * std::cos(a)), mul(z, radius * 0.65 * std::sin(a)))),
                     unit(add(mul(side, std::cos(a)), mul(z, std::sin(a) + 0.05))), 0.35 + 0.6 * i / kRings);
            }
        }
        for (int i = 0; i < kRings; ++i) {
            for (int j = 0; j < kSides; ++j) {
                const int a = first + i * (kSides + 1) + j, b = a + 1, c = b + kSides + 1, d = a + kSides + 1;
                face(a, b, c);
                if (i + 1 < kRings) face(a, c, d);  // En la punta los dos de arriba coinciden
            }
        }
    }

private:
    void push(const P& p, const P& n, double wear) {
        out_.vertices.push_back(p);
        out_.normals.push_back(n);
        out_.wear.push_back(wear);
    }
    // Orienta el triángulo según sus normales; así vale igual para la mano espejo.
    void face(int a, int b, int c) {
        const auto v = [&](int i) { return out_.vertices[static_cast<std::size_t>(i)]; };
        const auto n = [&](int i) { return out_.normals[static_cast<std::size_t>(i)]; };
        const P area = cross(sub(v(b), v(a)), sub(v(c), v(a)));
        if (length(area) < 1e-9) return;
        const bool flip = dot(area, add(n(a), add(n(b), n(c)))) < 0;
        out_.triangles.insert(out_.triangles.end(), {a, flip ? c : b, flip ? b : c});
    }

    GauntletPiece& out_;
};

// Punto del contorno de la mano o de un dedo: elipse algo cuadrada; v = 0,5 es el dorso y los extremos bajan por los lados.
P arc(double halfWidth, double height, double sweep, double v) {
    const double a = (v - 0.5) * sweep;
    const auto shape = [](double s) { return std::copysign(std::pow(std::abs(s), 0.8), s); };
    return {0, halfWidth * shape(std::sin(a)), height * shape(std::cos(a))};
}
} // namespace

std::vector<GauntletPiece> buildArticulatedGauntlet(const HandJoints& hand, const GauntletStyle& style) {
    std::vector<GauntletPiece> out;
    const auto piece = [&out](int bone, GauntletPaint paint) -> GauntletPiece& {
        out.push_back({});
        out.back().bone = bone;
        out.back().paint = paint;
        return out.back();
    };
    const double t = style.thickness, gap = style.clearance + style.thickness;

    // El dorso es el lado contrario al que se doblan los dedos.
    const P index = hand.fingers[0][0], pinky = hand.fingers[3][0];
    const P knuckles = mul(add(index, pinky), 0.5);
    const P side = unit(sub(index, pinky));
    P dorsal = unit(cross(sub(knuckles, hand.wrist), side), {0, 0, 1});
    double curl = 0;
    for (const auto& finger : hand.fingers) curl += dot(sub(finger[2], finger[0]), dorsal);
    if (curl > 0) dorsal = mul(dorsal, -1);

    const Frame h = makeFrame(hand.wrist, knuckles, dorsal, side);
    const double handLength = length(sub(knuckles, hand.wrist));
    const double span = length(sub(index, pinky));
    const double halfHand = span * 0.5 + style.fingerRadius + gap;

    // ---- Puño acampanado: tubo entero alrededor del antebrazo, estrecho en la muñeca y abierto hacia el codo.
    {
        const Frame f = makeFrame(hand.wrist, hand.elbow, dorsal, side);
        const double from = -0.6, to = std::min(style.cuffLength, length(sub(hand.elbow, hand.wrist)) * 0.7);
        const auto ring = [&, f](double s, double extra) {
            const double open = smooth(s) * 0.55 + s * s * 0.45;
            const double w = style.wristWidth + gap + style.cuffFlare * open + extra;
            const double z = style.wristHeight + gap + style.cuffFlare * open + extra;
            return [=](double v) {
                const double a = 2 * kPi * v;
                return f.at(from + (to - from) * s, w * std::sin(a), z * std::cos(a));
            };
        };
        const auto axis = [&, f](double s) { return f.at(from + (to - from) * s, 0, 0); };
        Builder metal(piece(kGauntletForearm, GauntletPaint::Metal));
        metal.plate([&](double u, double v) { return ring(u, 0)(v); }, 14, 36, t, true, axis);
        Builder trim(piece(kGauntletForearm, GauntletPaint::Trim));
        // Reborde y ceñidor: aros un poco por encima de la chapa.
        for (const auto& [a, b, rise] : {std::array<double, 3>{0.93, 1.015, 0.2}, std::array<double, 3>{0.13, 0.19, 0.14}}) {
            trim.plate([&, a = a, b = b, rise = rise](double u, double v) { return ring(a + (b - a) * u, rise * std::sin(kPi * (0.2 + 0.6 * u)))(v); }, 4, 36,
                       t * 1.4, true, [&, a = a, b = b](double u) { return axis(a + (b - a) * u); });
        }
        if (style.rivets) {
            for (int i = 0; i < 6; ++i) {
                const double v = (i + 0.5) / 6.0;
                const P p = ring(0.85, 0)(v);
                trim.rivet(p, sub(p, axis(0.85)), 0.42);
            }
        }
    }

    // ---- Dorso: láminas solapadas; cada una asoma por debajo de la siguiente hacia los nudillos.
    const auto handWidth = [&](double s) { return style.wristWidth + gap * 0.4 + (halfHand - style.wristWidth - gap * 0.4) * smooth(s); };
    const auto handHeight = [&](double s) { return style.wristHeight * 0.85 + gap + (style.handHeight - style.wristHeight * 0.85) * smooth(s); };
    {
        Builder metal(piece(kGauntletHand, GauntletPaint::Metal));
        const int lames = std::max(1, style.handLames);
        const double from = -0.04, to = 0.81, step = (to - from) / lames;
        for (int i = 0; i < lames; ++i) {
            const double a = from + step * i, b = a + step * 1.28;
            metal.plate([&, a, b, i](double u, double v) {
                const double s = a + (b - a) * u;
                // El canto de delante monta sobre la lámina siguiente; la primera nace metida bajo el puño.
                const double lift = 0.48 * (i == 0 ? std::max(0.0, (u - 0.4) / 0.6) : u);
                P p = arc(handWidth(s) + lift, handHeight(s) + lift, 2.7, v);
                // Borde delantero en curva, como en la lámina de diseño.
                const double bow = 0.35 * std::cos((v - 0.5) * 2.7);
                return h.at(s * handLength + bow * u, p.y, p.z);
            }, 5, 22, t, false, [&, a, b](double u) { return h.at((a + (b - a) * u) * handLength, 0, -0.6); });
        }
    }
    // ---- Nudillera: sigue la línea de los nudillos, con un relieve en cada uno.
    {
        GauntletPiece& bar = piece(kGauntletHand, GauntletPaint::Trim);
        Builder trim(bar);
        std::array<P, 4> joint{};
        for (std::size_t i = 0; i < 4; ++i) {
            const P d = sub(hand.fingers[i][0], h.origin);
            joint[i] = {dot(d, h.x), dot(d, h.y), dot(d, h.z)};
        }
        const auto line = [&](double y) {  // x y z de los nudillos a esa altura del canto de la mano
            const double k = std::clamp((joint[0].y - y) / std::max(1e-6, joint[0].y - joint[3].y), 0.0, 1.0) * 3;
            const std::size_t i = std::min<std::size_t>(2, static_cast<std::size_t>(k));
            const double q = smooth(k - static_cast<double>(i));
            return P{joint[i].x + (joint[i + 1].x - joint[i].x) * q, y, joint[i].z + (joint[i + 1].z - joint[i].z) * q};
        };
        const double height = style.fingerRadius + gap + 0.42;
        const auto surface = [&](double u, double v) {
            const double sweep = 2.5, a = (v - 0.5) * sweep;
            const double y = (halfHand + 0.12) * std::sin(a) / std::sin(sweep * 0.5) + (joint[0].y + joint[3].y) * 0.5;
            const P base = line(y);
            double bump = 0;
            for (const P& j : joint) bump += std::exp(-std::pow((y - j.y) / (span * 0.13), 2));
            const double end = std::pow(std::abs(v - 0.5) * 2, 3);
            const double along = -0.1 + (-1.25 + 2.5 * u) * (1 - 0.4 * end);  // De detrás a delante del nudillo
            const double crown = std::cos((u - 0.42) * 2.0);
            const double fall = std::pow(std::abs(v - 0.5) * 2, 4) * (height + 0.25);  // Cae por los lados
            return h.at(base.x + along, y, base.z + height * (0.62 + 0.38 * crown) + style.knuckleBump * bump * crown - fall);
        };
        trim.plate(surface, 8, 40, t * 1.5, false, [&](double u) { return h.at(line(0).x - 1.35 + 2.5 * u, 0, -1.2); });
    }

    // ---- Dedos y pulgar: media caña por falange, con la articulación libre.
    const auto segment = [&](int bone, const P& from, const P& to, const P& up, const P& across, double radius, double start, double end, bool tip) {
        const Frame f = makeFrame(from, to, up, across);
        const double len = length(sub(to, from));
        Builder metal(piece(bone, GauntletPaint::Metal));
        metal.plate([&, f](double u, double v) {
            const double s = start + (end - start) * u;
            // Un poco más ancha por detrás, para montar sobre la falange anterior; la punta se cierra.
            double r = radius + gap * 0.75 + 0.16 * (1 - u);
            if (tip) r *= std::sqrt(std::max(0.05, 1 - std::pow(std::max(0.0, (u - 0.45) / 0.55), 3.0)));
            const P p = arc(r, r, 3.3, v);
            return f.at(s * len, p.y, p.z);
        }, tip ? 9 : 5, 14, t * 0.8, false, [&, f](double u) { return f.at((start + (end - start) * u) * len, 0, tip ? -0.15 : 0); });
    };
    for (int i = 0; i < 4; ++i) {
        const auto& j = hand.fingers[static_cast<std::size_t>(i)];
        const double r = style.fingerRadius * (i == 3 ? 0.88 : 1.0);
        const P tip = add(j[2], mul(unit(sub(j[2], j[1])), length(sub(j[2], j[1])) * 0.95));
        const auto bend = [&](const P& a, const P& b) {  // Dorso del dedo, perpendicular a la falange
            const P x = unit(sub(b, a));
            return unit(sub(dorsal, mul(x, dot(dorsal, x))), dorsal);
        };
        segment(gauntletFingerBone(i, 0), j[0], j[1], bend(j[0], j[1]), side, r, 0.3, 0.97, false);
        segment(gauntletFingerBone(i, 1), j[1], j[2], bend(j[1], j[2]), side, r * 0.95, 0.02, 0.98, false);
        segment(gauntletFingerBone(i, 2), j[2], tip, bend(j[2], tip), side, r * 0.9, 0.02, 1.2, true);
    }
    {
        // El dorso del pulgar mira hacia fuera de la mano y algo hacia arriba.
        const auto& j = hand.thumb;
        const P away = unit(add(mul(side, 1.0), mul(dorsal, 0.8)));
        const double r = style.fingerRadius * 1.12;
        const P tip = add(j[2], mul(unit(sub(j[2], j[1])), length(sub(j[2], j[1])) * 0.9));
        const P across = cross(unit(sub(j[1], j[0])), away);
        segment(kGauntletThumb, j[0], j[1], away, across, r * 1.45, 0.3, 0.98, false);  // La base del pulgar es más carnosa
        segment(kGauntletThumb + 1, j[1], j[2], away, across, r, 0.02, 0.98, false);
        segment(kGauntletThumb + 2, j[2], tip, away, across, r * 1.0, 0.02, 1.2, true);
    }
    return out;
}

} // namespace forge
