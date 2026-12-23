// Dibuja modelos hechos por código sin el motor: lo comparten forge_outfit y forge_creature.
#pragma once

#include "forge/ModelMesh.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace view {
using P = forge::ModelPoint;
inline P operator+(const P& a, const P& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline P operator-(const P& a, const P& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P operator*(const P& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(const P& a, const P& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline P cross(const P& a, const P& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline P unit(const P& a) { return a * (1.0 / std::max(1e-9, std::sqrt(dot(a, a)))); }
inline P linear(unsigned rgb) {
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
    int y0 = 0, y1 = 1 << 20;
    P turn(const P& q) const {  // x a la derecha de la imagen, y arriba, z hacia la cámara
        const P d = q - target;
        const double c = std::cos(yaw), s = std::sin(yaw);
        const double side = d.x * c - d.y * s, near = d.x * s + d.y * c;
        const double cp = std::cos(pitch), sp = std::sin(pitch);
        // El espejo de los ejes de Unreal (mano izquierda) queda deshecho aquí: la derecha del personaje sale a la izquierda.
        return {side, d.z * cp - near * sp, near * cp + d.z * sp};
    }
};
inline void draw(Image& img, const View& v, const Triangle& t) {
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
    const int ay = std::max(v.y0, static_cast<int>(std::min({y[0], y[1], y[2]}))), by = std::min(std::min(img.h, v.y1) - 1, static_cast<int>(std::max({y[0], y[1], y[2]})) + 1);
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
inline bool save(const Image& img, const char* path) {
    std::FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", img.w, img.h);
    std::fwrite(img.rgb.data(), 1, img.rgb.size(), f);
    std::fclose(f);
    return true;
}
} // namespace view
