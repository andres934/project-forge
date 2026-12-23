#include "Test.h"

#include "forge/Feel.h"
#include "forge/Village.h"

#include <cmath>

using namespace forge;

TEST_CASE("Pueblo: la gallina anda, picotea y no se sale de su sitio") {
    HenConfig config;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hen hen(seed, config);
        bool pecked = false, walked = false;
        double lastX = hen.x(), lastY = hen.y();
        for (int i = 0; i < 60 * 120; ++i) {
            hen.update(1.0 / 60);
            CHECK(std::hypot(hen.x(), hen.y()) <= config.roam + 1e-9);
            CHECK(std::hypot(hen.x() - lastX, hen.y() - lastY) <= config.speed / 60 + 1e-9);  // Sin saltos
            CHECK(hen.neck() >= 0 && hen.neck() <= 1 && std::abs(hen.stride()) <= 1);
            CHECK(!(hen.neck() > 0 && hen.walking()));
            pecked = pecked || hen.neck() > 0.9;
            walked = walked || hen.walking();
            lastX = hen.x();
            lastY = hen.y();
        }
        CHECK(pecked && walked);
    }
    Hen a(9, config), b(9, config);
    for (int i = 0; i < 500; ++i) {
        a.update(0.03);
        b.update(0.03);
    }
    CHECK(a.x() == b.x() && a.yaw() == b.yaw());
}

TEST_CASE("Pueblo: los sonidos de ambiente respetan su espera y no van a compás") {
    AmbientClock clock(3, 5, 12);
    double since = 0, first = -1;
    bool varies = false;
    int count = 0;
    for (int i = 0; i < 20 * 300; ++i) {
        since += 0.05;
        if (!clock.update(0.05)) continue;
        if (count++ > 0) {
            CHECK(since >= 4.9 && since <= 12.1);
            varies = varies || (first > 0 && std::abs(since - first) > 0.5);
            first = since;
        }
        since = 0;
    }
    CHECK(count > 20 && varies);
}

TEST_CASE("Pueblo: solo trabajan el herrero y el carpintero, y su sonido existe") {
    int workers = 0;
    for (const VillagerDef& v : villagers()) {
        const WorkDef* work = villagerWork(v.role);
        if (!work) continue;
        ++workers;
        CHECK(findSound(work->sound) != nullptr);
        CHECK(!work->contacts.empty() && work->seriesMin >= 1 && work->seriesMax >= work->seriesMin);
    }
    CHECK(workers == 2 && villagerWork(VillagerRole::Smith) && villagerWork(VillagerRole::Carpenter));
}

TEST_CASE("Pueblo: el herrero va, golpea a series, descansa y vuelve si llega alguien") {
    const WorkDef& def = *villagerWork(VillagerRole::Smith);
    WorkRoutine routine(def, 5, 3.0, 1.1);
    for (int i = 0; i < 29; ++i) routine.update(0.1, false, true);
    CHECK(routine.state() == WorkState::Attending);
    routine.update(0.2, false, true);
    CHECK(routine.state() == WorkState::Going);
    routine.update(0.1, false, false);
    CHECK(routine.state() == WorkState::Going);
    routine.update(0.1, false, true);
    CHECK(routine.state() == WorkState::Working);
    int blows = 0;
    while (routine.state() == WorkState::Working) blows += routine.update(1.0 / 60, false, true);
    CHECK(blows >= def.seriesMin && blows <= def.seriesMax);  // Un golpe por pasada, ni uno más
    CHECK(routine.state() == WorkState::Resting);
    double rest = 0;
    while (routine.state() == WorkState::Resting) {
        routine.update(0.05, false, true);
        rest += 0.05;
    }
    CHECK(rest >= def.restMin && rest <= def.restMax + 0.1);
    routine.update(0.02, true, true);  // Estaba en su puesto: aún le queda volver andando
    CHECK(routine.state() == WorkState::Returning);
    CHECK(routine.update(1.0, true, true) == 0);
    CHECK(routine.state() == WorkState::Attending);
    for (int i = 0; i < 100; ++i) routine.update(0.1, true, true);
    CHECK(routine.state() == WorkState::Attending);  // Con alguien delante no se va
}

TEST_CASE("Pueblo: la sierra suena una vez por ida") {
    const WorkDef& def = *villagerWork(VillagerRole::Carpenter);
    WorkRoutine routine(def, 8, 0, 3.0);
    routine.update(0.1, false, true);
    routine.update(0.1, false, true);
    int strokes = 0;
    double worked = 0;
    while (routine.state() == WorkState::Working) {
        strokes += routine.update(1.0 / 60, false, true);
        worked += 1.0 / 60;
    }
    CHECK(strokes == 4 * static_cast<int>(std::round(worked / 3.0)));
}
