// Dibuja la armadura del jugador sin el motor: de frente, a tres cuartos, de lado y de espaldas, y el busto de cerca.
// Uso: forge_armour <bronce|acero|cuero|placas> <salida.ppm> [maniqui.obj] [cabeza|hombros|torso|brazos|piernas]
// Sin pieza, el conjunto entero. El .obj es el maniquí de Epic (nunca va al repositorio); «-» para no usarlo.
#include "ModelView.h"
#include "forge/ArmourModel.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace forge;
using namespace view;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("Uso: forge_armour <bronce|acero|cuero|placas> <salida.ppm> [maniqui.obj] [cabeza|hombros|torso|brazos|piernas]\n");
        return 1;
    }
    const int tier = std::strcmp(argv[1], "acero") == 0 ? 2 : 1;
    const ArmourStyle style = std::strcmp(argv[1], "cuero") == 0 ? ArmourStyle::Light : std::strcmp(argv[1], "placas") == 0 ? ArmourStyle::Heavy : ArmourStyle::Medium;
    std::vector<Triangle> scene;
    if (argc > 3) {
        std::ifstream in(argv[3]);
        std::vector<P> v;
        std::vector<int> f;
        for (std::string line; std::getline(in, line);) {
            std::istringstream row(line);
            std::string tag;
            row >> tag;
            if (tag == "v") { P p; row >> p.x >> p.y >> p.z; v.push_back(p); }
            if (tag == "f") { int a, b, c; row >> a >> b >> c; f.insert(f.end(), {a - 1, b - 1, c - 1}); }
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
            t.color = linear(0xc9c5bd);
            scene.push_back(t);
        }
    }
    std::size_t triangles = 0;
    for (std::size_t s = 0; s < kGearSlotCount; ++s) {
        const GearSlot slot = static_cast<GearSlot>(s);
        if (argc > 4 && std::strcmp(argv[4], gearSlotKey(slot)) != 0) continue;
        for (const OutfitPiece& piece : buildArmour(slot, style)) {
            triangles += piece.triangles.size() / 3;
            for (std::size_t i = 0; i < piece.triangles.size(); i += 3) {
                Triangle t{};
                for (std::size_t k = 0; k < 3; ++k) {
                    const std::size_t id = static_cast<std::size_t>(piece.triangles[i + k]);
                    t.p[k] = piece.vertices[id];
                    t.n[k] = piece.normals[id];
                    t.wear[k] = piece.wear[id];
                }
                t.color = linear(armourLook(tier, piece.paint, style).rgb);
                scene.push_back(t);
            }
        }
    }
    std::printf("%zu triangulos\n", triangles);

    Image img(2400, 900);
    const View views[] = {{0, 440, 220, 455, 4.3, 0, 0.05, {0, 0, 92}},       {440, 900, 670, 455, 4.3, 0.65, 0.12, {0, 0, 92}},
                          {900, 1340, 1120, 455, 4.3, 1.57, 0.05, {0, 6, 92}}, {1340, 1780, 1560, 455, 4.3, 3.6, 0.12, {0, 0, 92}},
                          {1780, 2400, 2090, 440, 9.5, 0.45, 0.05, {0, 0, 146}}};
    for (const View& v : views) {
        for (const Triangle& t : scene) draw(img, v, t);
    }
    return save(img, argv[2]) ? 0 : 1;
}
