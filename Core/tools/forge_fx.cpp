// Vuelca los rectángulos de los efectos de combate para dibujarlos fuera del motor (Tools/Editor/preview_fx.py).
//   forge_fx                         ids de los efectos
//   forge_fx <segundos> [id ...]     una línea por rectángulo: efecto, luz (rgb y fuerza), casilla, mezcla, color, opacidad,
//                                    deshecho y 9 números (centro y medios lados)
// Escena: el personaje en el origen mira a +X, el enemigo está a 115 cm y la cámara detrás, como en el juego.
#include "forge/Feel.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace forge;

int main(int argc, char** argv) {
    if (argc < 2) {
        for (const FxRecipe& r : fxCatalog()) std::cout << r.id << '\n';
        return 0;
    }
    const double at = std::atof(argv[1]);
    std::vector<std::string> ids(argv + 2, argv + argc);
    if (ids.empty()) {
        for (const FxRecipe& r : fxCatalog()) ids.push_back(r.id);
    }
    for (const std::string& id : ids) {
        const FxRecipe* recipe = findFx(id);
        if (!recipe) {
            std::cerr << "No existe el efecto " << id << '\n';
            return 1;
        }
        FxSpawn where;
        where.floor = 0;
        where.at = {85, 0, 125};  // Contacto del puño
        for (const char* floor : {"pisoton", "suelo_roto", "suelo_enemigo", "aterrizaje", "paso", "embestida_enemigo", "muerte", "postura", "rayo_salida", "ras_"}) {
            if (id.rfind(floor, 0) == 0) where.at = {0, 0, 4}, where.axis = {0, 0, 1};
        }
        for (const char* body : {"torsion", "hacha", "mil_direcciones", "esquiva", "embestida", "carga", "rayo_carga"}) {
            if (id == body || (id.rfind(body, 0) == 0 && id != "embestida_enemigo")) where.at = {0, 0, 100};
        }
        if (id.rfind("recibido", 0) == 0) where.at = {15, 0, 125}, where.axis = {-1, 0, 0};
        FxSystem fx(20261222);
        fx.spawn(*recipe, where);
        strikeLightning(fx, where.at, where.axis, id == "rayo_final" ? 330 : id == "rayo_costado" ? 110 : id == "rayo_toque" ? 45 : 0);
        for (double t = 0; t < at - 1e-9; t += 1.0 / 240) fx.tick(1.0 / 240);
        std::vector<FxQuad> quads;
        fx.layout({-330, 60, 235}, quads);
        const FxLight& l = recipe->light;
        const double glow = l.life > at ? l.strength * (1 - at / l.life) : 0;
        for (const FxQuad& q : quads) {
            std::cout << id << ' ' << l.color.r << ' ' << l.color.g << ' ' << l.color.b << ' ' << glow << ' ' << q.cell << ' '
                      << (q.blend == FxBlend::Add ? 0 : 1) << ' ' << q.color.r << ' ' << q.color.g << ' ' << q.color.b << ' ' << q.opacity
                      << ' ' << q.erosion;
            for (const FxVec& v : {q.center, q.right, q.up}) std::cout << ' ' << v.x << ' ' << v.y << ' ' << v.z;
            std::cout << '\n';
        }
    }
    return 0;
}
