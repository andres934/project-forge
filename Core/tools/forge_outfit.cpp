// Dibuja la ropa de los saqueadores sin el motor: de frente, a tres cuartos, de lado y de espaldas, y la cara de cerca.
// Uso: forge_outfit <saqueador|lanzador|duelista|rompemuros|caudillo> <salida.ppm> [maniqui.obj]
// El .obj es el maniquí de Epic en pose de referencia y ejes de Unreal (nunca va al repositorio); sin él, solo la ropa.
#include "forge/EnemyOutfit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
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
P linear(unsigned rgb) {
    const auto c = [rgb](int s) { return std::pow(((rgb >> s) & 255) / 255.0, 2.2); };
    return {c(16), c(8), c(0)};
}

struct Triangle {
    P p[3], n[3];
    double wear[3];
    P color;
    double glow;
};
struct Image {
    int w, h;
    std::vector<unsigned char> rgb;
    std::vector<double> depth;
    Image(int w_, int h_) : w(w_), h(h_), rgb(static_cast<std::size_t>(w_ * h_ * 3), 0), depth(static_cast<std::size_t>(w_ * h_), -1e9) {
        for (std::size_t i = 0; i < rgb.size(); i += 3) { rgb[i] = 38; rgb[i + 1] = 58; rgb[i + 2] = 63; }
    }
};
// Cámara a la altura de target, girada yaw alrededor de la vertical (0 = de frente, ve hacia -y).
struct View {
    int x0, x1;
    double cx, cy, scale, yaw, pitch;
    P target;
    P turn(const P& q) const {  // x a la derecha de la imagen, y arriba, z hacia la cámara
        const P d = q - target;
        const double c = std::cos(yaw), s = std::sin(yaw);
        const double side = d.x * c - d.y * s, near = d.x * s + d.y * c;
        const double cp = std::cos(pitch), sp = std::sin(pitch);
        // El espejo de los ejes de Unreal (mano izquierda) queda deshecho aquí: la derecha del personaje sale a la izquierda.
        return {side, d.z * cp - near * sp, near * cp + d.z * sp};
    }
};
void draw(Image& img, const View& v, const Triangle& t) {
    P s[3], m[3];
    double x[3], y[3];
    for (int i = 0; i < 3; ++i) {
        s[i] = v.turn(t.p[i]);
        m[i] = v.turn(t.n[i] + v.target);
        x[i] = v.cx + s[i].x * v.scale;
        y[i] = v.cy - s[i].y * v.scale;
    }
    const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::abs(area) < 1e-9 || m[0].z + m[1].z + m[2].z < -1.2) return;
    const P light = unit(P{-0.5, 0.65, 0.7});
    const int ax = std::max(v.x0, static_cast<int>(std::min({x[0], x[1], x[2]}))), bx = std::min(v.x1 - 1, static_cast<int>(std::max({x[0], x[1], x[2]})) + 1);
    const int ay = std::max(0, static_cast<int>(std::min({y[0], y[1], y[2]}))), by = std::min(img.h - 1, static_cast<int>(std::max({y[0], y[1], y[2]})) + 1);
    for (int py = ay; py <= by; ++py) {
        for (int px = ax; px <= bx; ++px) {
            const double b = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / area;
            const double c = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / area, a = 1 - b - c;
            if (a < -1e-9 || b < -1e-9 || c < -1e-9) continue;
            const double z = s[0].z * a + s[1].z * b + s[2].z * c;
            const std::size_t k = static_cast<std::size_t>(py * img.w + px);
            if (z <= img.depth[k]) continue;
            img.depth[k] = z;
            const double lit = 0.28 + 0.8 * std::max(0.0, dot(unit(m[0] * a + m[1] * b + m[2] * c), light));
            const double tone = 0.5 + 0.7 * (t.wear[0] * a + t.wear[1] * b + t.wear[2] * c);
            const double rgb[3] = {t.color.x, t.color.y, t.color.z};
            for (std::size_t q = 0; q < 3; ++q) {
                img.rgb[k * 3 + q] = static_cast<unsigned char>(255 * std::pow(std::clamp(rgb[q] * (lit * tone + t.glow), 0.0, 1.0), 1 / 2.2));
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    OutfitKind kind{};
    if (argc < 3 || !parseOutfitKind(argv[1], kind)) {
        std::printf("Uso: forge_outfit <saqueador|lanzador|duelista|rompemuros|caudillo> <salida.ppm> [maniqui.obj]\n");
        return 1;
    }
    std::vector<Triangle> scene;
    if (argc > 3) {
        std::ifstream in(argv[3]);
        std::vector<P> v;
        std::vector<int> f;
        for (std::string line; std::getline(in, line);) {
            std::istringstream row(line);
            std::string kind;
            row >> kind;
            if (kind == "v") { P p; row >> p.x >> p.y >> p.z; v.push_back(p); }
            if (kind == "f") { int a, b, c; row >> a >> b >> c; f.insert(f.end(), {a - 1, b - 1, c - 1}); }
        }
        std::vector<P> n(v.size());
        const auto at = [](int i) { return static_cast<std::size_t>(i); };
        for (std::size_t i = 0; i + 2 < f.size(); i += 3) {
            const P area = cross(v[at(f[i + 2])] - v[at(f[i])], v[at(f[i + 1])] - v[at(f[i])]);
            for (std::size_t k = 0; k < 3; ++k) n[at(f[i + k])] = n[at(f[i + k])] + area;
        }
        for (std::size_t i = 0; i + 2 < f.size(); i += 3) {
            Triangle t{};
            for (std::size_t k = 0; k < 3; ++k) { t.p[k] = v[at(f[i + k])]; t.n[k] = unit(n[at(f[i + k])]); t.wear[k] = 0.6; }
            const bool arm = std::abs(t.p[0].x) > 17 && t.p[0].z > 85;
            t.color = linear(arm ? outfitBody(kind).arms : outfitBody(kind).legs);
            scene.push_back(t);
        }
    }
    std::size_t triangles = 0;
    // Arma en la mano derecha: del meñique al índice, con los dedos hacia delante.
    const P index{-50.5, 23.7, 99.7}, pinky{-48.4, 19.6, 94.0}, wrist{-47.8, 15.7, 104.5};
    const P wx = unit(index - pinky), reach = (index + pinky) * 0.5 - wrist, wy = unit(reach - wx * dot(reach, wx)), wz = cross(wx, wy);
    const P grip = wrist + reach * 0.6 - wx * (std::sqrt(dot(index - pinky, index - pinky)) * 0.9 + 4);
    for (const OutfitPiece& piece : buildOutfit(kind)) {
        const OutfitLook look = outfitLook(kind, piece.paint);
        triangles += piece.triangles.size() / 3;
        for (std::size_t i = 0; i < piece.triangles.size(); i += 3) {
            Triangle t{};
            for (std::size_t k = 0; k < 3; ++k) {
                const std::size_t id = static_cast<std::size_t>(piece.triangles[i + k]);
                t.p[k] = piece.vertices[id];
                t.n[k] = piece.normals[id];
                t.wear[k] = piece.wear[id];
                if (piece.bone == OutfitBone::Weapon) {
                    t.p[k] = grip + wx * piece.vertices[id].x + wy * piece.vertices[id].y + wz * piece.vertices[id].z;
                    t.n[k] = wx * t.n[k].x + wy * t.n[k].y + wz * t.n[k].z;
                }
            }
            t.color = linear(look.rgb);
            t.glow = look.glow;
            scene.push_back(t);
        }
    }
    std::printf("%zu triangulos\n", triangles);

    Image img(2400, 900);
    const View views[] = {{0, 440, 220, 455, 4.3, 0, 0.05, {0, 0, 92}},       {440, 900, 670, 455, 4.3, 0.65, 0.12, {0, 0, 92}},
                          {900, 1340, 1120, 455, 4.3, 1.57, 0.05, {0, 22, 92}}, {1340, 1780, 1560, 455, 4.3, 3.6, 0.12, {0, 0, 92}},
                          {1780, 2400, 2090, 440, 13.5, 0.3, 0.05, {0, 0, 163}}};
    for (const View& v : views) {
        for (const Triangle& t : scene) draw(img, v, t);
    }
    std::FILE* f = std::fopen(argv[2], "wb");
    if (!f) return 1;
    std::fprintf(f, "P6\n%d %d\n255\n", img.w, img.h);
    std::fwrite(img.rgb.data(), 1, img.rgb.size(), f);
    std::fclose(f);
    return 0;
}
