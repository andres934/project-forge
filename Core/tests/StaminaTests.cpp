#include "Test.h"

#include "forge/Stamina.h"

using namespace forge;

TEST_CASE("La esquiva gasta estamina y la regeneracion espera una pausa") {
    Stamina s(100, 20);
    CHECK(s.trySpend(30));
    CHECK(s.current() == 70);
    s.tick(0.4);
    CHECK(s.current() == 70);  // Aun dentro de la pausa de 0,5 s
    s.tick(0.2);
    CHECK(s.current() > 70);
}

TEST_CASE("Agotarse obliga a recuperar toda la estamina antes de volver a gastar") {
    Stamina s(100, 50);
    CHECK(s.trySpend(150));  // Gasta lo que queda y se agota
    CHECK(s.exhausted());
    CHECK(!s.trySpend(1));
    for (int i = 0; i < 10; ++i) s.tick(0.1);
    CHECK(s.exhausted());  // A medias todavia agotado
    CHECK(!s.drain(10, 0.1));
    for (int i = 0; i < 40; ++i) s.tick(0.1);
    CHECK(!s.exhausted());
    CHECK(s.current() == 100);
    CHECK(s.takeCompletedCycles() == 1);
    CHECK(s.takeCompletedCycles() == 0);
}

TEST_CASE("Sprint continuo hasta agotarse y XP de lo gastado") {
    Stamina s(100, 25);
    int seconds = 0;
    while (s.drain(10, 1.0)) ++seconds;
    CHECK(seconds == 9);  // El decimo segundo deja la estamina en cero
    CHECK(s.exhausted());
    CHECK(s.takeSpent() == 100);
    CHECK(s.takeSpent() == 0);
}

TEST_CASE("Bloquear ralentiza la regeneracion") {
    Stamina a(100, 20);
    Stamina b(100, 20);
    a.trySpend(50);
    b.trySpend(50);
    a.tick(1.0);
    b.tick(1.0, true);
    CHECK(a.current() > b.current());
}

TEST_CASE("Subir el maximo conserva la proporcion") {
    Stamina s(100, 20);
    s.trySpend(50);
    s.setLimits(200, 30);
    CHECK(s.current() == 100);
}
