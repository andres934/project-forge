#include "forge/CreatureModel.h"

#include "ModelBuilder.h"
#include "RigMath.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <utility>

namespace forge {

using namespace model;
using B = CreatureBone;
using C = CreaturePaint;

bool parseCreatureKind(const std::string& name, CreatureKind& out) {
    static constexpr const char* kNames[] = {"lobo", "jabali", "ciervo", "larva"};
    static_assert(std::size(kNames) == static_cast<std::size_t>(CreatureKind::Count));
    std::string low;
    for (const char c : name) low += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    for (std::size_t i = 0; i < std::size(kNames); ++i) {
        if (low == kNames[i]) {
            out = static_cast<CreatureKind>(i);
            return true;
        }
    }
    return false;
}

CreatureLook creatureLook(CreatureKind kind, CreaturePaint paint) {
    constexpr std::size_t kPaints = static_cast<std::size_t>(C::Count);
    // Pelo, oscuro, claro, casco y morro, hueso, piel, placa, surco, musgo, flor, ojo, cristal, brillo.
    static constexpr unsigned kColors[][kPaints] = {
        {0xa08c66, 0x383130, 0xcdbd96, 0x1e1a18, 0xe6dcc0, 0x7f3024, 0x8a7750, 0x4f432d, 0x6f9a35, 0xf3ead2, 0xa9dcf0, 0x9a4dff, 0xff4fc4},
        {0x5c3f2c, 0x2c1d17, 0x76543c, 0x241a16, 0xe3d8ba, 0x9a6458, 0x8c7850, 0x4d402a, 0x6f9a35, 0xf3ead2, 0xf0b83a, 0x9a4dff, 0xff4fc4},
        {0xb27b45, 0x6d4426, 0xe8dab8, 0x2a1f1a, 0xe6dcc0, 0x9a6458, 0x64503c, 0x43342a, 0x86b045, 0xf6efdc, 0x15100d, 0x9a4dff, 0xff4fc4},
        {0x52335f, 0x24152c, 0x7a5a8a, 0x2c1b35, 0xd8cdb0, 0x7a3a6c, 0x776884, 0x453a52, 0x6f9a35, 0xf3ead2, 0xf2c545, 0x9a4dff, 0xff4fc4}};
    static_assert(std::size(kColors) == static_cast<std::size_t>(CreatureKind::Count));
    static constexpr CreatureLook kLooks[kPaints] = {
        {"pelo", 0, 0.95, 0},  {"oscuro", 0, 0.95, 0}, {"claro", 0, 0.95, 0},  {"casco", 0, 0.5, 0}, {"hueso", 0, 0.45, 0}, {"piel", 0, 0.7, 0}, {"placa", 0, 0.9, 0},
        {"surco", 0, 1.0, 0},  {"musgo", 0, 1.0, 0},   {"flor", 0, 0.8, 0},    {"ojo", 0, 0.3, 0.7}, {"cristal", 0, 0.25, 0.14}, {"brillo", 0, 0.4, 0.35}};
    CreatureLook look = kLooks[static_cast<std::size_t>(paint)];
    look.rgb = kColors[static_cast<std::size_t>(kind)][static_cast<std::size_t>(paint)];
    if (kind == CreatureKind::Deer && paint == C::Eye) look.glow = 0;  // El único que no amenaza
    if (kind == CreatureKind::Larva && paint == C::Plate) look.roughness = 0.45;
    return look;
}

const std::array<CreatureJoint, kCreatureBones>& creatureJoints(CreatureKind kind) {
    static const auto tables = [] {
        std::array<std::array<CreatureJoint, kCreatureBones>, static_cast<std::size_t>(CreatureKind::Count)> all{};
        const auto put = [&](CreatureKind k, B bone, B parent, RigPoint at) { all[static_cast<std::size_t>(k)][static_cast<std::size_t>(bone)] = {true, parent, at}; };
        struct Beast { CreatureKind kind; RigPoint neck, head, jaw, tail, front, knee, hip, stifle; };
        const Beast beasts[] = {
            {CreatureKind::Wolf, {44, 0, 70}, {62, 0, 83}, {77, 0, 77}, {-52, 0, 72}, {34, 11, 60}, {34, 12.5, 29}, {-38, 10, 67}, {-29, 13, 37}},
            {CreatureKind::Boar, {56, 0, 66}, {70, 0, 64}, {88, 0, 52}, {-64, 0, 70}, {44, 19, 54}, {45, 21, 23}, {-44, 18, 56}, {-39, 21, 29}},
            {CreatureKind::Deer, {44, 0, 102}, {61, 0, 144}, {72, 0, 141}, {-57, 0, 101}, {38, 11, 90}, {38, 12.5, 46}, {-42, 11, 95}, {-35, 13, 58}}};
        for (const Beast& b : beasts) {
            put(b.kind, B::Body, B::Body, {0, 0, 0});
            put(b.kind, B::Neck, B::Body, b.neck);
            put(b.kind, B::Head, B::Neck, b.head);
            put(b.kind, B::Jaw, B::Head, b.jaw);
            put(b.kind, B::Tail, B::Body, b.tail);
            for (int leg = 0; leg < 4; ++leg) {
                const double side = leg % 2 == 0 ? -1 : 1;
                const RigPoint top = leg < 2 ? b.front : b.hip, mid = leg < 2 ? b.knee : b.stifle;
                const B upper = static_cast<B>(static_cast<int>(B::Upper0) + leg), lower = static_cast<B>(static_cast<int>(B::Lower0) + leg);
                put(b.kind, upper, B::Body, {top.x, side * top.y, top.z});
                put(b.kind, lower, upper, {mid.x, side * mid.y, mid.z});
            }
        }
        put(CreatureKind::Larva, B::Body, B::Body, {0, 0, 0});
        const RigPoint rings[] = {{27, 0, 17}, {5, 0, 19}, {-19, 0, 18}, {-41, 0, 15}, {-59, 0, 11.5}};
        for (int i = 0; i < 5; ++i) put(CreatureKind::Larva, static_cast<B>(static_cast<int>(B::Segment0) + i), B::Body, rings[i]);
        return all;
    }();
    return tables[static_cast<std::size_t>(kind)];
}

LongBody creatureBody(CreatureKind kind) {
    static const LongBody kBodies[] = {{104, 57, 16, 80, 62}, {113, 73, 28, 66, 70}, {95, 59, 17, 130, 95}, {}};
    return kBodies[static_cast<std::size_t>(kind)];
}

double creatureHalfWidth(CreatureKind kind) {
    static constexpr double kWide[] = {16, 31, 17, 17};
    return kWide[static_cast<std::size_t>(kind)];
}

namespace {

struct Ring {
    P c;
    double w = 1, h = 1;  // Medio ancho y medio alto (o medio fondo en las patas)
};

// Tubo redondeado que pasa por sus anillos. u de 0 a 1 recorre los anillos; de -1 a 0 y de 1 a 2 son las puntas.
// Ángulo 0 = hacia dorsal (el lomo), +90° = su derecha.
struct Loft {
    std::vector<Ring> rings;
    P dorsal{0, 0, 1};
    double tip = 0.8;  // Cuánto sobresalen las puntas, respecto al radio

    Ring ring(double u) const {
        const int n = static_cast<int>(rings.size());
        const double at = std::clamp(u, 0.0, 1.0) * (n - 1);
        const int i = std::min(static_cast<int>(at), n - 2);
        const double t = at - i;
        const auto get = [&](int k) { return rings[static_cast<std::size_t>(std::clamp(k, 0, n - 1))]; };
        const Ring a = get(i - 1), b = get(i), c = get(i + 1), d = get(i + 2);
        const auto mix = [t](double p, double q, double r, double s) {
            return 0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s) * t * t + (3 * q - p - 3 * r + s) * t * t * t);
        };
        return {{mix(a.c.x, b.c.x, c.c.x, d.c.x), mix(a.c.y, b.c.y, c.c.y, d.c.y), mix(a.c.z, b.c.z, c.c.z, d.c.z)},
                std::max(0.05, mix(a.w, b.w, c.w, d.w)), std::max(0.05, mix(a.h, b.h, c.h, d.h))};
    }
    Frame frame(double u) const {
        const double k = std::clamp(u, 0.0, 1.0);
        Frame f = makeFrame(ring(std::max(0.0, k - 0.02)).c, ring(std::min(1.0, k + 0.02)).c, dorsal, {0, 1, 0});
        f.origin = ring(k).c;
        return f;
    }
    P centre(double u) const {
        const Ring r = ring(u);
        const double over = u < 0 ? u : u > 1 ? u - 1 : 0;
        const Frame f = frame(u);
        return f.at(std::copysign(std::sin(std::abs(over) * kPi / 2), over) * std::min(r.w, r.h) * tip, 0, 0);
    }
    P at(double u, double angle, double extra = 0) const {
        const Ring r = ring(u);
        const double over = u < 0 ? -u : u > 1 ? u - 1 : 0, shrink = std::cos(over * kPi / 2);
        const Frame f = frame(u);
        return add(centre(u), add(mul(f.y, (r.w + extra) * shrink * std::sin(angle)), mul(f.z, (r.h + extra) * shrink * std::cos(angle))));
    }
    P normal(double u, double angle) const { return unit(sub(at(u, angle, 1), centre(u))); }
};

// Diente irregular pero siempre igual, entre 0 y 1.
double jag(double t, int teeth, double seed) {
    const double x = t * teeth, k = std::floor(x), f = x - k;
    return (1 - std::abs(2 * f - 1)) * (0.6 + 0.4 * std::sin((k + seed) * 12.9898));
}

class Beast {
public:
    std::vector<CreaturePiece> pieces;

    Builder on(B bone, C paint) {
        for (CreaturePiece& p : pieces) {
            if (p.bone == bone && p.paint == paint) return Builder(p);
        }
        pieces.push_back({});
        pieces.back().bone = bone;
        pieces.back().paint = paint;
        return Builder(pieces.back());
    }
    void body(B bone, C paint, const Loft& l, int perRing = 4, int around = 20) {
        const int caps = 4, mid = perRing * (static_cast<int>(l.rings.size()) - 1), total = mid + 2 * caps;
        const auto where = [=](double u) {
            const double i = u * total;
            return i < caps ? i / caps - 1 : i > caps + mid ? 1 + (i - caps - mid) / caps : (i - caps) / mid;
        };
        on(bone, paint).skin([=, &l](double u, double v) { return l.at(where(u), 2 * kPi * v); }, total, around, [=, &l](double u) { return l.centre(where(u)); });
    }
    // Capa pegada a un cuerpo. map(u, v) da su sitio en él: recorrido, ángulo y altura sobre la piel.
    template <class Map>
    void patch(B bone, C paint, const Loft& l, int nu, int nv, double thickness, const Map& map) {
        on(bone, paint).plate([=, &l](double u, double v) {
            const std::array<double, 3> m = map(u, v);
            return l.at(m[0], m[1], m[2]);
        }, nu, nv, thickness, false, [=, &l](double u) { return l.centre(map(u, 0.5)[0]); });
    }
    void ball(B bone, C paint, const P& c, const P& r, int nu = 7, int nv = 10) {
        on(bone, paint).skin([=](double u, double v) {
            const double a = kPi * u, b = 2 * kPi * v;
            return P{c.x + r.x * std::cos(a), c.y + r.y * std::sin(a) * std::cos(b), c.z + r.z * std::sin(a) * std::sin(b)};
        }, nu, nv, [=](double) { return c; });
    }
    // Mancha redonda, casi plana.
    void spot(B bone, C paint, const Loft& l, double u, double angle, double radius, double rise = 0.25) {
        const P n = l.normal(u, angle);
        on(bone, paint).rivet(sub(l.at(u, angle), mul(n, radius * (0.65 - rise))), n, radius);
    }
    // Pincho: cristal, colmillo, púa. w y h son sus medios gruesos en la base.
    void spike(B bone, C paint, const P& base, const P& tip, double w, double h, const P& dorsal, int sides = 6) {
        const Frame f = makeFrame(base, tip, dorsal, {0, 1, 0});
        const double len = length(sub(tip, base));
        on(bone, paint).skin([=](double u, double v) {
            const double a = 2 * kPi * v, r = u < 0.5 ? 1.0 - 0.3 * u : 1.7 * (1 - u);
            return f.at(len * u, w * r * std::sin(a), h * r * std::cos(a));
        }, 4, sides, [=](double u) { return f.at(len * u, 0, 0); });
    }
    // Tubo por una curva que acaba en punta: astas, colmillos curvos.
    void horn(B bone, C paint, std::initializer_list<P> path, double from, double to, const P& dorsal, int around = 8, int perRing = 4) {
        Loft l;
        l.dorsal = dorsal;
        double i = 0;
        for (const P& p : path) {
            const double r = from + (to - from) * std::pow(i++ / (static_cast<double>(path.size()) - 1), 1.3);
            l.rings.push_back({p, r, r});
        }
        body(bone, paint, l, perRing, around);
    }
    // Las dos patas de una pareja. foot: 0 garra, 1 pezuña.
    void legs(bool front, C paint, const std::vector<Ring>& upper, const std::vector<Ring>& lower, bool hoof) {
        for (const int side : {-1, 1}) {
            const int leg = (front ? 0 : 2) + (side > 0 ? 1 : 0);
            const auto mirror = [side](std::vector<Ring> r) {
                for (Ring& k : r) k.c.y *= side;
                return r;
            };
            const B up = static_cast<B>(static_cast<int>(B::Upper0) + leg), low = static_cast<B>(static_cast<int>(B::Lower0) + leg);
            std::vector<Ring> whole = upper;  // El hombro se afina y se mete bajo el lomo, sin escalón
            const Ring first = upper.front();
            whole.insert(whole.begin(), {{first.c.x, first.c.y - first.w * 0.45, first.c.z + first.h * 0.6}, first.w * 0.5, first.h * 0.55});
            const Loft top{mirror(whole), {1, 0, 0}, 0.7}, shin{mirror(lower), {1, 0, 0}, 0.6};
            body(up, paint, top, 4, 16);
            body(low, paint, shin, 3, 12);
            const Ring sole = shin.rings.back();
            const P s = sole.c;
            if (hoof) {
                for (const int toe : {-1, 1}) {
                    const double w = sole.w * 0.55;
                    on(low, C::Horn).skin([=](double u, double v) {
                        const double a = 2 * kPi * v, r = u < 0.01 || u > 0.99 ? 0.05 : 1, z = u < 0.2 ? s.z + 2.5 : u > 0.8 ? 0.0 : s.z + 2.5 - (s.z + 2.5) * (u - 0.2) / 0.6;
                        const double low01 = 1 - z / (s.z + 2.5);
                        return P{s.x + 2.2 * low01 + r * (sole.h * 0.95 + 1.4 * low01) * std::cos(a), s.y + toe * w * 0.95 + r * w * (1 + 0.12 * low01) * std::sin(a), z};
                    }, 5, 12, [=](double) { return P{s.x, s.y + toe * w, s.z / 2}; });
                }
            } else {
                const Loft paw{{{{s.x - 2, s.y, 4.2}, sole.w * 1.05, 4.0}, {{s.x + 4, s.y, 3.8}, sole.w * 1.35, 3.7}, {{s.x + 8, s.y, 2.9}, sole.w * 1.25, 2.8}}, {0, 0, 1}, 0.8};
                body(low, C::Light, paw, 3, 12);
                for (const int toe : {-1, 0, 1}) {
                    const P base{s.x + 9.5 - 0.8 * std::abs(toe), s.y + toe * sole.w * 0.75, 2.4};
                    spike(low, C::Horn, base, add(base, {4.0, 0.3 * toe, -1.8}), 0.7, 0.9, {0, 0, 1}, 5);
                }
            }
        }
    }
    void eyes(const Loft& head, double u, double angle, double radius, double lid) {
        for (const double side : {-1.0, 1.0}) {
            const P n = head.normal(u, side * angle), p = head.at(u, side * angle, -radius * 0.45);
            ball(B::Head, C::Eye, p, {radius, radius, radius});
            // Ceño: la mirada, enfadada o tranquila, sale de aquí.
            if (lid > 0) {
                patch(B::Head, C::Dark, head, 6, 3, 0.5, [=](double a, double v) {
                    return std::array<double, 3>{u - 0.09 + 0.17 * a, side * (angle - 0.10 - 0.17 * v * std::sin(kPi * (0.12 + 0.76 * a)) + lid * (a - 0.45)), 1.0 + 0.3 * std::sin(kPi * a)};
                });
            } else {
                ball(B::Head, C::Flower, add(p, add(mul(n, radius * 0.82), P{0.4, 0, 0.7})), {0.45, 0.45, 0.45}, 5, 6);
            }
        }
    }
    // Oreja en hoja, con el hueco oscuro por delante.
    void ear(double side, const P& base, const P& tip, double w) {
        const P b{base.x, side * base.y, base.z}, t{tip.x, side * tip.y, tip.z}, mid = mul(add(b, t), 0.5);
        const Loft leaf{{{b, w * 0.7, 1.6}, {add(mid, {0, side * 0.8, 0}), w, 1.4}, {t, 0.3, 0.3}}, {1, 0, 0.2}, 0.5};
        body(B::Head, C::Fur, leaf, 5, 12);
        patch(B::Head, C::Dark, leaf, 8, 4, 0.2, [](double u, double v) { return std::array<double, 3>{0.08 + 0.75 * u, (v - 0.5) * 1.9 * (1 - 0.5 * u), 0.18}; });
    }
    // Cresta de púas de pelo a lo largo del lomo.
    void crest(B bone, const Loft& l, double from, double to, int count, double tall, double back, double seed) {
        for (int i = 0; i < count; ++i) {
            const double t = (i + 0.5) / count, u = from + (to - from) * t;
            const double size = tall * (0.75 + 0.35 * std::sin(i * 7.3 + seed));
            const P base = l.at(u, 0.10 * std::sin(i * 5.1), -1.5), n = l.normal(u, 0);
            spike(bone, C::Dark, base, add(add(base, mul(n, size)), {-back * size, 0.8 * std::sin(i * 3.7), 0}), 1.9, size * 0.36, {-1, 0, 0.2});
        }
    }
};

std::vector<CreaturePiece> buildWolf() {
    Beast o;
    // Flaco: pecho hondo, vientre recogido y cadera alta.
    const Loft trunk{{{{-50, 0, 70}, 9, 10}, {{-40, 0, 70}, 13.5, 14.5}, {{-22, 0, 70}, 12.5, 13}, {{-4, 0, 68}, 13.5, 14.5}, {{14, 0, 64.5}, 15.5, 18.5}, {{32, 0, 64}, 16, 20}, {{46, 0, 68}, 12, 15}}};
    const Loft neck{{{{38, 0, 68}, 11.5, 14.5}, {{52, 0, 76}, 10.5, 12.5}, {{64, 0, 83}, 9.5, 10.5}}};
    const Loft head{{{{57, 0, 83}, 8.5, 9.5}, {{66, 0, 85.5}, 11.3, 11}, {{75, 0, 84}, 9.6, 9.4}, {{83, 0, 80.8}, 5.8, 6.2}, {{93, 0, 79}, 4.6, 4.7}, {{101, 0, 78}, 3.8, 3.8}}};
    const Loft jaw{{{{76, 0, 76.5}, 5.6, 3.0}, {{88, 0, 74.4}, 3.9, 2.4}, {{98, 0, 74.4}, 2.8, 1.8}}};
    const Loft tail{{{{-50, 0, 73}, 4, 4}, {{-61, 0, 69}, 6.2, 6.6}, {{-74, 0, 57}, 7.8, 8.4}, {{-84, 0, 43}, 6.2, 6.6}, {{-90, 0, 30}, 1.6, 1.6}}};
    o.body(B::Body, C::Fur, trunk, 5, 26);
    o.body(B::Neck, C::Fur, neck, 5, 22);
    o.body(B::Head, C::Fur, head, 5, 22);
    o.body(B::Jaw, C::Light, jaw, 4, 12);
    o.body(B::Tail, C::Fur, tail, 5, 16);
    o.patch(B::Tail, C::Dark, tail, 8, 24, 0.3, [](double u, double v) { return std::array<double, 3>{0.62 + 0.10 * jag(v, 7, 2) * (1 - u) + 0.42 * u, 2 * kPi * v, 0.4 + 0.5 * (1 - u)}; });
    // Vientre claro, silla oscura y costillas marcadas.
    o.patch(B::Body, C::Light, trunk, 22, 10, 0.3, [](double u, double v) { return std::array<double, 3>{0.1 + 0.9 * u, kPi + (v - 0.5) * (1.7 + 0.35 * jag(u, 11, 1)), 0.35}; });
    o.patch(B::Body, C::Dark, trunk, 34, 8, 0.4, [](double u, double v) {
        return std::array<double, 3>{0.24 + 0.78 * u, (v - 0.5) * (0.35 + 0.75 * smooth(u) + 0.4 * jag(u, 9, 4)), 0.7}; });
    for (const double side : {-1.0, 1.0}) {
        for (int i = 0; i < 4; ++i) {
            o.patch(B::Body, C::Groove, trunk, 8, 1, 0.2, [=](double u, double v) {
                return std::array<double, 3>{0.48 + 0.055 * i - 0.05 * u + 0.012 * (v - 0.5) * std::sin(kPi * u), side * (1.35 + 0.75 * u), 0.22}; });
        }
        // Zarpazos viejos en el cuello.
        for (int i = 0; i < 3; ++i) {
            o.patch(B::Neck, C::Skin, neck, 6, 1, 0.25, [=](double u, double v) {
                return std::array<double, 3>{0.50 + 0.10 * i + 0.09 * u, side * (1.25 + 0.55 * u + 0.09 * (v - 0.5) * std::sin(kPi * u) * 1.4), 0.35}; });
        }
        // Antifaz: del hocico a la mejilla.
        o.patch(B::Head, C::Dark, head, 14, 6, 0.3, [=](double u, double v) {
            const double wide = 0.30 + 0.34 * std::sin(kPi * std::min(1.0, u * 1.05));
            return std::array<double, 3>{0.18 + 0.66 * u, side * (1.02 + 0.10 * u + (v - 0.5) * 2 * wide), 0.35}; });
        o.ear(side, {62, 6.5, 93.5}, {57, 11, 111}, 5.4);
        // Colmillos de arriba y de abajo.
        o.spike(B::Head, C::Bone, {96, side * 3.3, 76.4}, {97, side * 3.7, 70.6}, 1.0, 1.1, {1, 0, 0});
        o.spike(B::Head, C::Bone, {90, side * 4.0, 76.4}, {90.4, side * 4.2, 73}, 0.8, 0.9, {1, 0, 0});
        o.spike(B::Jaw, C::Bone, {93.5, side * 2.7, 75}, {94.4, side * 3.4, 79.4}, 0.8, 0.9, {1, 0, 0});
    }
    o.eyes(head, 0.47, 1.0, 1.9, 0.34);
    o.ball(B::Head, C::Horn, {104, 0, 80}, {2.2, 2.7, 2.2});
    // Crin erizada, del cuello a la grupa.
    o.crest(B::Neck, neck, 0.25, 1.0, 6, 15, 0.5, 1);
    o.crest(B::Body, trunk, 1.0, 0.30, 13, 12, 0.8, 3);
    o.legs(true, C::Fur, {{{34, 10.5, 66}, 6.5, 10.5}, {{33.5, 12, 53}, 5.6, 8}, {{32, 12.5, 41}, 4.4, 5.6}, {{34, 12.5, 29}, 3.5, 4.0}},
           {{{34, 12.5, 30}, 3.6, 4.1}, {{35, 12.5, 18}, 3.0, 3.2}, {{35, 12.5, 7}, 3.4, 3.6}}, false);
    o.legs(false, C::Fur, {{{-38, 9.5, 72}, 7, 13}, {{-36, 12, 57}, 7, 11.5}, {{-31, 13, 45}, 5, 7.2}, {{-29, 13, 37}, 4.1, 5}},
           {{{-29, 13, 38}, 4.1, 5}, {{-37, 13, 28}, 3.4, 4.1}, {{-45, 13, 20}, 3.0, 3.6}, {{-44, 13, 7}, 3.1, 3.4}}, false);
    return std::move(o.pieces);
}

std::vector<CreaturePiece> buildBoar() {
    Beast o;
    const Loft trunk{{{{-60, 0, 62}, 16, 18}, {{-46, 0, 62}, 25, 25}, {{-22, 0, 63}, 28.5, 28.5}, {{4, 0, 66}, 30, 32}, {{28, 0, 69}, 30.5, 34}, {{48, 0, 68}, 26.5, 29}, {{62, 0, 66}, 19, 21}}};
    const Loft neck{{{{48, 0, 68}, 23, 26}, {{62, 0, 66.5}, 21, 23}, {{74, 0, 64}, 18.5, 19.5}}};
    const Loft head{{{{64, 0, 65}, 17, 18.5}, {{77, 0, 64}, 17, 17.5}, {{90, 0, 59.5}, 12.5, 13.2}, {{102, 0, 55}, 8.6, 9.0}, {{113, 0, 52.5}, 7.2, 7.4}}, {0, 0, 1}, 0.2};
    const Loft jaw{{{{84, 0, 50.5}, 9.5, 5}, {{97, 0, 47.2}, 6.4, 3.6}, {{107, 0, 46.6}, 4.6, 2.6}}};
    o.body(B::Body, C::Fur, trunk, 5, 30);
    o.body(B::Neck, C::Fur, neck, 5, 26);
    o.body(B::Head, C::Fur, head, 5, 24);
    o.body(B::Jaw, C::Light, jaw, 4, 14);
    // Jeta y agujeros.
    const Loft snout{{{{111.5, 0, 52.6}, 7.8, 8.2}, {{114.5, 0, 52.2}, 8.4, 9.0}, {{116.5, 0, 52}, 7.6, 8.2}}, {0, 0, 1}, 0.15};
    o.body(B::Head, C::Skin, snout, 3, 18);
    for (const double side : {-1.0, 1.0}) o.ball(B::Head, C::Horn, {117.4, side * 3.1, 52.6}, {0.7, 1.5, 2.3});
    // Corteza de roble: cuatro placas solapadas que cuelgan en pico, con sus vetas y su musgo.
    struct Bark { double from, to, reach; };
    const Bark barks[] = {{0.80, 0.60, 1.42}, {0.635, 0.41, 1.55}, {0.445, 0.22, 1.50}, {0.255, 0.03, 1.36}};
    int n = 0;
    for (const Bark& k : barks) {
        const double seed = ++n;
        const auto lift = [](double u, double v) { return 1.8 + 1.7 * u + 0.8 * std::cos((v - 0.5) * 5); };
        const auto edge = [=](double u, double v) {
            const double t = 2 * v - 1;  // Los picos de abajo: el largo del faldón cambia a lo largo de la placa
            const double drop = k.reach * (0.80 + 0.20 * (1 - std::abs(2 * u - 1)) + 0.04 * std::sin(u * 17 + seed));
            return std::array<double, 2>{k.from + (k.to - k.from) * u + 0.012 * std::sin(v * 23 + seed), t * drop};
        };
        o.patch(B::Body, C::Plate, trunk, 8, 26, 3.2, [=](double u, double v) {
            const auto e = edge(u, v);
            return std::array<double, 3>{e[0], e[1], lift(u, v) + 0.35 * std::sin(v * 61 + seed * 2)};
        });
        for (int i = 0; i < 9; ++i) {
            const double v0 = 0.09 + 0.82 * i / 8.0;
            o.patch(B::Body, C::Groove, trunk, 10, 1, 0.3, [=](double u, double v) {
                const double uu = 0.12 + 0.74 * u, vv = v0 + 0.012 * std::sin(u * 7 + i + seed) + 0.011 * (v - 0.5) * std::sin(kPi * u);
                const auto e = edge(uu, vv);
                return std::array<double, 3>{e[0], e[1], lift(uu, vv) + 0.55};
            });
        }
        for (int i = 0; i < 5; ++i) {
            const double u = 0.25 + 0.5 * (0.5 + 0.5 * std::sin(i * 4.1 + seed * 2.3)), v = 0.5 + 0.17 * std::sin(i * 2.4 + seed * 1.7);
            const auto e = edge(u, v);
            const P p = trunk.at(e[0], e[1], lift(u, v) - 0.6), m = trunk.normal(e[0], e[1]);
            const double r = 3.4 + 1.8 * std::sin(i * 3.3 + seed);
            o.on(B::Body, C::Moss).rivet(sub(p, mul(m, r * 0.35)), m, r * 1.45);
        }
    }
    // Frente de corteza y crin entre las orejas y la joroba.
    o.patch(B::Head, C::Plate, head, 8, 12, 2.0, [](double u, double v) {
        const double t = 2 * v - 1;
        return std::array<double, 3>{0.10 + 0.42 * u + 0.07 * (1 - std::abs(t)) * u, t * (0.95 - 0.25 * u), 1.6 + 0.4 * std::sin(v * 19)}; });
    for (int i = 0; i < 5; ++i) {
        o.patch(B::Head, C::Groove, head, 6, 1, 0.3, [=](double u, double v) {
            return std::array<double, 3>{0.15 + 0.34 * u, (i - 2) * 0.3 + 0.05 * std::sin(u * 6 + i) + 0.05 * (v - 0.5) * std::sin(kPi * u), 2.15}; });
    }
    o.crest(B::Neck, neck, 0.95, 0.1, 5, 17, 0.35, 2);
    o.crest(B::Body, trunk, 0.97, 0.79, 4, 21, 0.45, 5);
    for (const double side : {-1.0, 1.0}) {
        o.ear(side, {72, 12, 77}, {63, 22, 92}, 6.0);
        // Colmillos: el grande sube curvado; el pequeño, por delante.
        o.horn(B::Jaw, C::Bone, {{98, side * 6.5, 48}, {102, side * 12, 50}, {105, side * 15.5, 57}, {102.5, side * 16.5, 67}}, 2.7, 0.3, {1, 0, 0}, 9);
        o.horn(B::Jaw, C::Bone, {{104, side * 5, 48}, {108, side * 9.5, 50}, {110.5, side * 11, 57}}, 1.9, 0.25, {1, 0, 0}, 8);
    }
    o.eyes(head, 0.44, 1.0, 1.9, 0.30);
    o.horn(B::Tail, C::Fur, {{-62, 0, 70}, {-70, 0, 71}, {-75, 1, 64}, {-76, 2, 54}}, 2.2, 1.3, {0, 1, 0}, 8);
    o.ball(B::Tail, C::Dark, {-76, 2, 49}, {2.6, 2.6, 6.0});
    o.legs(true, C::Fur, {{{43, 18, 62}, 10, 15}, {{44, 20.5, 45}, 9.5, 12}, {{45, 21, 31}, 7.2, 8.4}, {{45, 21, 23}, 6.2, 6.9}},
           {{{45, 21, 24}, 6.2, 6.8}, {{45, 21, 14}, 5.2, 5.6}, {{45, 21, 6.5}, 5.5, 6.0}}, true);
    o.legs(false, C::Fur, {{{-43, 17, 64}, 11, 18}, {{-42, 20.5, 48}, 10.5, 15}, {{-40, 21, 35}, 8.0, 10}, {{-39, 21, 29}, 6.8, 8}},
           {{{-39, 21, 30}, 6.8, 7.8}, {{-45, 21, 18}, 5.3, 6.0}, {{-45, 21, 6.5}, 5.4, 5.9}}, true);
    return std::move(o.pieces);
}

std::vector<CreaturePiece> buildDeer() {
    Beast o;
    const Loft trunk{{{{-55, 0, 99}, 9, 10}, {{-44, 0, 98}, 15.5, 17}, {{-22, 0, 95.5}, 15.8, 17.5}, {{2, 0, 93.5}, 16.6, 20}, {{24, 0, 95}, 17, 21.5}, {{41, 0, 98}, 13.5, 17.5}, {{48, 0, 101}, 8, 11}}, {0, 0, 1}, 0.45};
    const Loft neck{{{{36, 0, 99.5}, 14, 19.5}, {{49, 0, 116}, 8.8, 12}, {{57, 0, 131}, 7.0, 9}, {{60, 0, 145}, 6.4, 7.6}}, {-1, 0, 0.6}, 0.8};
    const Loft head{{{{55, 0, 147}, 6.3, 7.2}, {{64, 0, 148.5}, 7.8, 8.2}, {{74, 0, 146}, 6.2, 6.7}, {{84, 0, 142.3}, 4.3, 4.8}, {{93, 0, 139.8}, 3.7, 3.9}}};
    const Loft jaw{{{{71, 0, 140.5}, 4.0, 2.4}, {{82, 0, 137.4}, 2.8, 1.8}, {{90, 0, 136.6}, 2.2, 1.4}}};
    o.body(B::Body, C::Fur, trunk, 5, 26);
    o.body(B::Neck, C::Fur, neck, 6, 20);
    o.body(B::Head, C::Fur, head, 5, 20);
    o.body(B::Jaw, C::Light, jaw, 4, 10);
    o.patch(B::Body, C::Light, trunk, 24, 10, 0.3, [](double u, double v) { return std::array<double, 3>{0.04 + 0.86 * u, kPi + (v - 0.5) * (1.6 + 0.2 * jag(u, 13, 2)), 0.35}; });
    // Golilla de pelo oscuro en el pecho, a mechones.
    o.patch(B::Neck, C::Dark, neck, 14, 26, 0.7, [](double u, double v) {
        const double t = 2 * v - 1;
        return std::array<double, 3>{0.86 - (0.60 + 0.26 * jag(v, 7, 3) + 0.10 * (1 - t * t)) * u, kPi + t * 1.75, 0.8 + 2.6 * u}; });
    for (const double side : {-1.0, 1.0}) {
        for (int i = 0; i < 9; ++i) {
            o.spot(B::Body, C::Light, trunk, 0.17 + 0.072 * i, side * (0.55 + 0.22 * (i % 2) + 0.05 * std::sin(i * 3.0)), 1.9 - 0.25 * (i % 3), 0.18);
            if (i % 2 == 0) o.spot(B::Body, C::Light, trunk, 0.20 + 0.072 * i, side * 1.12, 1.5, 0.18);
        }
        o.ear(side, {60, 6, 152.5}, {53, 21, 158}, 4.6);
        // Astas como ramas, con brotes y flores en las puntas.
        const double s = side;
        o.horn(B::Head, C::Plate, {{61, s * 3.8, 154}, {54, s * 8.5, 165}, {48, s * 15, 177}, {49, s * 19, 190}, {54, s * 18.5, 201}}, 2.3, 0.8, {1, 0, 0}, 9);
        o.horn(B::Head, C::Plate, {{58, s * 5.8, 158}, {66, s * 10, 163}, {71, s * 11.5, 171}}, 1.6, 0.6, {0, 0, 1}, 7);
        o.horn(B::Head, C::Plate, {{49.5, s * 13, 173}, {57, s * 19, 178}, {62, s * 23, 186}}, 1.5, 0.6, {0, 0, 1}, 7);
        o.horn(B::Head, C::Plate, {{48, s * 17.5, 184}, {40, s * 21, 191}, {37, s * 21.5, 199}}, 1.3, 0.55, {0, 0, 1}, 7);
        const P buds[] = {{54, s * 18.5, 201}, {71, s * 11.5, 171}, {62, s * 23, 186}, {37, s * 21.5, 199}, {49, s * 19, 191}, {47.5, s * 15.5, 178.5}};
        int k = 0;
        for (const P& b : buds) {
            for (int leaf = 0; leaf < 3; ++leaf) {
                const double a = 2.1 * leaf + k, reach = 4.6 - 0.5 * (k % 3);
                const P out{std::cos(a), std::sin(a), 0.55}, tip = add(b, mul(out, reach)), mid = add(b, mul(out, reach * 0.55));
                const Loft blade{{{b, 0.5, 0.4}, {mid, 1.9, 0.5}, {tip, 0.25, 0.2}}, {0, 0, 1}, 0.5};
                o.body(B::Head, C::Moss, blade, 2, 6);
            }
            if (k % 2 == 0) o.ball(B::Head, C::Flower, add(b, {0, 0, 1.4}), {1.25, 1.25, 1.1}, 5, 8);
            ++k;
        }
    }
    o.eyes(head, 0.42, 1.12, 1.75, 0);
    o.ball(B::Head, C::Horn, {96, 0, 140.6}, {1.8, 2.5, 2.0});
    const Loft tail{{{{-55, 0, 104}, 3, 3}, {{-62, 0, 101}, 4.6, 5}, {{-65, 0, 92}, 1.6, 2}}};
    o.body(B::Tail, C::Light, tail, 4, 12);
    o.legs(true, C::Fur, {{{38, 10.5, 99}, 6, 10}, {{38, 12, 82}, 5.2, 7.4}, {{37, 12.5, 63}, 3.6, 4.7}, {{38, 12.5, 46}, 3.1, 3.5}},
           {{{38, 12.5, 47}, 3.2, 3.6}, {{38, 12.5, 26}, 2.3, 2.6}, {{38.5, 12.5, 9}, 2.7, 3.0}}, true);
    o.legs(false, C::Fur, {{{-42, 10, 103}, 7.5, 13.5}, {{-40, 12.5, 85}, 7, 11.5}, {{-36, 13, 69}, 4.6, 6.6}, {{-35, 13, 58}, 3.6, 4.6}},
           {{{-35, 13, 59}, 3.6, 4.6}, {{-43, 13, 47}, 2.9, 3.6}, {{-50, 13, 37}, 2.7, 3.2}, {{-47, 13, 22}, 2.3, 2.6}, {{-46, 13, 9}, 2.7, 3.0}}, true);
    return std::move(o.pieces);
}

std::vector<CreaturePiece> buildLarva() {
    Beast o;
    struct Part { double w, h, half; };  // Medio ancho, medio alto y medio largo
    const Part parts[] = {{15, 14.5, 12.5}, {17, 17, 13}, {16, 16.5, 13}, {13.2, 13.2, 11.5}, {9.6, 9.8, 10}};
    for (int i = 0; i < 5; ++i) {
        const B bone = static_cast<B>(static_cast<int>(B::Segment0) + i);
        const RigPoint at = creatureJoints(CreatureKind::Larva)[static_cast<std::size_t>(bone)].at;
        const Part p = parts[i];
        const double z = std::max(at.z, p.h + 1.5);
        const Loft bag{{{{at.x + p.half * 0.62, 0, z}, p.w * 0.72, p.h * 0.74}, {{at.x, 0, z}, p.w, p.h}, {{at.x - p.half * 0.62, 0, z}, p.w * 0.72, p.h * 0.74}}, {0, 0, 1}, 0.55};
        o.body(bone, C::Fur, bag, 3, 16);
        // Placa del lomo, como la de la bestia: monta sobre el anillo de detrás.
        o.patch(bone, C::Plate, bag, 6, 14, 1.2, [=](double u, double v) {
            const double t = 2 * v - 1;
            return std::array<double, 3>{-0.35 + 1.55 * u, t * (1.55 + 0.12 * std::sin(u * 9 + i)), 1.2 + 1.6 * u * u}; });
        if (i > 0) {
            // Cristales: uno alto en medio y dos bajos a los lados.
            const double tall = i == 4 ? 9 : 17 - 2.2 * std::abs(i - 1.5);
            const struct { double u, angle, size; } shards[] = {{0.45, 0, 1}, {0.62, 0.55, 0.62}, {0.30, -0.60, 0.55}};
            for (const auto& c : shards) {
                const P n = bag.normal(c.u, c.angle), base = bag.at(c.u, c.angle, 0.6);
                o.spike(bone, C::Crystal, base, add(add(base, mul(n, tall * c.size)), {-tall * c.size * 0.28, 0, 0}), 2.6 * std::sqrt(c.size), 2.6 * std::sqrt(c.size), {1, 0, 0}, 5);
            }
        }
        if (i < 4) {
            for (const double side : {-1.0, 1.0}) {
                o.horn(bone, C::Horn, {{at.x, side * p.w * 0.75, z - p.h * 0.45}, {at.x + 1, side * (p.w + 4), z - p.h * 0.35}, {at.x + 2, side * (p.w + 7), 0.8}}, 1.7, 0.5, {1, 0, 0}, 6, 2);
            }
        }
    }
    // Cabeza: boca que brilla por dentro, pinzas y tres ojos por lado.
    const B head = B::Segment0;
    const RigPoint c = creatureJoints(CreatureKind::Larva)[static_cast<std::size_t>(head)].at;
    o.ball(head, C::Dark, {c.x + 10.5, 0, c.z - 1}, {4.2, 7.4, 7.0}, 8, 14);
    o.ball(head, C::Glow, {c.x + 12.8, 0, c.z - 1}, {3.0, 4.8, 4.6}, 8, 12);
    for (const double side : {-1.0, 1.0}) {
        o.horn(head, C::Bone, {{c.x + 9, side * 8.5, c.z - 2}, {c.x + 17, side * 13, c.z - 3}, {c.x + 25, side * 10.5, c.z - 4}, {c.x + 29.5, side * 3.5, c.z - 5}}, 2.7, 0.35, {0, 0, 1}, 8);
        const struct { double x, y, z, r; } eyes[] = {{8.2, 8.6, 6.6, 1.7}, {5.0, 11.6, 5.0, 1.25}, {9.6, 5.0, 9.0, 1.15}};
        for (const auto& e : eyes) o.ball(head, C::Eye, {c.x + e.x, side * e.y, c.z + e.z}, {e.r, e.r, e.r}, 6, 8);
        o.spike(head, C::Crystal, {c.x - 1, side * 5.5, c.z + 13}, {c.x - 6, side * 9, c.z + 25}, 2.4, 2.4, {1, 0, 0}, 5);
    }
    // Aguijón de cristal en la cola.
    const RigPoint t = creatureJoints(CreatureKind::Larva)[static_cast<std::size_t>(B::Segment4)].at;
    o.horn(B::Segment4, C::Crystal, {{t.x - 7, 0, t.z + 3}, {t.x - 15, 0, t.z + 6}, {t.x - 21, 0, t.z + 14}, {t.x - 23, 0, t.z + 24}}, 3.0, 0.3, {0, 1, 0}, 6, 3);
    return std::move(o.pieces);
}

double mixed(double a, double b, double t) { return a + (b - a) * t; }

// La ola que recorre la larva; el paso ya lleva dentro lo que avanza, así que cambiar de velocidad no la hace saltar.
double larvaWave(const CreatureState& s, int segment) { return s.time * 6 + s.gait - segment * 0.9 + s.seed; }

// Al trote las patas van en diagonal; al galope, las de delante juntas y las de detrás juntas.
double legPhase(const CreatureState& s, int leg) {
    static constexpr double kTrot[4] = {0, kPi, kPi, 0}, kGallop[4] = {0, 0.35, kPi, kPi + 0.35};
    return s.gait + (s.gallop ? kGallop[leg] : kTrot[leg]);
}

CreaturePose larvaPose(const CreatureState& s) {
    CreaturePose pose{};
    const double alive = 1 - s.fall, wiggle = alive * (4 + 7 * s.run);
    for (int i = 0; i < 5; ++i) {
        BonePose& b = pose[static_cast<std::size_t>(B::Segment0) + static_cast<std::size_t>(i)];
        const double wave = larvaWave(s, i);
        b.y = i == 0 ? 0 : std::sin(wave) * wiggle * (0.5 + 0.15 * i);
        b.yaw = i == 0 ? 0 : std::cos(wave) * wiggle * 0.9;
        b.z = std::abs(std::sin(wave * 0.5)) * 3 * s.run * alive;
        // Antes de morder levanta la parte de delante; al morder se lanza.
        const double rear = i == 0 ? 1 : i == 1 ? 0.45 : 0;
        b.z += s.telegraph * alive * 26 * rear;
        b.pitch = s.telegraph * alive * 34 * rear;
        b.x = s.lunge * alive * (22 - 5.5 * i) - s.telegraph * alive * 5 * rear;
        // Un golpe la encoge como un fuelle, levanta la cabeza y la dobla hacia el otro lado.
        const double hurt = s.hurt * alive;
        b.x -= hurt * (i == 0 ? 11 : i == 1 ? 7 : i == 2 ? 3 : 0);
        b.z += hurt * (i == 0 ? 9 : i == 1 ? 6 : 0);
        b.pitch += hurt * (i == 0 ? 26 : i == 1 ? 10 : 0);
        b.yaw -= hurt * s.hurtSide * (i < 2 ? 24 : 10);
        b.y -= hurt * s.hurtSide * (i < 2 ? 9 : 4);
        const double dazed = s.dazed * alive;
        b.yaw += dazed * std::sin(s.time * 5 - i * 0.7) * 9;
        b.pitch -= dazed * (i == 0 ? 12 : 0);
        b.yaw += s.fall * (i - 2) * 16;  // Muerta queda enroscada
        b.x += s.fall * std::abs(i - 2) * (i < 2 ? -2.5 : 2.5);
    }
    return pose;
}

} // namespace

std::vector<CreaturePiece> buildCreature(CreatureKind kind) {
    switch (kind) {
        case CreatureKind::Boar: return buildBoar();
        case CreatureKind::Deer: return buildDeer();
        case CreatureKind::Larva: return buildLarva();
        default: return buildWolf();
    }
}

CreaturePose creaturePose(CreatureKind kind, const CreatureState& s) {
    if (kind == CreatureKind::Larva) return larvaPose(s);
    CreaturePose pose{};
    const auto bone = [&](B b) -> BonePose& { return pose[static_cast<std::size_t>(b)]; };
    const bool deer = kind == CreatureKind::Deer, boar = kind == CreatureKind::Boar;
    const double alive = 1 - s.fall, run = std::clamp(s.run, 0.0, 1.2) * alive;
    const bool charging = s.strike == 'C' && s.telegraph > 0;

    // El paso se abre entero enseguida: andando despacio da menos pasos, no más cortos. Si no, los pies resbalan.
    const double step = std::max(run, std::min(1.0, run * 2.5));
    const double swing = (s.gallop ? 40 : 28) * (boar ? 0.85 : 1.0) * step;
    for (int i = 0; i < 4; ++i) {
        const double phase = legPhase(s, i);
        double upper = std::sin(phase) * swing;
        double lower = -std::max(0.0, std::cos(phase)) * swing * 1.5;  // Se dobla mientras vuelve adelante
        if (charging && i == 0) {
            upper = mixed(upper, 12 + std::sin(s.time * 14) * 24, alive);  // Escarba antes de cargar
            lower = mixed(lower, -30 - std::sin(s.time * 14 + 1) * 24, alive);
        }
        BonePose& up = bone(static_cast<B>(static_cast<int>(B::Upper0) + i));
        BonePose& low = bone(static_cast<B>(static_cast<int>(B::Lower0) + i));
        up.pitch = upper + s.fall * (i < 2 ? 24 - 9 * (i % 2) : -16 + 12 * (i % 2));
        low.pitch = lower - s.fall * (i < 2 ? 34 - 14 * (i % 2) : 18);
    }

    BonePose& body = bone(B::Body);
    body.z = std::abs(std::sin(s.gait)) * (s.gallop ? 7 : 2.5) * run + 0.4 * std::sin(s.time * 2.1 + s.seed) * alive;
    body.pitch = s.gallop ? std::sin(s.gait * 2) * 4 * run : 0;

    // Cuello y cabeza se reparten el gesto; la cabeza compensa para seguir mirando al frente.
    double neck = 0, head = 0, jaw = 0, forward = 0;
    const double graze = s.graze * alive * (1 - std::min(1.0, s.run * 2));
    neck -= graze * (deer ? 130 : boar ? 24 : 48);
    head += graze * (deer ? 62 : boar ? -14 : 4);
    jaw -= graze * 5 * (0.5 + 0.5 * std::sin(s.time * 7 + s.seed));  // Mastica
    neck -= s.stalk * alive * (deer ? 0 : 24);
    head += s.stalk * alive * (deer ? 0 : 20);
    if (s.telegraph > 0) {
        if (charging) {
            body.pitch -= 6 * s.telegraph * alive;  // Baja la cabeza y se echa atrás
            neck -= 16 * s.telegraph * alive;
            head -= 10 * s.telegraph * alive;
            forward -= 6 * s.telegraph * alive;
        } else {
            neck += 20 * s.telegraph * alive;  // Levanta la cabeza y enseña los dientes
            head -= 6 * s.telegraph * alive;
            jaw -= 24 * s.telegraph * alive;
            forward -= 8 * s.telegraph * alive;
        }
    }
    neck -= s.charge * alive * 14;
    head -= s.charge * alive * 10;
    neck -= s.lunge * alive * 22;
    jaw -= s.lunge * alive * 14;
    forward += s.lunge * alive * 15;
    if (deer && s.gallop) neck -= 22 * run, head += 14 * run;  // Huye con el cuello estirado
    // Encajar un golpe: la cabeza sale despedida hacia atrás y al lado contrario, el lomo se arquea y las patas de delante frenan.
    const double hurt = s.hurt * alive, front = 1 - std::min(1.0, std::abs(s.hurtSide));
    neck += hurt * (boar ? 16 : 26) * (0.4 + 0.6 * front);
    head += hurt * (boar ? 10 : 16) * front;
    jaw -= hurt * 20;
    forward -= hurt * (boar ? 5 : 9) * (0.5 + 0.5 * front);
    body.pitch += hurt * (boar ? 3.5 : 6) * front;
    body.yaw -= hurt * s.hurtSide * (boar ? 6 : 11);
    for (int i = 0; i < 2; ++i) bone(static_cast<B>(static_cast<int>(B::Upper0) + i)).pitch += hurt * (boar ? 9 : 15) * front;
    const double dazed = s.dazed * alive;
    neck -= dazed * (boar ? 16 : 26);
    head -= dazed * 8;
    jaw -= dazed * 8;
    body.pitch -= dazed * 3;
    neck -= s.fall * (deer ? 30 : 10);
    bone(B::Neck).pitch = neck;
    bone(B::Neck).x = forward;
    bone(B::Neck).z = deer ? -15 * graze : 0;  // Al pastar, la base del cuello baja entre los hombros
    bone(B::Neck).yaw = std::sin(s.time * 1.3 + s.seed) * 7 * alive * (1 - std::min(1.0, run)) * (1 - s.telegraph) - hurt * s.hurtSide * 30 + dazed * std::sin(s.time * 3.2 + s.seed) * 14;
    bone(B::Head).pitch = head;
    bone(B::Jaw).pitch = jaw - 14 * s.fall;
    bone(B::Tail).yaw = std::sin(s.time * (2 + 5 * run) + s.seed) * (8 + 8 * run) * alive;
    bone(B::Tail).pitch = -30 * run * (boar ? 0.4 : 1.0) - (kind == CreatureKind::Wolf ? 22 * s.telegraph * alive : 0);
    return pose;
}

double creatureStepPhase(CreatureKind kind, const CreatureState& s, int leg) {
    // La pata llega delante del todo en π/2 y aún está en alto: toca el suelo un poco después, al empezar a ir hacia atrás.
    // Medido en el juego (lobo, jabalí y ciervo). Los anillos de la larva, al bajar de cada ola.
    constexpr double kReachToGround = 0.9;
    return kind == CreatureKind::Larva ? larvaWave(s, leg) : legPhase(s, leg) - kPi / 2 - kReachToGround;
}

RigPoint creatureToWorld(CreatureKind kind, const CreaturePose& pose, CreatureBone bone, const RigPoint& rest) {
    const auto& joints = creatureJoints(kind);
    const RigPoint own = joints[static_cast<std::size_t>(bone)].at;
    RigPoint v{rest.x - own.x, rest.y - own.y, rest.z - own.z};
    for (B at = bone;; at = joints[static_cast<std::size_t>(at)].parent) {
        const CreatureJoint& j = joints[static_cast<std::size_t>(at)];
        const RigPoint base = at == B::Body ? RigPoint{} : joints[static_cast<std::size_t>(j.parent)].at;
        v = toParent(pose[static_cast<std::size_t>(at)], {j.at.x - base.x, j.at.y - base.y, j.at.z - base.z}, v);
        if (at == B::Body) return v;
    }
}

} // namespace forge
