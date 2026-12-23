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
                                             "foot_l", "foot_r", "ball_l", "ball_r", "lowerarm_twist_01_l", "lowerarm_twist_01_r",
                                             "upperarm_l", "upperarm_r", "hand_l", "hand_r", ""};
    static_assert(std::size(kNames) == static_cast<std::size_t>(OutfitBone::Count));
    return kNames[static_cast<std::size_t>(bone)];
}

bool parseOutfitKind(const std::string& name, OutfitKind& out) {
    static constexpr const char* kNames[] = {"saqueador", "lanzador", "duelista", "rompemuros", "caudillo"};
    static_assert(std::size(kNames) == static_cast<std::size_t>(OutfitKind::Count));
    std::string low;
    for (const char c : name) low += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    for (std::size_t i = 0; i < std::size(kNames); ++i) {
        if (low == kNames[i]) {
            out = static_cast<OutfitKind>(i);
            return true;
        }
    }
    return false;
}

OutfitLook outfitLook(OutfitKind kind, OutfitPaint paint) {
    static constexpr OutfitLook kLooks[] = {
        {"capucha", 0xb07a35, 0.95, 0}, {"tunica", 0x76512c, 0.95, 0}, {"saco", 0x7a6245, 1.0, 0},    {"vendas", 0xb5ab93, 0.95, 0},
        {"cuero", 0x573826, 0.7, 0},    {"piedra", 0x85938f, 0.85, 0}, {"runa", 0x4fd6c0, 0.5, 0.35}, {"metal", 0x8a837a, 0.62, 0},
        {"laton", 0xa8712f, 0.45, 0},   {"piel", 0xa8765a, 0.75, 0},   {"sombra", 0x15110f, 1.0, 0},  {"ojos", 0xf0b34a, 0.5, 0.8},
        {"capa", 0x5e1f1c, 0.95, 0},    {"adorno", 0xa83224, 0.9, 0},  {"madera", 0x7a5232, 0.85, 0}, {"mascara", 0xd9a23a, 0.4, 0}};
    static_assert(std::size(kLooks) == static_cast<std::size_t>(OutfitPaint::Count));
    struct Change { OutfitKind kind; OutfitPaint paint; unsigned rgb; };
    using K = OutfitKind;
    using C = OutfitPaint;
    static constexpr Change kChanges[] = {
        {K::Javelineer, C::Hood, 0x71833c}, {K::Javelineer, C::Tunic, 0xc4b797}, {K::Javelineer, C::Sack, 0x7d6238}, {K::Javelineer, C::Cape, 0x3d4a2a},
        {K::Duelist, C::Hood, 0x1f1a1c},    {K::Duelist, C::Tunic, 0x322a2c},    {K::Duelist, C::Leather, 0x4a2c22}, {K::Duelist, C::Cape, 0x96242a},
        {K::Duelist, C::Mask, 0xe2dccd},
        {K::Wallbreaker, C::Tunic, 0x6a4a33}, {K::Wallbreaker, C::Leather, 0x4a3023}, {K::Wallbreaker, C::Metal, 0x6b655e},
        {K::Warlord, C::Hood, 0xa8431f},    {K::Warlord, C::Tunic, 0x8a3c1c}};
    OutfitLook look = kLooks[static_cast<std::size_t>(paint)];
    for (const Change& c : kChanges) {
        if (c.kind == kind && c.paint == paint) look.rgb = c.rgb;
    }
    if (kind == K::Javelineer) {
        // Todo queda a la sombra del ala: la piel no llega a negro y los ojos se ven.
        if (paint == C::Skin) look.glow = 0.10;
        if (paint == C::Eye) look.rgb = 0xe6d8ba, look.glow = 0.25;
    }
    if (kind == K::Duelist && paint == C::Mask) look.roughness = 0.6;  // Porcelana, no oro
    return look;
}

OutfitBody outfitBody(OutfitKind kind) {
    switch (kind) {
        case OutfitKind::Javelineer: return {0xa8765a, 0x4a4033};
        case OutfitKind::Duelist: return {0x2a2426, 0x241f21};
        case OutfitKind::Wallbreaker: return {0xa06f54, 0x3a2c24};
        default: return {};
    }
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
std::vector<std::array<double, 2>> cutBlock(double len, double half, double cut) {
    return {{0, -half + cut}, {cut, -half}, {len - cut, -half}, {len, -half + cut}, {len, half - cut}, {len - cut, half}, {cut, half}, {0, half - cut}};
}

void dressEye(Outfit& o, OutfitPaint paint, double a, double z, double wide, double tall, double extra, double slant = 0) {
    o.on(OutfitBone::Head, paint).plate([=](double u, double v) {
        const double t = 2 * v - 1, open = std::sqrt(std::max(0.02, 1 - t * t));
        return onHead(a + wide * t, z + 0.35 * std::abs(t) * wide * 4 + slant * t + tall * open * (u - 0.45), extra);
    }, 4, 10, 0.15, false, [](double) { return P{0, 2.8, 168}; });
}
void traceHead(Outfit& o, OutfitPaint paint, std::initializer_list<std::array<double, 2>> points, double width, double extra = 1.5) {
    std::vector<P> path;
    for (const auto& q : points) path.push_back(onHead(q[0], q[1], extra));
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        const P n = unit(sub(mul(add(path[i], path[i + 1]), 0.5), P{0, 2.8, 168}));
        o.stroke(OutfitBone::Head, paint, {path[i], path[i + 1]}, n, width, 0.22);
    }
}

void dressRaiderFace(Outfit& o) {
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
    dressEye(o, OutfitPaint::Shadow, -0.40, 169.4, 0.24, 2.7, 1.72);
    dressEye(o, OutfitPaint::Eye, -0.40, 169.4, 0.09, 1.3, 1.95);
    dressEye(o, OutfitPaint::Eye, 0.42, 169.4, 0.10, 1.2, 0.85);
    // Runa de la frente y grieta.
    traceHead(o, OutfitPaint::Rune, {{-0.95, 171.6}, {-0.95, 175.2}, {-0.62, 175.4}, {-0.30, 175.6}, {-0.30, 173.6}, {-0.55, 173.5}}, 0.6);
    traceHead(o, OutfitPaint::Rune, {{-0.95, 167.0}, {-0.90, 164.4}, {-0.62, 163.6}}, 0.55);
    traceHead(o, OutfitPaint::Shadow, {{0.12, 178.0}, {0.02, 175.6}, {0.12, 173.8}, {0.0, 171.8}}, 0.28);
}

void dressHood(Outfit& o) {
    const auto head = OutfitBone::Head;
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
    // Dobladillo: un cordón cerrado que abraza el canto de la tela (centrado en su grosor y más ancho que ella).
    const auto edge = [=](double u) {
        const P p = hood(0.0, u);
        return add(p, mul(unit(sub(p, {0, p.y, 168})), -0.4));
    };
    o.on(head, OutfitPaint::Hood).plate([=](double u, double v) {
        const P c = edge(u);
        const double a = 2 * kPi * v;
        return add(c, add(mul(unit(sub(c, {0, c.y, 168})), 1.1 * std::cos(a)), {0, 1.1 * std::sin(a), 0}));
    }, 36, 8, 0.1, true, edge);
}

// ---- Cabezas de los demás ----

// Pelo o tela ceñida a la cabeza, abierta por la cara.
void dressCap(Outfit& o, OutfitPaint paint, double open, double low) {
    o.on(OutfitBone::Head, paint).plate([=](double u, double v) {
        const double a = open + (2 * kPi - 2 * open) * v;
        return onHead(a, 180.4 - (180.4 - low) * u, 0.9 + 0.12 * std::sin(a * 23));
    }, 12, 30, 0.3, false, [](double) { return P{0, 2.8, 168}; });
}
// Máscara entera acabada en punta por la barbilla.
void dressFullMask(Outfit& o, double extra) {
    o.on(OutfitBone::Head, OutfitPaint::Mask).plate([=](double u, double v) {
        const double t = 2 * v - 1, low = 153.2 + 7.5 * std::pow(std::abs(t), 1.6), high = 179.6 - 3.0 * t * t;
        const double z = low + (high - low) * u;
        const double brow = 0.7 * std::exp(-std::pow((z - 172.6 - 1.5 * std::abs(t)) / 1.0, 2));
        return onHead(1.32 * t, z, extra + brow);
    }, 18, 24, 0.8, false, [](double) { return P{0, 2.8, 168}; });
}

void dressScoutHead(Outfit& o) {
    const auto head = OutfitBone::Head;
    const auto inside = [](double) { return P{0, 2.8, 168}; };
    o.on(head, OutfitPaint::Skin).plate([](double u, double v) { return onHead((v - 0.5) * 3.6, 153 + 26 * u, 0.4); }, 14, 20, 0.3, false, inside);
    dressCap(o, OutfitPaint::Shadow, 1.25, 156);
    for (const double side : {1.0, -1.0}) {
        dressEye(o, OutfitPaint::Eye, side * 0.37, 169.0, 0.15, 1.7, 0.65);
        dressEye(o, OutfitPaint::Shadow, side * 0.36, 169.0, 0.055, 1.5, 0.85);
        traceHead(o, OutfitPaint::Shadow, {{side * 0.18, 171.0}, {side * 0.58, 171.8}}, 0.6, 0.6);
    }
    // Pañuelo sobre la nariz, en pico, anudado detrás.
    o.on(head, OutfitPaint::Hood).plate([](double u, double v) {
        const double t = 2 * v - 1, a = 1.9 * t, low = 150.0 + 5.5 * std::pow(std::abs(t), 0.8);
        const double z = 167.2 - 0.8 * std::cos(a) - (167.2 - low) * u;
        return onHead(a, std::max(153.0, z), 1.3 + 1.8 * u + 0.3 * std::sin(z * 1.4 + a * 3) * u);
    }, 10, 26, 0.4, false, inside);
    // Sombrero: ala ancha y vencida, copa hundida, cinta y pluma.
    const P c{0, 2.6, 0};
    o.on(head, OutfitPaint::Sack).plate([=](double u, double v) {
        const double a = 2 * kPi * v, r = 9.2 + (15.8 - 5.0 * std::pow(std::max(0.0, std::cos(a)), 2)) * u;  // Más corta y alzada por delante: deja ver los ojos
        const double z = 174.8 + 3.6 * u * u * std::pow(std::abs(std::sin(a)), 2) + 2.6 * u * u * std::pow(std::max(0.0, std::cos(a)), 2) - 1.4 * u + 0.5 * u * std::sin(3 * a + 1);
        return P{c.x + r * std::sin(a), c.y + (r + 2.4 - 1.0 * u) * std::cos(a), z};
    }, 7, 36, 0.7, true, [=](double) { return P{c.x, c.y, 140}; });
    o.on(head, OutfitPaint::Sack).plate([=](double u, double v) {
        const double a = 2 * kPi * v;
        const Section s = sectionAt({{1.0, 0.0, 187.2, 0}, {0.86, 4.6, 188.6, 0}, {0.72, 7.4, 189.6, 0}, {0.55, 8.6, 187.0, 0}, {0.0, 10.0, 174.2, 0}}, u);
        const double pinch = 1 - 0.16 * smooth((s.front - 178) / 8) * std::pow(std::max(0.0, std::cos(a)), 2);
        return P{c.x + s.width * std::sin(a) * pinch, c.y + (s.width * 1.2) * std::cos(a) * pinch, s.front};
    }, 14, 28, 0.6, true, [=](double u) { return P{c.x, c.y, 172 + 8 * u}; });
    o.on(head, OutfitPaint::Leather).plate([=](double u, double v) {
        const double a = 2 * kPi * v, r = 10.25 - 0.3 * u;
        return P{c.x + r * std::sin(a), c.y + r * 1.2 * std::cos(a), 175.4 + 3.0 * u};
    }, 2, 28, 0.4, true, [=](double u) { return P{c.x, c.y, 175.4 + 3 * u}; });
    o.on(head, OutfitPaint::Trim).plate([](double u, double v) {
        const double wide = 2.3 * std::sin(kPi * std::pow(std::min(1.0, 0.04 + 0.96 * u), 0.7)), t = 2 * v - 1;
        return P{10.6 + 4.5 * u * u, 1.5 - 7.0 * u + wide * t, 176 + 21 * u + 0.8 * std::abs(t)};
    }, 10, 4, 0.25, false, [](double) { return P{0, 0, 185}; });
}

void dressDuelistHead(Outfit& o) {
    const auto head = OutfitBone::Head;
    dressCap(o, OutfitPaint::Hood, 1.05, 153);
    dressFullMask(o, 1.5);
    for (const double side : {1.0, -1.0}) dressEye(o, OutfitPaint::Shadow, side * 0.42, 169.0, 0.23, 1.5, 2.0, side * 0.7);
    traceHead(o, OutfitPaint::Cape, {{-0.40, 178.0}, {-0.42, 174.4}, {-0.42, 171.0}}, 1.3, 2.0);
    traceHead(o, OutfitPaint::Cape, {{-0.42, 167.2}, {-0.38, 163.8}, {-0.30, 160.4}}, 1.1, 1.8);
    traceHead(o, OutfitPaint::Shadow, {{0.22, 178.2}, {0.34, 175.8}, {0.26, 174.0}, {0.38, 172.2}}, 0.28, 2.0);
    // Coleta alta, atada con cinta roja.
    const auto tail = [](double u) { return P{2.5 * std::sin(u * 3), -7.0 - 17.5 * std::sin(u * 1.75), 177.5 + 9.0 * std::sin(u * 3.0) - 37 * u * u}; };
    o.rope(head, OutfitPaint::Hood, tail, [](double u) { return (1.6 + 2.6 * std::sin(kPi * std::pow(u, 0.75))) * (u > 0.98 ? 0.1 : 1.0); }, 16, 12, {1, 0, 0});
    o.rope(head, OutfitPaint::Cape, [=](double u) { return tail(0.06 + 0.09 * u); }, [](double) { return 3.0; }, 3, 12, {1, 0, 0});
}

void dressHelm(Outfit& o) {
    const auto head = OutfitBone::Head;
    const auto helm = [](double a, double z, double extra) {
        return onSection(sectionAt({{185.0, 0.0, 3.4, 2.6}, {184.0, 7.2, 11.0, -4.6}, {181.5, 9.6, 14.2, -8.0}, {174, 10.8, 16.0, -9.8}, {164, 11.2, 16.8, -10.2}, {151, 11.8, 15.6, -10.4}}, z), a, extra, 0.78);
    };
    const auto inside = [](double) { return P{0, 3, 167}; };
    o.on(head, OutfitPaint::Metal).plate([=](double u, double v) { return helm(2 * kPi * v, 185 - 34 * std::pow(u, 1.25), 0); }, 18, 36, 0.9, true, inside);
    const auto strip = [&](OutfitPaint paint, double a0, double a1, double z0, double z1, double extra, int nu, int nv) {
        o.on(head, paint).plate([=](double u, double v) { return helm(a0 + (a1 - a0) * v, z0 + (z1 - z0) * u, extra); }, nu, nv, 0.5, false, inside);
    };
    strip(OutfitPaint::Shadow, -0.85, 0.85, 167.6, 171.2, 0.25, 2, 16);
    strip(OutfitPaint::Brass, -0.13, 0.13, 151.5, 184.2, 0.75, 16, 3);
    strip(OutfitPaint::Brass, -1.3, 1.3, 171.4, 173.6, 0.6, 1, 22);
    strip(OutfitPaint::Brass, -kPi, kPi, 151.2, 153.2, 0.6, 1, 40);
    for (const double side : {1.0, -1.0}) {
        strip(OutfitPaint::Eye, side * 0.36 - 0.10, side * 0.36 + 0.10, 168.7, 170.0, 0.55, 1, 4);
        for (const double a : {0.33, 0.55, 0.77}) strip(OutfitPaint::Shadow, side * a - 0.035, side * a + 0.035, 156.5, 163.5, 0.25, 2, 1);
    }
}

void dressWarlordHead(Outfit& o) {
    const auto head = OutfitBone::Head;
    dressHood(o);
    dressFullMask(o, 1.3);
    for (const double side : {1.0, -1.0}) {
        dressEye(o, OutfitPaint::Shadow, side * 0.40, 169.0, 0.24, 2.0, 1.8, side * 0.8);
        dressEye(o, OutfitPaint::Eye, side * 0.40, 169.0, 0.09, 0.9, 2.05);
        // Cuernos: salen de la frente por delante del borde de la capucha.
        const auto horn = [side](double u) { return P{side * (5.0 + 19.0 * u), 14.6 + 7.0 * std::sin(u * 2.2), 175.5 + 20.0 * std::pow(u, 1.5)}; };
        o.rope(head, OutfitPaint::Mask, horn, [](double u) { return 2.7 * std::pow(1 - u, 0.7); }, 14, 12);
        o.rope(head, OutfitPaint::Leather, [=](double u) { return horn(0.16 + 0.08 * u); }, [](double) { return 2.75; }, 2, 12);
        traceHead(o, OutfitPaint::Shadow, {{side * 0.62, 163.0}, {side * 0.50, 158.4}}, 0.5, 1.6);
    }
    for (const double z : {161.4, 159.4}) traceHead(o, OutfitPaint::Shadow, {{-0.30, z}, {0.0, z - 0.4}, {0.30, z}}, 0.55, 1.7);
    traceHead(o, OutfitPaint::Shadow, {{0, 179}, {0, 164}}, 0.35, 1.9);
    o.ball(head, OutfitPaint::Rune, add(onHead(0, 175.4, 2.4), {0, 0.1, 0}), {1.5, 0.9, 1.7});
}

struct TorsoStyle {
    double bulk = 0;
    double hem = 65.5, rag = 9.5;  // Bajo del faldón y altura de sus picos
    bool strap = true, pouch = true;
    OutfitPaint belt = OutfitPaint::Leather;
};
void dressTorso(Outfit& o, const TorsoStyle& style = {}) {
    const double bulk = style.bulk;
    // Túnica en dos tramos que se solapan, para doblarse con la espalda.
    const auto tunic = [bulk](double from, double to, double extra, double seed) {
        return [=](double u, double v) {
            const double z = from + (to - from) * u, a = 2 * kPi * v;
            return onSection(torso(z), a, bulk + extra + 0.35 * std::sin(a * 7 + seed + z * 0.08));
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
    const auto belt = [bulk](double u, double v) { return onSection(torso(105.4 - 6.0 * u), 2 * kPi * v, bulk + 2.3 + 0.35 * std::sin(kPi * u)); };
    o.on(OutfitBone::Pelvis, style.belt).plate(belt, 3, 28, 0.7, true, axis(105.4, 99.4));
    const double front = belt(0.5, 0).y + 0.5;
    o.stroke(OutfitBone::Pelvis, OutfitPaint::Brass, {{-3.6, front, 99.4}, {-3.6, front, 105.6}, {3.6, front, 105.6}, {3.6, front, 99.4}, {-3.6, front, 99.4}}, {0, 1, 0}, 1.2, 0.5);
    o.stroke(OutfitBone::Pelvis, OutfitPaint::Brass, {{0, front, 100}, {0, front, 105}}, {0, 1, 0}, 0.7, 0.6);
    if (style.pouch) {
        o.ball(OutfitBone::Pelvis, OutfitPaint::Leather, {-11.5, 17.2, 94.5}, {4.4, 3.0, 6.0});
        o.stroke(OutfitBone::Pelvis, OutfitPaint::Brass, {{-11.5, 20.0, 95.8}, {-11.5, 20.2, 93.6}}, {0, 1, 0}, 1.2, 0.4);
    }

    // Faldón: un paño por pierna, montados en el centro, para que se abra al correr.
    for (const double side : {1.0, -1.0}) {
        const double seed = side > 0 ? 3 : 8;
        o.on(side > 0 ? OutfitBone::ThighLeft : OutfitBone::ThighRight, OutfitPaint::Tunic).plate([=](double u, double v) {
            const double a = side * (-0.22 + (kPi + 0.40) * v);
            const double hem = style.hem + style.rag * ragged(v, 5, seed);
            const double z = 103.5 + (hem - 103.5) * u;
            const double open = bulk + 1.0 + 5.2 * std::pow(u, 1.2) + (0.25 + 0.8 * u) * std::sin(a * 6 + seed);
            P p = onSection(torso(std::max(82.0, z)), a, open + (side > 0 ? 0.25 : 0.0));
            p.z = z;
            return p;
        }, 8, 25, 0.45, false, [=](double u) { return P{0, 3, 103.5 - 36 * u}; });
    }

    if (!style.strap) return;
    // Correa del saco, del hombro izquierdo a la cadera derecha.
    o.on(OutfitBone::Chest, OutfitPaint::Leather).plate([](double u, double v) {
        const double z = 140 - 33 * u + (v - 0.5) * 4.4;
        return onSection(torso(z), 0.75 - 1.45 * u, 1.9);
    }, 14, 3, 0.6, false, [](double u) { return P{0, 2, 140 - 33 * u}; });
}

// Manto corto acabado en picos: más largo delante y detrás que sobre los brazos. Entre dos ángulos, o entero.
void dressMantle(Outfit& o, OutfitPaint paint, double from = 0, double to = 2 * kPi) {
    const bool whole = to - from > 2 * kPi - 1e-6;
    const auto mantle = [=](double u, double v) {
        const double a = from + (to - from) * v, w = a / (2 * kPi) + 1;
        Section s = sectionAt({{1.0, 9.6, 9.5, -10.0}, {0.78, 18.5, 11.5, -12.6}, {0.55, 26.2, 14.2, -14.8}, {0.28, 29.8, 18.2, -17.0}, {0.0, 31.4, 20.6, -19.2}}, 1 - u);
        const double along = sectionAt({{1.0, 158.5, 0, 0}, {0.78, 156.6, 0, 0}, {0.55, 152.0, 0, 0}, {0.28, 145.0, 0, 0}, {0.0, 135.0, 0, 0}}, 1 - u).width;
        const double fall = std::pow(u, 2.5) * (6.5 * std::pow(std::cos(a), 2) + 8.5 * ragged(std::fmod(w + 0.03, 1.0), 11, 5) - 3.0);
        const double fold = 1.0 * u * std::sin(a * 11 + 0.6);
        P p = onSection(s, a, fold, 0.92);
        p.z = along - fall;
        return p;
    };
    o.on(OutfitBone::Shoulders, paint).plate(mantle, 10, std::max(8, static_cast<int>(44 * (to - from) / (2 * kPi))), 0.6, whole, [](double u) { return P{0, 0, 152 - 22 * u}; });
}
// Bufanda: dos vueltas de tela arrugada alrededor del cuello.
void dressScarf(Outfit& o, OutfitPaint paint) {
    for (int turn = 0; turn < 2; ++turn) {
        o.rope(OutfitBone::Shoulders, paint, [=](double u) {
            const double a = 2 * kPi * u;
            return P{(13.0 - 1.8 * turn) * std::sin(a), 2.0 + (14.6 - 1.6 * turn) * std::cos(a), 151.5 + 4.0 * turn - 2.2 * std::cos(a) + 0.8 * std::sin(a * 2 + turn)};
        }, [=](double u) { return 3.3 - 0.4 * turn + 0.45 * std::sin(u * 2 * kPi * 5 + turn); }, 34, 10, {0, 0, 1});
    }
}
// Capa rígida por la espalda, separada de las piernas para no cruzarse con ellas al correr.
void dressCape(Outfit& o, double from, double to, double hem, double seed) {
    o.on(OutfitBone::Shoulders, OutfitPaint::Cape).plate([=](double u, double v) {
        const double a = from + (to - from) * v;
        double z = 154 + (hem - 154) * u;
        const Section s = sectionAt({{154, 14, 8, -12}, {148, 21, 10, -16.5}, {130, 23, 12, -20.5}, {110, 24, 12, -23.5}, {90, 26, 12, -28}, {60, 30, 12, -36}}, z);
        P p = onSection(s, a, (0.3 + 1.7 * u) * std::sin(a * 8 + seed), 0.95);
        p.z = z + 6.0 * std::pow(u, 4) * ragged(v, 7, seed);
        return p;
    }, 14, 30, 0.6, false, [=](double u) { return P{0, 0, 154 + (hem - 154) * u}; });
}

void dressSack(Outfit& o) {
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

enum class ArmStyle { Wraps, Bracer, Bare };
struct LimbStyle {
    ArmStyle left = ArmStyle::Wraps, right = ArmStyle::Wraps;
    bool legWraps = true;
};
void dressLimbs(Outfit& o, const LimbStyle& style = {}) {
    for (const double side : {1.0, -1.0}) {
        const bool left = side > 0;
        const auto at = [side](double x, double y, double z) { return P{x * side, y, z}; };
        // Antebrazo: vendas cruzadas hasta la muñeca.
        const Frame arm = makeFrame(at(35.0, -1.9, 120.9), at(47.8, 15.7, 104.5), {0, 1, 0}, at(1, 0, 0));
        const auto forearm = [](double x) {
            const double t = std::clamp(x / 27.2, 0.0, 1.0);
            return std::array<double, 3>{5.6 - 1.9 * t, 5.2 - 1.3 * t, -0.35};
        };
        const auto armBone = left ? OutfitBone::ForearmLeft : OutfitBone::ForearmRight;
        const ArmStyle dress = left ? style.left : style.right;
        if (dress == ArmStyle::Bracer) {
            const auto cuff = [=](double x) { auto r = forearm(x); r[0] += 0.7; r[1] += 0.7; return r; };
            o.band(armBone, OutfitPaint::Leather, arm, 9.5, 25.5, 0, cuff, 0.7, 0.5);
            for (const double x : {11.0, 22.6}) o.band(armBone, OutfitPaint::Brass, arm, x, x + 1.5, 0, [=](double at) { auto r = cuff(at); r[0] += 0.5; r[1] += 0.5; return r; }, 0.5);
        }
        for (int i = 0; dress == ArmStyle::Wraps && i < 5; ++i) {
            const double x = 11.6 + 2.75 * i;
            o.band(armBone, OutfitPaint::Wrap, arm, x, x + 2.9, (i % 2 ? -0.7 : 0.8), forearm, 0.45);
        }
        // Pierna: vendas bajo la rodilla y caña de la bota.
        const Frame leg = makeFrame(at(12.3, 2.6, 50.3), at(14.1, -1.0, 8.2), {0, 1, 0}, at(1, 0, 0));
        const auto calf = [](double x) {
            const Section s = sectionAt({{43, 4.6, 5.0, -5.2}, {35, 4.2, 3.7, -5.4}, {28, 5.2, 3.7, -7.6}, {21, 6.4, 3.9, -10.0}, {14, 6.7, 5.0, -10.7}, {7, 6.4, 5.9, -9.2}, {0, 6.0, 7.0, -6.6}}, x);
            return std::array<double, 3>{s.width + 0.5, (s.front - s.back) / 2 + 0.5, (s.front + s.back) / 2};
        };
        const auto calfBone = left ? OutfitBone::CalfLeft : OutfitBone::CalfRight;
        for (int i = 0; style.legWraps && i < 4; ++i) {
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

const Frame kWeapon{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};

// Asta con punta de hierro, atada con una cinta roja. Sirve para la de la mano y las de la espalda.
void forgeJavelin(Outfit& o, OutfitBone bone, const Frame& f, double from, double to) {
    o.band(bone, OutfitPaint::Wood, f, from, to, 0, [](double) { return std::array<double, 3>{0.95, 0.95, 0}; }, 0.3, 0.15);
    for (const double face : {1.0, -1.0}) {
        o.on(bone, OutfitPaint::Metal).plate([=](double u, double v) {
            const double wide = 3.0 * std::min(1.0, 0.35 + u * 3.2) * std::pow(1 - u, 0.75), t = 2 * v - 1;
            return f.at(to - 2 + 20 * u, wide * t, face * (0.1 + 1.0 * (1 - std::abs(t)) * (1 - 0.7 * u)));
        }, 10, 4, 0.05, false, [=](double) { return f.at(to + 6, 0, -face * 4); });
    }
    for (int i = 0; i < 3; ++i) o.band(bone, i == 1 ? OutfitPaint::Wrap : OutfitPaint::Trim, f, to - 8 + 2.2 * i, to - 5.9 + 2.2 * i, 0.2, [](double) { return std::array<double, 3>{1.35, 1.35, 0}; }, 0.3, 0.2);
    o.on(bone, OutfitPaint::Trim).plate([=](double u, double v) { return f.at(to - 7 - 12 * u, -1.2 - 3.2 * u - 1.2 * std::sin(u * 5), 2.2 * (v - 0.5) * (1 + 0.3 * u) + std::sin(u * 6) * 0.8); }, 7, 2, 0.2, false,
                                      [=](double) { return f.at(to - 10, 2, 0); });
}
void dressQuiver(Outfit& o) {
    const Frame f = makeFrame({2.5, -20.5, 100}, {10.5, -22.5, 141}, {0, -1, 0}, {1, 0, 0});
    const auto wall = [](double x) { return std::array<double, 3>{5.0 + 0.03 * x, 4.6 + 0.03 * x, 0}; };
    o.band(OutfitBone::Chest, OutfitPaint::Leather, f, 0, 40, 0, wall, 0.7, 0.4);
    o.band(OutfitBone::Chest, OutfitPaint::Shadow, f, 36.0, 36.4, 0, [](double) { return std::array<double, 3>{0.1, 0.1, 0}; }, 0.1, 0);
    o.ball(OutfitBone::Chest, OutfitPaint::Leather, f.at(0, 0, 0), {5.0, 4.6, 3.0});
    for (const double x : {3.0, 34.5}) o.band(OutfitBone::Chest, OutfitPaint::Brass, f, x, x + 2.2, 0, [=](double at) { auto r = wall(at); r[0] += 0.8; r[1] += 0.8; return r; }, 0.5);
    const double lean[] = {0.0, 0.18, 0.35, 0.53};
    for (int i = 0; i < 4; ++i) {
        const P dir = unit({std::sin(lean[i]), -0.10 - 0.05 * (i % 2), std::cos(lean[i])});
        const P base = f.at(23, (i - 1.5) * 1.6, (i % 2 ? 1.6 : -1.6));
        forgeJavelin(o, OutfitBone::Chest, makeFrame(base, add(base, dir), {0, -1, 0}, {1, 0, 0}), 0, 70 + 6.0 * (i % 2));
    }
}
void forgeSword(Outfit& o) {
    const auto weapon = OutfitBone::Weapon;
    for (const double face : {1.0, -1.0}) {
        o.on(weapon, OutfitPaint::Metal).plate([=](double u, double v) {
            const double wide = 1.9 * (1 - 0.25 * u) * std::min(1.0, (1 - u) * 11 + 0.03), t = 2 * v - 1;
            return P{14 + 101 * u, wide * t, face * (0.05 + 0.5 * (1 - std::abs(t)))};
        }, 24, 4, 0.05, false, [=](double u) { return P{14 + 101 * u, 0, -face * 3}; });
    }
    o.band(weapon, OutfitPaint::Leather, kWeapon, -4.5, 13.0, 0, [](double x) { return std::array<double, 3>{1.35 + 0.1 * std::sin(x * 5), 1.2 + 0.1 * std::sin(x * 5), 0}; }, 0.3, 0.2);
    o.ball(weapon, OutfitPaint::Brass, {-5.6, 0, 0}, {1.9, 1.9, 1.5});
    // Guarda en media luna, hacia la hoja.
    o.rope(weapon, OutfitPaint::Brass, [](double u) { const double t = 2 * u - 1; return P{12.8 + 4.0 * t * t, 8.0 * t, 0}; }, [](double u) { return 1.15 - 0.5 * std::pow(std::abs(2 * u - 1), 2); }, 14, 10, {0, 0, 1});
    o.ball(weapon, OutfitPaint::Rune, {13.0, 0, 0.9}, {0.8, 0.8, 0.6}, 4, 8);
}

// Hombrera: losa inclinada sobre el hombro. side 1 = izquierda.
void dressPauldron(Outfit& o, double side, double size, double thick, bool rune, double lift = 0) {
    const auto bone = side > 0 ? OutfitBone::UpperarmLeft : OutfitBone::UpperarmRight;
    const Frame f = makeFrame({side * (13.5 + lift * 0.7), -1.8, 158.5 + thick * 0.6 + lift}, {side * (33.5 + lift * 0.7), -1.8, 139.5 + thick * 0.6 + lift}, {side * 0.69, 0, 0.72}, {0, 1, 0});
    o.slab(bone, OutfitPaint::Stone, f, cutBlock(27 * size, 13 * size, 5 * size), thick, thick * 0.35);
    if (rune) o.spiral(bone, f, 13.5 * size, 0, thick, 5.6 * size, 1.3 * size);
    o.band(bone, OutfitPaint::Leather, makeFrame({side * 19.9, -1.9, 146}, {side * 35, -1.9, 120.9}, {0, 1, 0}, {side, 0, 0}), 13.5, 16.5, 0, [](double) { return std::array<double, 3>{6.2, 6.6, -0.4}; }, 0.5);
}

void dressStone(Outfit& o) {
    // Pecho y espalda: dos losas colgadas de tirantes.
    const Frame front = makeFrame({0, 20.6, 111}, {0, 21.4, 146}, {0, 1, 0}, {-1, 0, 0}), back = makeFrame({0, -18.0, 108}, {0, -19.4, 146}, {0, -1, 0}, {1, 0, 0});
    o.slab(OutfitBone::Chest, OutfitPaint::Stone, front, cutBlock(33, 15.5, 6), 2.4, 1.0);
    o.spiral(OutfitBone::Chest, front, 16.5, 0, 2.4, 8.2, 1.7);
    o.slab(OutfitBone::Chest, OutfitPaint::Stone, back, cutBlock(36, 16, 6), 2.4, 1.0);
    o.stroke(OutfitBone::Chest, OutfitPaint::Shadow, {back.at(35, 5, 2.4), back.at(26, 1, 2.4), back.at(20, 4.5, 2.4), back.at(11, 0.5, 2.4)}, back.z, 0.5, 0.15);
    for (const double side : {1.0, -1.0}) {
        o.on(OutfitBone::Chest, OutfitPaint::Leather).plate([=](double u, double v) {
            const double t = kPi * u, x = side * (11.5 + 4.4 * (v - 0.5));
            return P{x, 1.0 + 20.5 * std::copysign(std::pow(std::abs(std::cos(t)), 0.6), std::cos(t)), 108 + 47.5 * std::pow(std::sin(t), 0.55)};
        }, 24, 2, 0.8, false, [](double) { return P{0, 1, 125}; });
        dressPauldron(o, side, 1.12, 3.6, true);
        // Puños: bloques tallados con argolla de hierro.
        const auto hand = side > 0 ? OutfitBone::HandLeft : OutfitBone::HandRight;
        const Frame f = makeFrame({side * 47.0, 14.0, 107.0}, {side * 51.2, 22.6, 94.0}, {side, 0, 0.2}, {0, 1, 0});
        o.slab(hand, OutfitPaint::Stone, makeFrame(f.at(2, 0, 0), f.at(3, 0, 0), f.z, f.y), cutBlock(27, 13, 4.5), 12.0, 2.6);
        o.spiral(hand, f, 16, 0, 12.0, 6.6, 1.6);
        const Frame face = makeFrame(f.origin, add(f.origin, f.x), f.y, f.z);
        o.spiral(hand, face, 16, 0, 13.0, 6.2, 1.5);
        o.stroke(hand, OutfitPaint::Shadow, {face.at(29, 6, 13.0), face.at(25, 8, 13.0), face.at(21.5, 6.6, 13.0)}, face.z, 0.5, 0.15);
        o.band(hand, OutfitPaint::Metal, f, -4.5, 3.5, 0, [](double x) { return std::array<double, 3>{7.4 + 0.3 * x, 7.2 + 0.3 * x, 0}; }, 1.0, 0.3);
        for (int i = 0; i < 8; ++i) {
            const double a = 2 * kPi * i / 8;
            const P out = add(mul(f.y, std::sin(a)), mul(f.z, std::cos(a)));
            o.on(hand, OutfitPaint::Brass).rivet(add(f.at(-0.5, 0, 0), mul(out, 7.4)), out, 1.0);
        }
        // Rodilleras: pegadas a la espinilla, que es lo que las mueve, y atadas con dos correas.
        const Frame knee = makeFrame({side * 12.8, 6.6, 36}, {side * 12.4, 9.7, 57}, {0, 1, 0}, {side, 0, 0});
        const auto calf = side > 0 ? OutfitBone::CalfLeft : OutfitBone::CalfRight;
        const Frame shin = makeFrame({side * 12.3, 2.6, 50.3}, {side * 14.1, -1.0, 8.2}, {0, 1, 0}, {side, 0, 0});
        for (const double x : {4.0, 10.5}) o.band(calf, OutfitPaint::Leather, shin, x, x + 2.2, 0, [](double at) { return std::array<double, 3>{6.9, 7.3 - 0.06 * at, -0.4 - 0.14 * at}; }, 0.5);
        o.slab(calf, OutfitPaint::Stone, knee, cutBlock(21, 7.6, 3.4), 1.8, 0.7);
        o.spiral(calf, knee, 12, 0, 1.8, 3.6, 0.9);
    }
}

void dressBanner(Outfit& o) {
    const auto chest = OutfitBone::Chest;
    const Frame pole = makeFrame({3, -27.0, 100}, {9, -28.0, 232}, {0, -1, 0}, {1, 0, 0});
    o.band(chest, OutfitPaint::Wood, pole, 0, 134, 0, [](double) { return std::array<double, 3>{1.4, 1.4, 0}; }, 0.4, 0.1);
    for (const double x : {8.0, 36.0}) o.band(chest, OutfitPaint::Leather, pole, x, x + 3.5, 0.4, [](double) { return std::array<double, 3>{2.4, 2.6, 0}; }, 0.6, 0.4);
    o.slab(chest, OutfitPaint::Leather, makeFrame({3.0, -24.6, 103}, {5, -24.0, 143}, {0, -1, 0}, {1, 0, 0}), cutBlock(39, 6.5, 2.5), 1.6, 0.6);
    const P top = pole.at(127, 0, 0);
    const Frame bar = makeFrame(add(top, {-19.5, -0.2, 0.9}), add(top, {19.5, 0.2, -0.9}), {0, -1, 0}, {0, 0, 1});
    o.band(chest, OutfitPaint::Wood, bar, 0, 39, 0, [](double) { return std::array<double, 3>{1.1, 1.1, 0}; }, 0.4, 0.1);
    for (const double x : {-0.6, 39.4}) o.ball(chest, OutfitPaint::Brass, bar.at(x, 0, 0), {1.7, 1.7, 1.7}, 5, 8);
    o.rope(chest, OutfitPaint::Mask, [=](double u) { return pole.at(133 + 10 * u, 0, 0); }, [](double u) { return 2.6 * (1 - u) * (0.35 + 0.65 * std::min(1.0, u * 6)); }, 8, 8);
    // Paño con dos puntas y el emblema por los dos lados.
    const auto cloth = [=](double u, double v) {
        const double t = 2 * v - 1, drop = (37 + 10 * std::abs(t)) * u;
        return add(top, {17.0 * t * (1 - 0.06 * u), 1.9 * std::sin(v * 7 + u * 3) * u - 1.6, -1.0 - drop + 1.0 * t * (1 - u) * -0.9});
    };
    o.on(chest, OutfitPaint::Trim).plate(cloth, 12, 16, 0.4, false, [=](double) { return add(top, {0, 30, -20}); });
    for (const double face : {1.0, -1.0}) {
        const auto on = [=](double x, double z) {
            P p = cloth(z / 39.0, (x / 17.0 + 1) / 2);
            p.y += face > 0 ? 0.75 : -0.25;
            return p;
        };
        std::vector<P> ring;
        for (int i = 0; i <= 16; ++i) ring.push_back(on(8.0 * std::sin(2 * kPi * i / 16), 16 - 8.0 * std::cos(2 * kPi * i / 16)));
        o.stroke(chest, OutfitPaint::Wrap, ring, {0, face, 0}, 1.4, 0.3);
        o.stroke(chest, OutfitPaint::Wrap, {on(0, 11.5), on(4.2, 19), on(-4.2, 19), on(0, 11.5)}, {0, face, 0}, 1.3, 0.35);
        o.stroke(chest, OutfitPaint::Wrap, {on(0, 24), on(0, 31)}, {0, face, 0}, 1.4, 0.3);
    }
}
} // namespace

std::vector<OutfitPiece> buildOutfit(OutfitKind kind) {
    Outfit o;
    switch (kind) {
        case OutfitKind::Javelineer: {
            dressScoutHead(o);
            dressTorso(o, {0, 74, 3.0, true, true, OutfitPaint::Leather});
            dressCape(o, 2.0, 4.28, 72, 2);
            dressMantle(o, OutfitPaint::Hood, -0.55, 2.2);  // Solo el hombro izquierdo: el derecho queda libre para lanzar
            dressScarf(o, OutfitPaint::Hood);
            o.band(OutfitBone::UpperarmLeft, OutfitPaint::Hood, makeFrame({19.9, -1.9, 146}, {35, -1.9, 120.9}, {0, 1, 0}, {1, 0, 0}), 3, 30, 0, [](double x) { return std::array<double, 3>{7.4 - 0.05 * x, 7.6 - 0.05 * x, -0.4}; }, 0.5, 0.6);
            dressLimbs(o, {ArmStyle::Bracer, ArmStyle::Wraps, true});
            dressQuiver(o);
            forgeJavelin(o, OutfitBone::Weapon, kWeapon, -38, 104);
            break;
        }
        case OutfitKind::Duelist: {
            dressDuelistHead(o);
            dressTorso(o, {-0.4, 80, 5.0, false, false, OutfitPaint::Cape});
            for (int i = 0; i < 5; ++i) {
                const double z = 113 + 6.2 * i, y = torso(z).front + 1.1;
                o.stroke(OutfitBone::Chest, OutfitPaint::Brass, {{-3.8, y, z}, {3.8, y, z}}, {0, 1, 0}, 1.0, 0.5);
            }
            o.on(OutfitBone::ThighRight, OutfitPaint::Cape).plate([](double u, double v) { return P{-9.5 - 1.5 * u + 5.0 * (v - 0.5) * (1 + 0.3 * u), 19.2 + 2.6 * u + 0.5 * std::sin(u * 6), 101 - 27 * u - 3.0 * v * u}; }, 8, 3, 0.4, false,
                                                                    [](double) { return P{-10, 0, 90}; });
            dressCape(o, 1.95, 4.0, 66, 5);
            dressMantle(o, OutfitPaint::Cape, -0.35, 3.5);
            dressScarf(o, OutfitPaint::Cape);
            dressPauldron(o, -1, 0.85, 2.2, true);
            dressLimbs(o, {ArmStyle::Bracer, ArmStyle::Bracer, false});
            for (const double side : {1.0, -1.0}) o.ball(side > 0 ? OutfitBone::CalfLeft : OutfitBone::CalfRight, OutfitPaint::Stone, {side * 12.5, 5.4, 50.5}, {5.6, 5.4, 7.0}, 8, 12);
            forgeSword(o);
            break;
        }
        case OutfitKind::Wallbreaker: {
            dressHelm(o);
            dressTorso(o, {2.2, 72, 8.0, false, false, OutfitPaint::Leather});
            dressLimbs(o, {ArmStyle::Wraps, ArmStyle::Wraps, false});
            dressStone(o);
            break;
        }
        case OutfitKind::Warlord: {
            dressWarlordHead(o);
            dressTorso(o);
            dressCape(o, 1.95, 4.33, 58, 4);
            dressMantle(o, OutfitPaint::Hood);
            dressPauldron(o, -1, 1.0, 2.8, true, 1.0);
            dressPauldron(o, 1, 0.8, 2.2, false, 2.6);
            dressLimbs(o);
            dressBanner(o);
            forgeMachete(o);
            break;
        }
        default: {
            dressRaiderFace(o);
            dressHood(o);
            dressTorso(o);
            dressMantle(o, OutfitPaint::Hood);
            dressSack(o);
            dressLimbs(o);
            forgeMachete(o);
            break;
        }
    }
    return std::move(o.pieces);
}

} // namespace forge
