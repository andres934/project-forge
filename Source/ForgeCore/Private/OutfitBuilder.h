// Piezas comunes de lo que se cuelga del maniquí (ropa de los saqueadores y armadura del jugador): contornos del cuerpo,
// bandas, losas, tubos y trazos. Interno del núcleo.
#pragma once

#include "ModelBuilder.h"
#include "forge/EnemyOutfit.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <vector>

namespace forge::model {

// Contorno del cuerpo a una altura: medio ancho y hasta dónde llega por delante y por detrás.
struct Section {
    double z, width, front, back;
};
inline Section sectionAt(std::initializer_list<Section> table, double z) {  // De arriba abajo
    const Section* above = table.begin();
    for (const Section& s : table) {
        if (z >= s.z) {
            if (above->z - s.z < 1e-9) return s;
            const double t = std::clamp((above->z - z) / (above->z - s.z), 0.0, 1.0);
            const auto mix = [t](double a, double b) { return a + (b - a) * t; };
            return {z, mix(above->width, s.width), mix(above->front, s.front), mix(above->back, s.back)};
        }
        above = &s;
    }
    return *above;
}
// Ángulo 0 = delante, +90° = izquierda del personaje.
inline P onSection(const Section& s, double angle, double extra, double power = 0.85) {
    const auto shape = [power](double v) { return std::copysign(std::pow(std::abs(v), power), v); };
    const double mid = (s.front + s.back) / 2, half = (s.front - s.back) / 2;
    return {(s.width + extra) * shape(std::sin(angle)), mid + (half + extra) * shape(std::cos(angle)), s.z};
}
// Medidas del maniquí con la túnica puesta.
inline Section torso(double z) {
    return sectionAt({{146, 19.0, 15.0, -14.6}, {136, 19.4, 17.0, -15.0}, {130, 18.6, 17.4, -13.8}, {124, 17.0, 16.6, -11.0}, {118, 15.6, 15.9, -8.4},
                      {112, 15.4, 15.3, -8.2}, {106, 16.4, 15.0, -9.4}, {100, 17.5, 14.6, -11.8}, {94, 18.2, 14.2, -12.4}, {82, 20.2, 14.6, -8.0}}, z);
}
// Cara: a = ángulo desde el frente, z = altura.
inline P onHead(double a, double z, double extra) {
    const Section k = sectionAt({{180.5, 0.62, 0.62, 0}, {177, 0.88, 0.88, 0}, {171, 1.0, 1.0, 0}, {166, 0.98, 1.0, 0}, {161, 0.86, 0.97, 0}, {157, 0.70, 0.95, 0}, {154.5, 0.5, 0.74, 0}, {152.5, 0.3, 0.3, 0}}, z);
    const double nose = 1.7 * std::exp(-std::pow(a / 0.17, 2)) * std::exp(-std::pow((z - 166.3) / 2.6, 2));
    return {std::sin(a) * (9.0 * k.width + extra), 2.8 + std::cos(a) * (11.4 * k.front + extra) + nose, z};
}
// Diente irregular pero siempre igual, entre 0 y 1.
inline double ragged(double t, int teeth, double seed) {
    const double x = t * teeth, k = std::floor(x), f = x - k;
    const double tall = 0.55 + 0.45 * std::sin((k + seed) * 12.9898);
    return (1 - std::abs(2 * f - 1)) * tall;
}

class Outfit {
public:
    std::vector<OutfitPiece> pieces;

    Builder on(OutfitBone bone, OutfitPaint paint) {
        for (OutfitPiece& p : pieces) {
            if (p.bone == bone && p.paint == paint) return Builder(p);
        }
        pieces.push_back({});
        pieces.back().bone = bone;
        pieces.back().paint = paint;
        return Builder(pieces.back());
    }
    // Bola achatada: ojos, pomo, bolsa.
    void ball(OutfitBone bone, OutfitPaint paint, const P& c, const P& r, int nu = 6, int nv = 10) {
        on(bone, paint).plate([=](double u, double v) {
            const double a = kPi * u, b = 2 * kPi * v;
            return P{c.x + r.x * std::sin(a) * std::cos(b), c.y + r.y * std::sin(a) * std::sin(b), c.z + r.z * std::cos(a)};
        }, nu, nv, 0.05, true, [=](double) { return c; });
    }
    // Venda, correa o aro alrededor de un tramo recto: centro y radios (delante/detrás, lados) en cada punto.
    template <class Radii>
    void band(OutfitBone bone, OutfitPaint paint, const Frame& f, double from, double to, double tilt, const Radii& radii, double thickness, double belly = 0.25) {
        on(bone, paint).plate([=](double u, double v) {
            const double a = 2 * kPi * v, x = from + (to - from) * u + tilt * std::sin(a);
            const auto [ry, rz, dz] = radii(x);
            const double puff = belly * std::sin(kPi * u);
            return f.at(x, (ry + puff) * std::sin(a), dz + (rz + puff) * std::cos(a));
        }, 2, 16, thickness, true, [=](double u) { return f.at(from + (to - from) * u, 0, radii(from + (to - from) * u)[2]); });
    }
    // Trazo en relieve sobre una superficie: la runa de la piedra y las costuras.
    void stroke(OutfitBone bone, OutfitPaint paint, const std::vector<P>& path, const P& normal, double width, double height) {
        for (std::size_t i = 0; i + 1 < path.size(); ++i) {
            const Frame f = makeFrame(path[i], path[i + 1], normal, cross(normal, sub(path[i + 1], path[i])));
            const double len = length(sub(path[i + 1], path[i])) + width / 2;
            on(bone, paint).plate([=](double u, double v) { return f.at(-width / 2 + (len + width / 2) * u, (v - 0.5) * width, height); }, 1, 1, height * 1.6, false,
                                  [=](double) { return f.at(len / 2, 0, -1); });
        }
    }
    // Losa: contorno convexo en el plano x-y del marco, con canto biselado, entre -half y +half.
    void slab(OutfitBone bone, OutfitPaint paint, const Frame& f, const std::vector<std::array<double, 2>>& outline, double half, double bevel) {
        const int n = static_cast<int>(outline.size());
        P c{};
        for (const auto& o : outline) c = add(c, {o[0] / n, o[1] / n, 0});
        const double level[6] = {-half, -half, -half + bevel, half - bevel, half, half};
        on(bone, paint).plate([=](double u, double v) {
            const int i = static_cast<int>(std::lround(u * 5));
            const double at = v * n;
            const std::size_t k = static_cast<std::size_t>(at) % static_cast<std::size_t>(n), q = (k + 1) % static_cast<std::size_t>(n);
            const double t = at - std::floor(at);
            const P edge{outline[k][0] + (outline[q][0] - outline[k][0]) * t, outline[k][1] + (outline[q][1] - outline[k][1]) * t, 0};
            const double reach = length(sub(edge, c));
            const double keep = i == 0 || i == 5 ? 0.02 : i == 1 || i == 4 ? std::max(0.1, 1 - bevel / std::max(0.1, reach)) : 1.0;
            const P p = add(c, mul(sub(edge, c), keep));
            return f.at(p.x, p.y, level[i]);
        }, 5, n * 3, 0.05, true, [=](double) { return f.at(c.x, c.y, 0); });
    }
    // Tubo a lo largo de una curva: cuernos, coleta, astas, bufanda. radius(u) puede acabar en 0.
    template <class Curve, class Radius>
    void rope(OutfitBone bone, OutfitPaint paint, const Curve& curve, const Radius& radius, int nu, int nv, const P& dorsal = {0, 1, 0}) {
        on(bone, paint).plate([=](double u, double v) {
            const P a = curve(std::max(0.0, u - 0.01)), b = curve(std::min(1.0, u + 0.01));
            Frame f = makeFrame(a, b, dorsal, {1, 0, 0});
            f.y = cross(f.z, f.x);  // Sin espejo: si no, el tubo se retuerce donde la curva cambia de lado
            const double t = 2 * kPi * v, r = radius(u);
            const P c = curve(u);
            return add(c, add(mul(f.y, r * std::sin(t)), mul(f.z, r * std::cos(t))));
        }, nu, nv, 0.05, true, curve);
    }
    // Espiral cuadrada Káruvan sobre la cara de una losa.
    void spiral(OutfitBone bone, const Frame& f, double x, double y, double face, double size, double width) {
        std::vector<P> path;
        for (const auto& q : {std::array<double, 2>{0.8, 1.0}, {0.8, -1.0}, {-0.9, -1.0}, {-0.9, 0.5}, {-0.05, 0.5}, {-0.05, -0.35}}) path.push_back(f.at(x + q[0] * size, y + q[1] * size, face));
        stroke(bone, OutfitPaint::Rune, path, mul(f.z, face < 0 ? -1.0 : 1.0), width, 0.25);
    }
};
// Losa con las esquinas cortadas: largo desde 0, medio ancho y corte.
inline std::vector<std::array<double, 2>> cutBlock(double len, double half, double cut) {
    return {{0, -half + cut}, {cut, -half}, {len - cut, -half}, {len, -half + cut}, {len, half - cut}, {len - cut, half}, {cut, half}, {0, half - cut}};
}

} // namespace forge::model
