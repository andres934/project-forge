#include "Test.h"

#include "forge/Door.h"

using namespace forge;

TEST_CASE("Puerta: empieza cerrada y se abre del todo en el tiempo configurado") {
    Door d({0.8, 0.0, false});
    CHECK(d.state() == DoorState::Closed);
    CHECK(!d.passable());
    d.interact();
    CHECK(d.state() == DoorState::Opening);
    d.update(0.4);
    CHECK(d.openFraction() > 0.49 && d.openFraction() < 0.51);
    d.update(0.5);
    CHECK(d.state() == DoorState::Open);
    CHECK(d.openFraction() == 1.0);
    CHECK(d.passable());
}

TEST_CASE("Puerta: pulsar otra vez la cierra") {
    Door d({0.5, 0.0, false});
    d.interact();
    d.update(1.0);
    d.interact();
    CHECK(d.state() == DoorState::Closing);
    d.update(1.0);
    CHECK(d.state() == DoorState::Closed);
    CHECK(d.openFraction() == 0.0);
}

TEST_CASE("Puerta: a mitad de recorrido se da la vuelta desde donde está") {
    Door d({1.0, 0.0, false});
    d.interact();
    d.update(0.3);
    d.interact();
    CHECK(d.state() == DoorState::Closing);
    CHECK(d.openFraction() > 0.29 && d.openFraction() < 0.31);
    d.update(0.2);
    CHECK(d.openFraction() > 0.09 && d.openFraction() < 0.11);
    d.interact();
    CHECK(d.state() == DoorState::Opening);
}

TEST_CASE("Puerta: con cierre automático se cierra sola tras el tiempo abierta") {
    Door d({0.5, 3.0, false});
    d.open();
    d.update(0.5);
    CHECK(d.state() == DoorState::Open);
    d.update(2.9);
    CHECK(d.state() == DoorState::Open);
    d.update(0.2);
    CHECK(d.state() == DoorState::Closing);
}

TEST_CASE("Puerta: sin cierre automático se queda abierta") {
    Door d({0.5, 0.0, false});
    d.open();
    d.update(100.0);
    d.update(100.0);
    CHECK(d.state() == DoorState::Open);
}

TEST_CASE("Puerta: puede empezar abierta") {
    Door d({0.5, 0.0, true});
    CHECK(d.state() == DoorState::Open);
    CHECK(d.passable());
    d.close();
    d.update(0.5);
    CHECK(d.state() == DoorState::Closed);
}
