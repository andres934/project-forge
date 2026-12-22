// Dibuja el guantelete «Articulado» sin el motor, para revisar el modelo: abierto y en puño, desde varios lados.
// Uso: forge_gauntlet <salida.ppm> [bronce|acero]
// La mano es un esqueleto inventado con medidas parecidas a las del maniquí; el juego usa el suyo.
#include "forge/GauntletModel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace forge;
using P = ModelPoint;

namespace {
P operator+(const P& a, const P& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
P operator-(const P& a, const P& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
P operator*(const P& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(const P& a, const P& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
P cross(const P& a, const P& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
P unit(const P& a) { return a * (1.0 / std::max(1e-9, std::sqrt(dot(a, a)))); }
P rotate(const P& p, const P& axis, double a) { return p * std::cos(a) + cross(axis, p) * std::sin(a) + axis * (dot(axis, p) * (1 - std::cos(a))); }

HandJoints sampleHand() {
    HandJoints j;
    j.elbow = {-27, 0, 0};
    const double y[4] = {3.1, 1.0, -1.1, -3.0}, x[4] = {8.6, 8.9, 8.4, 7.6}, l[4] = {4.0, 4.5, 4.1, 3.2};
    for (std::size_t i = 0; i < 4; ++i) {
        P at{x[i], y[i], i == 3 ? -0.3 : 0.0};
        double bend = 0.15;
        for (std::size_t k = 0; k < 3; ++k) {
            j.fingers[i][k] = at;
            at = at + P{std::cos(bend), 0, -std::sin(bend)} * (l[i] * (k == 0 ? 1.0 : 0.68));
            bend += 0.18;
        }
    }
    j.thumb = {P{2.2, 2.4, -0.8}, P{5.4, 4.8, -1.6}, P{8.0, 5.8, -2.2}};
    return j;
}

struct Pose {
    P pivot;
    P axis;
    double angle;
};
// Giros de los huesos de un dedo (o del pulgar) para cerrar el puño.
P posed(P p, int bone, const HandJoints& j, double fist) {
    if (bone < 2) return p;
    const int chain = bone >= kGauntletThumb ? 4 : (bone - 2) / 3, joint = (bone - 2) % 3;
    const double curl[3] = {85, 100, 70}, thumb[3] = {25, 35, 45};
    for (int k = joint; k >= 0; --k) {
        const P pivot = chain == 4 ? j.thumb[static_cast<std::size_t>(k)] : j.fingers[static_cast<std::size_t>(chain)][static_cast<std::size_t>(k)];
        const P axis = chain == 4 ? unit(cross(j.thumb[1] - j.thumb[0], P{0, -0.6, -1})) : P{0, 1, 0};
        p = pivot + rotate(p - pivot, axis, (chain == 4 ? thumb[k] : curl[k]) * fist * 3.14159265 / 180);
    }
    return p;
}

struct Image {
    int w, h;
    std::vector<unsigned char> rgb;
    std::vector<double> depth;
    Image(int w_, int h_) : w(w_), h(h_), rgb(static_cast<std::size_t>(w_ * h_ * 3), 0), depth(static_cast<std::size_t>(w_ * h_), -1e9) {
        for (std::size_t i = 0; i < rgb.size(); i += 3) { rgb[i] = 38; rgb[i + 1] = 58; rgb[i + 2] = 63; }
    }
};
struct View {
    double cx, cy, scale, yaw, pitch;
    P turn(const P& p) const {
        const P a = rotate(p, {0, 0, 1}, yaw);
        return rotate(a, {1, 0, 0}, pitch);
    }
};
void triangle(Image& img, const View& v, const P (&p)[3], const P (&n)[3], const double (&wear)[3], const P& base, bool metal) {
    P s[3], m[3];
    for (int i = 0; i < 3; ++i) { s[i] = v.turn(p[i]); m[i] = v.turn(n[i]); }
    // Las caras de atrás no se dibujan: si algún triángulo está al revés, aquí se ve el agujero.
    if (cross(s[1] - s[0], s[2] - s[0]).z <= 0) return;
    double x[3], y[3];
    for (int i = 0; i < 3; ++i) { x[i] = v.cx + s[i].x * v.scale; y[i] = v.cy - s[i].y * v.scale; }
    const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::abs(area) < 1e-9) return;
    const int x0 = std::max(0, static_cast<int>(std::min({x[0], x[1], x[2]}))), x1 = std::min(img.w - 1, static_cast<int>(std::max({x[0], x[1], x[2]})) + 1);
    const int y0 = std::max(0, static_cast<int>(std::min({y[0], y[1], y[2]}))), y1 = std::min(img.h - 1, static_cast<int>(std::max({y[0], y[1], y[2]})) + 1);
    const P light = unit(P{-0.45, 0.6, 0.75}), half = unit(light + P{0, 0, 1});
    for (int py = y0; py <= y1; ++py) {
        for (int px = x0; px <= x1; ++px) {
            const double b = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / area;
            const double c = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / area;
            const double a = 1 - b - c;
            if (a < 0 || b < 0 || c < 0) continue;
            const double z = s[0].z * a + s[1].z * b + s[2].z * c;
            const std::size_t k = static_cast<std::size_t>(py * img.w + px);
            if (z <= img.depth[k]) continue;
            img.depth[k] = z;
            const P normal = unit(m[0] * a + m[1] * b + m[2] * c);
            const double w = wear[0] * a + wear[1] * b + wear[2] * c;
            const double diffuse = 0.25 + 0.75 * std::max(0.0, dot(normal, light));
            const double shine = metal ? std::pow(std::max(0.0, dot(normal, half)), 28) * 0.8 : 0.0;
            const double tone = metal ? 0.35 + 0.95 * w : 1.0;
            const double c3[3] = {base.x, base.y, base.z};
            for (std::size_t q = 0; q < 3; ++q) {
                const double value = c3[q] * diffuse * tone + shine * (0.4 + 0.6 * c3[q]);
                img.rgb[k * 3 + q] = static_cast<unsigned char>(255 * std::pow(std::clamp(value, 0.0, 1.0), 1 / 2.2));
            }
        }
    }
}
// Carne: cápsulas entre articulaciones, para ver si el metal la tapa sin atravesarla.
void limb(Image& img, const View& v, const P& a, const P& b, double ra, double rb, double flat) {
    const P skin{0.32, 0.33, 0.35}, x = unit(b - a);
    const P y = unit(cross(P{0, 0, 1}, x)), z = cross(x, y);
    const double len = std::sqrt(dot(b - a, b - a));
    const auto at = [&](int i, int j, P& n) {
        const double s = i / 12.0, t = j * 2 * 3.14159265 / 16;
        const double end = s < 0.15 ? std::sqrt(1 - std::pow(1 - s / 0.15, 2)) : s > 0.85 ? std::sqrt(1 - std::pow((s - 0.85) / 0.15, 2)) : 1;
        const double r = (ra + (rb - ra) * s) * end;
        n = unit(y * std::cos(t) + z * std::sin(t));
        return a + x * (len * (s * 1.16 - 0.08)) + y * (r * std::cos(t)) + z * (r * flat * std::sin(t));
    };
    for (int i = 0; i < 12; ++i) {
        for (int j = 0; j < 16; ++j) {
            P n[4];
            const P q[4] = {at(i, j, n[0]), at(i + 1, j, n[1]), at(i + 1, j + 1, n[2]), at(i, j + 1, n[3])};
            const double w[3] = {1, 1, 1};
            triangle(img, v, {q[0], q[1], q[2]}, {n[0], n[1], n[2]}, w, skin, false);
            triangle(img, v, {q[0], q[2], q[3]}, {n[0], n[2], n[3]}, w, skin, false);
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("Uso: forge_gauntlet <salida.ppm> [bronce|acero]\n");
        return 1;
    }
    const bool steel = argc > 2 && std::strcmp(argv[2], "acero") == 0;
    const P metal = steel ? P{0.40, 0.44, 0.48} : P{0.55, 0.27, 0.08}, trim = steel ? P{0.26, 0.29, 0.33} : P{0.70, 0.40, 0.13};
    const HandJoints j = sampleHand();
    const std::vector<GauntletPiece> pieces = buildArticulatedGauntlet(j);
    std::size_t triangles = 0;
    for (const GauntletPiece& p : pieces) triangles += p.triangles.size() / 3;
    std::printf("%zu piezas, %zu triangulos por mano\n", pieces.size(), triangles);

    Image img(1800, 1240);
    const double up = 1.5707963;
    // Columnas: dorso, lado del pulgar, de frente a tres cuartos y palma. Filas: mano relajada y puño.
    const View views[4] = {{0, 0, 17, up, 0}, {0, 0, 17, up, 0}, {0, 0, 17, up, 0}, {0, 0, 17, up, 0}};
    for (int row = 0; row < 2; ++row) {
        for (int col = 0; col < 4; ++col) {
            View v = views[col];
            v.cx = 225 + 450 * col;
            v.cy = 340 + 600 * row;
            const double roll[4] = {0, 1.5707963, 0.75, 3.1415926};
            const auto place = [&](const P& p) { return rotate(rotate(p, {1, 0, 0}, -roll[col]), {0, 1, 0}, col == 2 ? 0.5 : 0); };
            const double fist = row;
            limb(img, v, place({-16, 0, 0}), place(j.wrist), 4.6, 2.9, 0.85);
            limb(img, v, place({-0.5, 0, 0}), place({8.6, 0, 0}), 3.4, 4.0, 0.36);
            for (int f = 0; f < 5; ++f) {
                for (int k = 0; k < 3; ++k) {
                    const auto& c = f == 4 ? j.thumb : j.fingers[static_cast<std::size_t>(f)];
                    const P a = c[static_cast<std::size_t>(k)];
                    const P b = k < 2 ? c[static_cast<std::size_t>(k + 1)] : a + (c[2] - c[1]) * 0.9;
                    const int bone = 2 + f * 3 + k;
                    limb(img, v, place(posed(a, bone, j, fist)), place(posed(b, bone, j, fist)), 0.95, 0.85, 1);
                }
            }
            for (const GauntletPiece& piece : pieces) {
                for (std::size_t t = 0; t < piece.triangles.size(); t += 3) {
                    P p[3], n[3];
                    double w[3];
                    for (std::size_t i = 0; i < 3; ++i) {
                        const std::size_t id = static_cast<std::size_t>(piece.triangles[t + i]);
                        const P a = posed(piece.vertices[id], piece.bone, j, fist), b = posed(piece.vertices[id] + piece.normals[id], piece.bone, j, fist);
                        p[i] = place(a);
                        n[i] = place(b) - place(a);
                        w[i] = piece.wear[id];
                    }
                    triangle(img, v, p, n, w, piece.paint == GauntletPaint::Trim ? trim : metal, true);
                }
            }
        }
    }
    std::FILE* f = std::fopen(argv[1], "wb");
    if (!f) return 1;
    std::fprintf(f, "P6\n%d %d\n255\n", img.w, img.h);
    std::fwrite(img.rgb.data(), 1, img.rgb.size(), f);
    std::fclose(f);
    return 0;
}
