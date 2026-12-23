// Dibuja la ropa de los saqueadores sin el motor: de frente, a tres cuartos, de lado y de espaldas, y la cara de cerca.
// Uso: forge_outfit <saqueador|lanzador|duelista|rompemuros|caudillo> <salida.ppm> [maniqui.obj]
// El .obj es el maniquí de Epic en pose de referencia y ejes de Unreal (nunca va al repositorio); sin él, solo la ropa.
#include "ModelView.h"
#include "forge/EnemyOutfit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace forge;
using namespace view;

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
    return save(img, argv[2]) ? 0 : 1;
}
