#include "Test.h"

#include "forge/Dodge.h"

#include <algorithm>
#include <cmath>

using namespace forge;

namespace {
double far(Flat a, Flat b) { return std::hypot(a.x - b.x, a.y - b.y); }
double closest(const DodgePath& p, Flat target) {
    double best = 1e9;
    for (int i = 0; i <= 200; ++i) best = std::min(best, far(p.at(i / 200.0), target));
    return best;
}
double turn(double a) { return std::abs(std::remainder(a, 6.283185307179586)); }
double toward(Flat from, Flat to) { return std::atan2(to.y - from.y, to.x - from.x); }
} // namespace

TEST_CASE("Esquive sin fijar: recta de la distancia entera, mirando a donde miraba") {
    const DodgePath p = DodgePath::straight({0, 1}, 500, 0);
    CHECK(p.side() == SlideSide::Right);
    CHECK(std::abs(p.at(1).y - 500) < 1e-9 && std::abs(p.at(1).x) < 1e-9 && p.facing(0.5) == 0);
    CHECK(DodgePath::straight({0, -1}, 500, 0).side() == SlideSide::Left);
    CHECK(DodgePath::straight({1, 0}, 500, 0).side() == SlideSide::Forward);
    CHECK(DodgePath::straight({0, 1}, 500, 1.5707963).side() == SlideSide::Forward);
    CHECK(DodgePath::straight({0, 0}, 500, 0).side() == SlideSide::Back);  // Sin dirección, hacia atrás
}

TEST_CASE("Esquive con enemigo fijado, de lado: lo rodea mirándolo y acaba a distancia de golpe") {
    const DodgeConfig cfg;
    for (double d : {110.0, 130.0, 200.0, 230.0}) {
        for (double side : {-1.0, 1.0}) {
            const Flat enemy{d, 0};
            const DodgePath p = DodgePath::locked({0, side}, 500, enemy, 75, 1, cfg);
            CHECK(p.side() == (side < 0 ? SlideSide::Left : SlideSide::Right));
            CHECK(p.at(0.1).y * side > 0);  // Sale hacia el lado pedido
            CHECK(std::abs(far(p.at(1), enemy) - cfg.nearEnd) < 1e-6);
            CHECK(closest(p, enemy) > d - 1e-6);
            for (double u : {0.0, 0.5, 1.0}) CHECK(turn(p.facing(u) - toward(p.at(u), enemy)) < 1e-6);
        }
    }
    // De lejos apenas se curva y conserva la distancia al enemigo.
    const Flat away{1200, 0};
    const DodgePath p = DodgePath::locked({0, 1}, 500, away, 75, 1, cfg);
    CHECK(std::abs(far(p.at(1), away) - 1200) < 1e-6 && p.at(1).y > 450);
}

TEST_CASE("Esquive con enemigo fijado, hacia él: lo cruza sin tocarlo y acaba detrás, vuelto hacia él") {
    const DodgeConfig cfg;
    for (double d : {115.0, 130.0, 200.0, 300.0}) {
        for (double hint : {-1.0, 1.0}) {
            const Flat enemy{d, 0};
            const DodgePath p = DodgePath::locked({1, 0}, 500, enemy, 75, hint, cfg);
            CHECK(p.side() == SlideSide::Forward);
            CHECK(p.at(1).y * hint > 0);
            CHECK(closest(p, enemy) > 75 + cfg.passGap - 0.5);
            CHECK(far(p.at(1), enemy) <= cfg.nearEnd + 1e-6);
            CHECK(turn(p.facing(1) - toward(p.at(1), enemy)) < 1e-6);
            // Ni un salto en el giro
            for (int i = 1; i <= 100; ++i) CHECK(turn(p.facing(i / 100.0) - p.facing((i - 1) / 100.0)) < 0.15);
        }
    }
    // Lejos: se acerca en línea recta. En diagonal, por el lado pedido.
    CHECK(std::abs(DodgePath::locked({1, 0}, 500, {900, 0}, 75, 1, cfg).at(1).x - 500) < 1e-6);
    CHECK(DodgePath::locked({1, -0.3}, 500, {130, 0}, 75, 1, cfg).at(1).y < 0);
    // Pegado o contra un cuerpo enorme tampoco falla.
    const DodgePath huge = DodgePath::locked({1, 0}, 500, {150, 0}, 220, 1, cfg);
    CHECK(std::isfinite(huge.at(1).x) && huge.length() > 50);
}

TEST_CASE("Esquive con enemigo fijado, hacia atrás: se aleja la distancia entera sin perderlo de vista") {
    const Flat enemy{0, 130};  // El enemigo no está en el eje: todo es relativo a él
    const DodgePath p = DodgePath::locked({0, -1}, 420, enemy, 75, 1);
    CHECK(p.side() == SlideSide::Back);
    CHECK(std::abs(p.at(1).y + 420) < 1e-6);
    CHECK(turn(p.facing(1) - toward(p.at(1), enemy)) < 1e-6);
    CHECK(p.at(0.5).y < -210);  // Sale deprisa y llega frenando
}
