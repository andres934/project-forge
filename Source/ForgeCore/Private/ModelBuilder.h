// Cuentas y piezas comunes de los modelos hechos por código (guantelete, ropa de los saqueadores). Interno del núcleo.
#pragma once

#include "forge/ModelMesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>

namespace forge::model {
using P = ModelPoint;
inline constexpr double kPi = 3.14159265358979323846;

inline P add(const P& a, const P& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline P sub(const P& a, const P& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P mul(const P& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(const P& a, const P& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline P cross(const P& a, const P& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double length(const P& a) { return std::sqrt(dot(a, a)); }
inline P unit(const P& a, const P& fallback = {1, 0, 0}) {
    const double n = length(a);
    return n > 1e-6 ? mul(a, 1.0 / n) : fallback;
}
inline double smooth(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

// Ejes de una pieza: x a lo largo del hueso, y hacia el lado del pulgar y z hacia el dorso.
struct Frame {
    P origin, x, y, z;
    P at(double a, double b, double c) const { return add(origin, add(mul(x, a), add(mul(y, b), mul(z, c)))); }
};
inline Frame makeFrame(const P& from, const P& to, const P& dorsal, const P& side) {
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
    explicit Builder(ModelMesh& mesh) : out_(mesh) {}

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
                if (closed && length(dv) < 1e-6) {  // Tubo cerrado en punta: mira hacia fuera a lo largo del eje
                    n = unit(sub(c, centre(std::clamp(static_cast<double>(i == 0 ? 1 : i - 1) / nu, 0.0, 1.0))));
                }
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

    // Piel cerrada alrededor de un eje, solo por fuera: cuerpos de animal. La barriga queda algo más oscura.
    void skin(const Surface& surface, int nu, int nv, const std::function<P(double)>& centre) {
        const int first = static_cast<int>(out_.vertices.size());
        const auto grid = [&](int i, int j) { return surface(static_cast<double>(i) / nu, static_cast<double>((j + nv) % nv) / nv); };
        for (int i = 0; i <= nu; ++i) {
            const P c = centre(static_cast<double>(i) / nu);
            for (int j = 0; j <= nv; ++j) {
                const P p = grid(i, j);
                P n = unit(cross(sub(grid(std::min(i + 1, nu), j), grid(std::max(i - 1, 0), j)), sub(grid(i, j + 1), grid(i, j - 1))), unit(sub(p, c)));
                if (dot(n, sub(p, c)) < 0) n = mul(n, -1);
                if (i == 0 || i == nu) n = unit(sub(p, centre(i == 0 ? 0.5 / nu : 1 - 0.5 / nu)), n);  // Puntas
                push(p, n, 0.45 + 0.15 * n.z);
            }
        }
        for (int i = 0; i < nu; ++i) {
            for (int j = 0; j < nv; ++j) {
                const int a = first + i * (nv + 1) + j, d = a + 1, b = a + nv + 1, c = b + 1;
                face(a, b, c);
                face(a, c, d);
            }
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

    ModelMesh& out_;
};

} // namespace forge::model
