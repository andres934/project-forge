// Dibuja las criaturas sin el motor: de lado, a tres cuartos, de frente y de espaldas, y tres posturas.
// Uso: forge_creature <lobo|jabali|ciervo|larva> <salida.ppm>
#include "ModelView.h"
#include "forge/CreatureModel.h"

#include <cstdio>
#include <vector>

using namespace forge;
using namespace view;

int main(int argc, char** argv) {
    CreatureKind kind{};
    if (argc < 3 || !parseCreatureKind(argv[1], kind)) {
        std::printf("Uso: forge_creature <lobo|jabali|ciervo|larva> <salida.ppm>\n");
        return 1;
    }
    const std::vector<CreaturePiece> pieces = buildCreature(kind);
    std::size_t triangles = 0;
    for (const CreaturePiece& p : pieces) triangles += p.triangles.size() / 3;
    std::printf("%zu triangulos\n", triangles);

    const auto scene = [&](const CreatureState& state, bool lying) {
        const CreaturePose pose = creaturePose(kind, state);
        std::vector<Triangle> out;
        const auto place = [&](CreatureBone bone, const P& p) {
            RigPoint r = creatureToWorld(kind, pose, bone, {p.x, p.y, p.z});
            if (lying) r = {r.x, r.z - 45, creatureHalfWidth(kind) - r.y};  // Caída sobre su derecha
            return P{-r.y, r.x, r.z};  // De los ejes de la criatura a los de la cámara
        };
        for (const CreaturePiece& piece : pieces) {
            const CreatureLook look = creatureLook(kind, piece.paint);
            for (std::size_t i = 0; i < piece.triangles.size(); i += 3) {
                Triangle t{};
                for (std::size_t k = 0; k < 3; ++k) {
                    const std::size_t id = static_cast<std::size_t>(piece.triangles[i + k]);
                    t.p[k] = place(piece.bone, piece.vertices[id]);
                    t.n[k] = unit(place(piece.bone, piece.vertices[id] + piece.normals[id]) - t.p[k]);
                    t.wear[k] = piece.wear[id];
                }
                t.color = linear(look.rgb);
                t.glow = look.glow;
                out.push_back(t);
            }
        }
        return out;
    };
    CreatureState still, walk, warn, dead;
    walk.gait = 0.9;
    walk.run = 1;
    walk.gallop = kind != CreatureKind::Boar;
    walk.time = 0.4;
    warn.telegraph = 1;
    warn.stalk = 1;
    warn.time = 0.2;
    warn.strike = kind == CreatureKind::Boar ? 'C' : 'N';
    if (kind == CreatureKind::Deer) warn = still, warn.graze = 1;
    dead.fall = 1;
    const double scale = kind == CreatureKind::Larva ? 5.2 : kind == CreatureKind::Deer ? 2.4 : 3.1;
    const double middle = kind == CreatureKind::Larva ? 18 : kind == CreatureKind::Deer ? 98 : 52;
    Image img(2400, 1200);
    const struct { int column, row; double yaw, pitch; const CreatureState* state; double zoom; } shots[] = {
        {0, 0, 1.57, 0.06, &still, 1}, {1, 0, 0.8, 0.2, &still, 1}, {2, 0, 0.12, 0.08, &still, 1}, {3, 0, 3.9, 0.3, &still, 1},
        {0, 1, 1.57, 0.06, &walk, 1},  {1, 1, 1.1, 0.12, &warn, 1}, {2, 1, 1.2, 0.5, &dead, 1},    {3, 1, 0.75, 0.1, &still, 2.4}};
    for (const auto& s : shots) {
        const int x = s.column * 600, y = s.row * 600;
        View v{x, x + 600, x + 300.0, y + 300.0, scale * s.zoom, s.yaw, s.pitch, {0, 0, middle}};
        if (s.state == &dead) v.target.z = 15;
        if (s.zoom > 1) v.target = kind == CreatureKind::Larva ? P{0, 30, 20} : kind == CreatureKind::Deer ? P{0, 66, 158} : P{0, 80, kind == CreatureKind::Boar ? 62.0 : 83.0};
        v.y0 = y;
        v.y1 = y + 600;
        for (const Triangle& t : scene(*s.state, s.state == &dead)) draw(img, v, t);
    }
    return save(img, argv[2]) ? 0 : 1;
}
