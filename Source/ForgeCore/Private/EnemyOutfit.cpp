#include "forge/EnemyOutfit.h"

#include "ModelBuilder.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <utility>

namespace forge {

using namespace model;

const char* outfitBoneName(OutfitBone bone) {
    static constexpr const char* kNames[] = {"pelvis", "spine_02", "spine_04", "spine_05", "head", "thigh_l", "thigh_r", "calf_l", "calf_r",
                                             "foot_l", "foot_r", "ball_l", "ball_r", "lowerarm_twist_01_l", "lowerarm_twist_01_r", ""};
    static_assert(std::size(kNames) == static_cast<std::size_t>(OutfitBone::Count));
    return kNames[static_cast<std::size_t>(bone)];
}

const OutfitLook& outfitLook(OutfitPaint paint) {
    static constexpr OutfitLook kLooks[] = {
        {"capucha", 0xb07a35, 0.95, 0}, {"tunica", 0x76512c, 0.95, 0}, {"saco", 0x7a6245, 1.0, 0},     {"vendas", 0xb5ab93, 0.95, 0},
        {"cuero", 0x573826, 0.7, 0},    {"piedra", 0x85938f, 0.85, 0}, {"runa", 0x4fd6c0, 0.5, 0.35},  {"metal", 0x7b8488, 0.4, 0},
        {"laton", 0xa8712f, 0.45, 0},   {"piel", 0xa8765a, 0.75, 0},   {"sombra", 0x15110f, 1.0, 0},   {"ojos", 0xf0b34a, 0.5, 0.8}};
    static_assert(std::size(kLooks) == static_cast<std::size_t>(OutfitPaint::Count));
    return kLooks[static_cast<std::size_t>(paint)];
}

namespace {

// Contorno del cuerpo a una altura: medio ancho y hasta dónde llega por delante y por detrás.
struct Section {
    double z, width, front, back;
};
Section sectionAt(std::initializer_list<Section> table, double z) {  // De arriba abajo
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
P onSection(const Section& s, double angle, double extra, double power = 0.85) {
    const auto shape = [power](double v) { return std::copysign(std::pow(std::abs(v), power), v); };
    const double mid = (s.front + s.back) / 2, half = (s.front - s.back) / 2;
    return {(s.width + extra) * shape(std::sin(angle)), mid + (half + extra) * shape(std::cos(angle)), s.z};
}
// Medidas del maniquí con la túnica puesta.
Section torso(double z) {
    return sectionAt({{146, 19.0, 15.0, -14.6}, {136, 19.4, 17.0, -15.0}, {130, 18.6, 17.4, -13.8}, {124, 17.0, 16.6, -11.0}, {118, 15.6, 15.9, -8.4},
                      {112, 15.4, 15.3, -8.2}, {106, 16.4, 15.0, -9.4}, {100, 17.5, 14.6, -11.8}, {94, 18.2, 14.2, -12.4}, {82, 20.2, 14.6, -8.0}}, z);
}
// Cara: a = ángulo desde el frente, z = altura.
P onHead(double a, double z, double extra) {
    const Section k = sectionAt({{180.5, 0.62, 0.62, 0}, {177, 0.88, 0.88, 0}, {171, 1.0, 1.0, 0}, {166, 0.98, 1.0, 0}, {161, 0.86, 0.97, 0}, {157, 0.70, 0.95, 0}, {154.5, 0.5, 0.74, 0}, {152.5, 0.3, 0.3, 0}}, z);
    const double nose = 1.7 * std::exp(-std::pow(a / 0.17, 2)) * std::exp(-std::pow((z - 166.3) / 2.6, 2));
    return {std::sin(a) * (9.0 * k.width + extra), 2.8 + std::cos(a) * (11.4 * k.front + extra) + nose, z};
}
// Diente irregular pero siempre igual, entre 0 y 1.
double ragged(double t, int teeth, double seed) {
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
};

void dressHead(Outfit& o) {
    const auto head = OutfitBone::Head;
    const P middle{0, 2.8, 168};
    const auto inside = [=](double) { return middle; };
    // Cara: piel, con la mitad izquierda en sombra bajo la capucha.
    o.on(head, OutfitPaint::Skin).plate([](double u, double v) { return onHead((v - 0.5) * 3.2, 152.5 + 27.0 * u, 0.4); }, 14, 18, 0.3, false, inside);
    o.on(head, OutfitPaint::Shadow).plate([](double u, double v) { return onHead(0.12 + 1.4 * v, 163.6 + 0.5 * std::sin(v * 9) + 15.4 * u, 0.62); }, 10, 12, 0.2, false, inside);
    o.on(head, OutfitPaint::Shadow).plate([](double u, double v) {
        const double a = (v - 0.5) * 0.62;
        return onHead(a, 159.7 - 1.6 * a * a * 4 + (u - 0.5) * 0.45, 0.62);
    }, 1, 8, 0.2, false, inside);
    // Media máscara: tapa la derecha y la frente, partida por delante y por abajo.
    const auto rim = [](double z) { return 0.16 + 0.55 * smooth((z - 170.5) / 4.0) + 0.09 * std::sin(z * 1.15); };
    o.on(head, OutfitPaint::Stone).plate([=](double u, double v) {
        const double low = 159.6 + 2.6 * ragged(v, 3, 2.0) + 1.6 * smooth((v - 0.55) / 0.4);
        const double z = low + (179.0 - low) * u;
        const double brow = 0.55 * std::exp(-std::pow((z - 172.2) / 1.1, 2));
        return onHead(-1.5 + (rim(z) + 1.5) * v, z, 1.45 + brow);
    }, 16, 22, 0.8, false, inside);
    const auto eye = [&](OutfitPaint paint, double a, double z, double wide, double tall, double extra) {
        o.on(head, paint).plate([=](double u, double v) {
            const double t = 2 * v - 1, open = std::sqrt(std::max(0.02, 1 - t * t));
            return onHead(a + wide * t, z + 0.35 * std::abs(t) * wide * 4 + tall * open * (u - 0.45), extra);
        }, 4, 10, 0.15, false, inside);
    };
    eye(OutfitPaint::Shadow, -0.40, 169.4, 0.24, 2.7, 1.72);
    eye(OutfitPaint::Eye, -0.40, 169.4, 0.09, 1.3, 1.95);
    eye(OutfitPaint::Eye, 0.42, 169.4, 0.10, 1.2, 0.85);
    // Runa de la frente y grieta.
    const auto trace = [&](OutfitPaint paint, std::initializer_list<std::array<double, 2>> points, double width) {
        std::vector<P> path;
        for (const auto& q : points) path.push_back(onHead(q[0], q[1], 1.5));
        for (std::size_t i = 0; i + 1 < path.size(); ++i) {
            const P n = unit(sub(mul(add(path[i], path[i + 1]), 0.5), middle));
            o.stroke(head, paint, {path[i], path[i + 1]}, n, width, 0.22);
        }
    };
    trace(OutfitPaint::Rune, {{-0.95, 171.6}, {-0.95, 175.2}, {-0.62, 175.4}, {-0.30, 175.6}, {-0.30, 173.6}, {-0.55, 173.5}}, 0.6);
    trace(OutfitPaint::Rune, {{-0.95, 167.0}, {-0.90, 164.4}, {-0.62, 163.6}}, 0.55);
    trace(OutfitPaint::Shadow, {{0.12, 178.0}, {0.02, 175.6}, {0.12, 173.8}, {0.0, 171.8}}, 0.28);

    // Capucha: del borde de delante a la nuca, abierta por la cara y caída sobre el cuello.
    const auto hoodDepth = [](double u) { return 26.8 * (1 - std::pow(1 - u, 1.7)); };  // Nuca redondeada
    const auto hood = [=](double u, double v) {
        const double a = 2 * kPi * v;  // 0 = arriba
        const Section s = sectionAt({{1.0, 10.9, 16.2, -17.0}, {0.72, 12.4, 17.6, -19.0}, {0.42, 12.6, 17.4, -19.0}, {0.16, 9.6, 12.5, -16.0}, {0.0, 0.0, 0.0, 0.0}}, 1 - u);
        const double fold = 0.45 * std::sin(a * 5 + 1.0) * smooth(u * 3) * smooth((1 - u) * 4) + 0.3 * std::sin(a * 9 + u * 7) * u * (1 - u) * 2;
        const double top = std::max(0.0, std::cos(a));
        const double lip = 3.2 * std::pow(top, 3) * (1 - smooth(u * 2.4)) - 2.2 * std::pow(std::max(0.0, -std::cos(a)), 2) * (1 - u);  // Visera y pliegue bajo la barbilla
        const double up = std::cos(a) > 0 ? s.front : -s.back;
        return P{(s.width + fold) * std::copysign(std::pow(std::abs(std::sin(a)), 0.9), std::sin(a)), 12.8 + lip - hoodDepth(u), 168 + (up + fold) * std::cos(a)};
    };
    o.on(head, OutfitPaint::Hood).plate(hood, 14, 32, 0.8, true, [=](double u) { return P{0, 12.8 - hoodDepth(u), 168}; });
    // Dobladillo de la abertura.
    o.on(head, OutfitPaint::Hood).plate([=](double u, double v) {
        const P p = hood(0.0, v), c{0, p.y, 168};
        const double a = 2 * kPi * u;
        // Centrado en el grosor de la tela y algo más ancho que ella: así no asoman sus cantos.
        return add(add(p, mul(unit(sub(p, c)), 1.1 * std::cos(a) - 0.4)), {0, 1.1 * std::sin(a), 0});
    }, 8, 32, 0.1, false, [=](double) { return P{0, 12.8, 168}; });
}

void dressTorso(Outfit& o) {
    // Túnica en dos tramos que se solapan, para doblarse con la espalda.
    const auto tunic = [](double from, double to, double extra, double seed) {
        return [=](double u, double v) {
            const double z = from + (to - from) * u, a = 2 * kPi * v;
            return onSection(torso(z), a, extra + 0.35 * std::sin(a * 7 + seed + z * 0.08));
        };
    };
    const auto axis = [](double from, double to) {
        return [=](double u) {
            const Section s = torso(from + (to - from) * u);
            return P{0, (s.front + s.back) / 2, s.z};
        };
    };
    o.on(OutfitBone::Waist, OutfitPaint::Tunic).plate(tunic(122, 101, 0.2, 1), 5, 28, 0.4, true, axis(122, 101));
    o.on(OutfitBone::Chest, OutfitPaint::Tunic).plate(tunic(146, 116, 0.9, 1), 7, 28, 0.5, true, axis(146, 116));

    // Cinturón, hebilla y bolsa.
    const auto belt = [](double u, double v) { return onSection(torso(105.4 - 6.0 * u), 2 * kPi * v, 2.3 + 0.35 * std::sin(kPi * u)); };
    o.on(OutfitBone::Pelvis, OutfitPaint::Leather).plate(belt, 3, 28, 0.7, true, axis(105.4, 99.4));
    const double front = belt(0.5, 0).y + 0.5;
    o.stroke(OutfitBone::Pelvis, OutfitPaint::Brass, {{-3.6, front, 99.4}, {-3.6, front, 105.6}, {3.6, front, 105.6}, {3.6, front, 99.4}, {-3.6, front, 99.4}}, {0, 1, 0}, 1.2, 0.5);
    o.stroke(OutfitBone::Pelvis, OutfitPaint::Brass, {{0, front, 100}, {0, front, 105}}, {0, 1, 0}, 0.7, 0.6);
    o.ball(OutfitBone::Pelvis, OutfitPaint::Leather, {-11.5, 17.2, 94.5}, {4.4, 3.0, 6.0});
    o.stroke(OutfitBone::Pelvis, OutfitPaint::Brass, {{-11.5, 20.0, 95.8}, {-11.5, 20.2, 93.6}}, {0, 1, 0}, 1.2, 0.4);

    // Faldón: un paño por pierna, montados en el centro, para que se abra al correr.
    for (const double side : {1.0, -1.0}) {
        const double seed = side > 0 ? 3 : 8;
        o.on(side > 0 ? OutfitBone::ThighLeft : OutfitBone::ThighRight, OutfitPaint::Tunic).plate([=](double u, double v) {
            const double a = side * (-0.22 + (kPi + 0.40) * v);
            const double hem = 65.5 + 9.5 * ragged(v, 5, seed);
            const double z = 103.5 + (hem - 103.5) * u;
            const double open = 1.0 + 5.2 * std::pow(u, 1.2) + (0.25 + 0.8 * u) * std::sin(a * 6 + seed);
            P p = onSection(torso(std::max(82.0, z)), a, open + (side > 0 ? 0.25 : 0.0));
            p.z = z;
            return p;
        }, 8, 25, 0.45, false, [=](double u) { return P{0, 3, 103.5 - 36 * u}; });
    }

    // Correa del saco, del hombro izquierdo a la cadera derecha.
    o.on(OutfitBone::Chest, OutfitPaint::Leather).plate([](double u, double v) {
        const double z = 140 - 33 * u + (v - 0.5) * 4.4;
        return onSection(torso(z), 0.75 - 1.45 * u, 1.9);
    }, 14, 3, 0.6, false, [](double u) { return P{0, 2, 140 - 33 * u}; });
}

void dressShoulders(Outfit& o) {
    // Manto corto acabado en picos: más largo delante y detrás que sobre los brazos.
    const auto mantle = [](double u, double v) {
        const double a = 2 * kPi * v;
        Section s = sectionAt({{1.0, 9.6, 9.5, -10.0}, {0.78, 18.5, 11.5, -12.6}, {0.55, 26.2, 14.2, -14.8}, {0.28, 29.8, 18.2, -17.0}, {0.0, 31.4, 20.6, -19.2}}, 1 - u);
        const double along = sectionAt({{1.0, 158.5, 0, 0}, {0.78, 156.6, 0, 0}, {0.55, 152.0, 0, 0}, {0.28, 145.0, 0, 0}, {0.0, 135.0, 0, 0}}, 1 - u).width;
        const double fall = std::pow(u, 2.5) * (6.5 * std::pow(std::cos(a), 2) + 8.5 * ragged(std::fmod(v + 0.03, 1.0), 11, 5) - 3.0);
        const double fold = 1.0 * u * std::sin(a * 11 + 0.6);
        P p = onSection(s, a, fold, 0.92);
        p.z = along - fall;
        return p;
    };
    o.on(OutfitBone::Shoulders, OutfitPaint::Hood).plate(mantle, 10, 44, 0.6, true, [](double u) { return P{0, 0, 152 - 22 * u}; });

    // Saco del botín, atado, con un trozo de estela asomando.
    const P c{8.0, -26.5, 124};
    const auto sack = [=](double u, double v) {
        const double a = 2 * kPi * v;
        const double r = sectionAt({{1.0, 0.0, 0, 0}, {0.95, 0.52, 0, 0}, {0.8, 0.9, 0, 0}, {0.6, 1.0, 0, 0}, {0.4, 0.93, 0, 0}, {0.22, 0.62, 0, 0}, {0.13, 0.31, 0, 0}, {0.06, 0.36, 0, 0}, {0.0, 0.52, 0, 0}}, 1 - u).width;
        const double fold = 1 + (0.03 + 0.10 * smooth((u - 0.6) * 3)) * std::sin(a * 8 + 1.3);
        return P{c.x + 15.5 * r * fold * std::cos(a) + 1.5 * u, c.y + (12.6 * r * fold) * std::sin(a), c.z - 21 + 44 * u};
    };
    o.on(OutfitBone::Chest, OutfitPaint::Sack).plate(sack, 18, 24, 0.5, true, [=](double u) { return P{c.x + 1.5 * u, c.y, c.z - 21 + 44 * u}; });
    Frame rope;
    rope.origin = {c.x + 1.3, c.y, c.z - 21 + 44 * 0.87};
    rope.x = {0, 0, 1}; rope.y = {1, 0, 0}; rope.z = {0, 1, 0};
    for (const double at : {-0.9, 0.5}) {
        o.band(OutfitBone::Chest, OutfitPaint::Leather, rope, at - 0.6, at + 0.6, 0.3, [](double) { return std::array<double, 3>{5.6, 4.7, 0}; }, 0.6, 0.5);
    }
    const Frame relic = makeFrame({c.x + 1.5, c.y, c.z + 16}, {c.x + 7.5, c.y - 2.5, c.z + 41}, {-0.25, -1, 0}, {1, 0, 0});
    o.slab(OutfitBone::Chest, OutfitPaint::Stone, relic, {{0, -5}, {17, -5.4}, {24, -2.6}, {25.5, 1.8}, {20, 5.2}, {0, 5}}, 2.1, 0.7);
    for (const double face : {1.0, -1.0}) {
        std::vector<P> glyph;
        for (const auto& q : {std::array<double, 2>{12.0, -2.6}, {19.5, -2.6}, {19.5, 2.4}, {14.2, 2.4}, {14.2, -0.3}, {16.8, -0.3}}) glyph.push_back(relic.at(q[0], q[1], face * 2.1));
        o.stroke(OutfitBone::Chest, OutfitPaint::Rune, glyph, mul(relic.z, face), 0.9, 0.2);
    }
}

void dressLimbs(Outfit& o) {
    for (const double side : {1.0, -1.0}) {
        const bool left = side > 0;
        const auto at = [side](double x, double y, double z) { return P{x * side, y, z}; };
        // Antebrazo: vendas cruzadas hasta la muñeca.
        const Frame arm = makeFrame(at(35.0, -1.9, 120.9), at(47.8, 15.7, 104.5), {0, 1, 0}, at(1, 0, 0));
        const auto forearm = [](double x) {
            const double t = std::clamp(x / 27.2, 0.0, 1.0);
            return std::array<double, 3>{5.6 - 1.9 * t, 5.2 - 1.3 * t, -0.35};
        };
        for (int i = 0; i < 5; ++i) {
            const double x = 11.6 + 2.75 * i;
            o.band(left ? OutfitBone::ForearmLeft : OutfitBone::ForearmRight, OutfitPaint::Wrap, arm, x, x + 2.9, (i % 2 ? -0.7 : 0.8), forearm, 0.45);
        }
        // Pierna: vendas bajo la rodilla y caña de la bota.
        const Frame leg = makeFrame(at(12.3, 2.6, 50.3), at(14.1, -1.0, 8.2), {0, 1, 0}, at(1, 0, 0));
        const auto calf = [](double x) {
            const Section s = sectionAt({{43, 4.6, 5.0, -5.2}, {35, 4.2, 3.7, -5.4}, {28, 5.2, 3.7, -7.6}, {21, 6.4, 3.9, -10.0}, {14, 6.7, 5.0, -10.7}, {7, 6.4, 5.9, -9.2}, {0, 6.0, 7.0, -6.6}}, x);
            return std::array<double, 3>{s.width + 0.5, (s.front - s.back) / 2 + 0.5, (s.front + s.back) / 2};
        };
        const auto calfBone = left ? OutfitBone::CalfLeft : OutfitBone::CalfRight;
        for (int i = 0; i < 4; ++i) {
            const double x = 11.0 + 3.0 * i;
            o.band(calfBone, OutfitPaint::Wrap, leg, x, x + 3.2, (i % 2 ? 0.9 : -0.8), calf, 0.5);
        }
        const auto boot = [=](double x) {
            auto r = calf(x);
            const double loose = 0.9 + 1.2 * smooth((27 - x) / 5);
            r[0] += loose;
            r[1] += loose;
            return r;
        };
        o.on(calfBone, OutfitPaint::Leather).plate([=](double u, double v) {
            const double a = 2 * kPi * v, x = 22.5 + 19.5 * u;
            const auto [ry, rz, dz] = boot(x);
            const double crease = 0.35 * std::sin(x * 1.5 + std::sin(a) * 1.2) * smooth(u * 2);
            return leg.at(x, (ry + crease) * std::sin(a), dz + (rz + crease) * std::cos(a));
        }, 9, 16, 0.7, true, [=](double u) { return leg.at(22.5 + 19.5 * u, 0, boot(22.5 + 19.5 * u)[2]); });
        o.band(calfBone, OutfitPaint::Brass, leg, 34.0, 35.8, 0, [=](double x) { auto r = boot(x); r[0] += 0.4; r[1] += 0.4; return r; }, 0.5);
        // Pie y puntera, con la suela plana.
        const auto shoe = [&](OutfitBone bone, double from, double to, bool toe) {
            o.on(bone, OutfitPaint::Leather).plate([=](double u, double v) {
                const double y = from + (to - from) * u, a = 2 * kPi * v;
                const Section s = sectionAt({{26, 15.9, 0.0, 2.0}, {24.5, 15.9, 4.0, 4.0}, {21, 16.0, 5.4, 5.3}, {16, 16.1, 6.1, 6.4}, {12, 16.0, 6.3, 8.2}, {4, 15.3, 5.5, 10.6}, {-4, 14.3, 4.9, 11.2}, {-8, 14.0, 4.0, 9.6}, {-10, 14.0, 0.0, 2.0}}, y);
                const double grow = toe ? 0.25 : 0.0, c = std::cos(a);
                const double z = c > 0 ? 2.0 + (s.back - 2.0 + grow * std::min(1.0, s.front)) * std::pow(c, 0.8) : 2.0 + 2.3 * c * std::min(1.0, s.front);
                return P{side * s.width + (s.front + grow * std::min(1.0, s.front)) * std::copysign(std::pow(std::abs(std::sin(a)), 0.7), std::sin(a)), y, z};
            }, 9, 16, 0.4, true, [=](double u) { return at(15, from + (to - from) * u, 2.5); });
        };
        shoe(left ? OutfitBone::FootLeft : OutfitBone::FootRight, -10, 15, false);
        shoe(left ? OutfitBone::ToeLeft : OutfitBone::ToeRight, 11.5, 26, true);
    }
}

void forgeMachete(Outfit& o) {
    const auto weapon = OutfitBone::Weapon;
    Frame f;
    f.origin = {0, 0, 0};
    f.x = {1, 0, 0}; f.y = {0, 1, 0}; f.z = {0, 0, 1};
    // Hoja ancha hacia la punta, mellada; dos caras que bajan del lomo al filo.
    const auto width = [](double x) { return sectionAt({{78, -2.0, -2.2, 0}, {74, -2.6, 2.2, 0}, {66, -2.9, 5.6, 0}, {54, -2.6, 6.2, 0}, {30, -2.2, 4.0, 0}, {10, -2.0, 2.9, 0}}, x); };
    for (const double face : {1.0, -1.0}) {
        o.on(weapon, OutfitPaint::Metal).plate([=](double u, double v) {
            const double x = 10 + 68 * u;
            const Section s = width(x);
            const double nick = v > 0.9 ? 0.9 * ragged(u, 9, 4) * (ragged(u, 9, 7) > 0.35 ? 1 : 0.2) : 0;
            const double y = s.width + (s.front - s.width - nick) * v;
            return P{x, y, face * (0.05 + 0.42 * (1 - smooth((v - 0.35) / 0.65)))};
        }, 27, 6, 0.05, false, [=](double u) { return P{10 + 68 * u, 1, -face * 3}; });
    }
    o.band(weapon, OutfitPaint::Leather, f, -5.0, 9.0, 0, [](double x) { return std::array<double, 3>{1.55 + 0.12 * std::sin(x * 4), 1.25 + 0.12 * std::sin(x * 4), 0}; }, 0.3, 0.2);
    for (int i = 0; i < 4; ++i) o.band(weapon, OutfitPaint::Wrap, f, -3.0 + 3.0 * i, -1.6 + 3.0 * i, 0.5, [](double) { return std::array<double, 3>{1.8, 1.5, 0}; }, 0.25, 0.1);
    o.ball(weapon, OutfitPaint::Brass, {-6.0, 0, 0}, {1.9, 2.1, 1.7});
    const Frame guard = makeFrame({9.8, -4.6, 0}, {9.8, 5.6, 0}, {0, 0, 1}, {1, 0, 0});
    o.slab(weapon, OutfitPaint::Brass, guard, {{0, -1.0}, {10.2, -1.0}, {10.2, 1.0}, {0, 1.0}}, 1.1, 0.35);
}
} // namespace

std::vector<OutfitPiece> buildRaiderOutfit() {
    Outfit o;
    dressHead(o);
    dressTorso(o);
    dressShoulders(o);
    dressLimbs(o);
    forgeMachete(o);
    return std::move(o.pieces);
}

} // namespace forge
