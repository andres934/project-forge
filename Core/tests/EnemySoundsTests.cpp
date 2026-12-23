#include "Test.h"

#include "forge/EnemySounds.h"

#include <cmath>
#include <set>
#include <string>

using namespace forge;

namespace {
constexpr double kPi = 3.14159265358979323846;
const CreatureKind kAnimals[] = {CreatureKind::Wolf, CreatureKind::Boar, CreatureKind::Deer, CreatureKind::Larva};

VoiceInput doing(EnemyMode mode, bool telegraphing = false, char strike = 'N', bool charging = false) { return {mode, telegraphing, strike, charging}; }
} // namespace

TEST_CASE("Voces: cada animal tiene las suyas y todas están en el catálogo") {
    std::set<std::string> all;
    for (const CreatureKind k : kAnimals) {
        for (int e = 0; e < static_cast<int>(VoiceEvent::Count); ++e) {
            const std::string id = voiceSound(k, static_cast<VoiceEvent>(e));
            if (!id.empty()) CHECK(findSound(id) != nullptr);
            all.insert(id);
        }
        CHECK(*voiceSound(k, VoiceEvent::Idle) && *voiceSound(k, VoiceEvent::Alert) && *voiceSound(k, VoiceEvent::Hurt) && *voiceSound(k, VoiceEvent::Death));
        for (const CreatureKind other : kAnimals) CHECK(k == other || std::string(voiceSound(k, VoiceEvent::Death)) != voiceSound(other, VoiceEvent::Death));
        const std::string hit = hitSound(k);
        CHECK(hit.empty() == (k == CreatureKind::Deer));  // El ciervo nunca ataca
        CHECK(hit.empty() || findSound(hit) != nullptr);
    }
    for (int k = 0; k < static_cast<int>(OutfitKind::Count); ++k) CHECK(findSound(hitSound(static_cast<OutfitKind>(k))) != nullptr);
    for (int f = 0; f < static_cast<int>(FootKind::Count); ++f) {
        for (const Surface s : {Surface::Grass, Surface::Dirt, Surface::Stone, Surface::Wood}) {
            const FootSound foot = footSound(static_cast<FootKind>(f), s);
            CHECK(foot.sound.empty() ? foot.ground > 0 : findSound(foot.sound) != nullptr);
        }
    }
    for (const char* id : {"lobo_aullido", "jefe_furia", "zarpazo"}) CHECK(findSound(id) != nullptr);
}

TEST_CASE("Voces: el jabalí avisa con furia, embiste chillando y nada menos urgente lo tapa") {
    CreatureVoice boar(CreatureKind::Boar, 3);
    CHECK(boar.tick(0.016, doing(EnemyMode::Alert)).id == "jabali_bufido");
    CHECK(boar.tick(0.016, doing(EnemyMode::Attack, true, 'C')).id == "jabali_furia");
    CHECK(boar.tick(0.016, doing(EnemyMode::Attack, true, 'C')).id.empty());  // Una vez por aviso
    CHECK(boar.hurt(false).id.empty());
    CHECK(boar.tick(0.016, doing(EnemyMode::Attack, false, 'C', true)).id == "jabali_carga");
    CHECK(boar.hurt(true).id == "jabali_dolor");  // Tambaleado: se le corta la carga
    CHECK(boar.die().id == "jabali_muerte");
    CHECK(boar.hurt(false).id.empty() && boar.tick(1, doing(EnemyMode::Dead)).id.empty());
}

TEST_CASE("Voces: tranquilos hablan de vez en cuando, el lobo aúlla a veces y dos no van a coro") {
    int howls = 0, growls = 0;
    CreatureVoice a(CreatureKind::Wolf, 1), b(CreatureKind::Wolf, 2);
    int together = 0;
    for (int i = 0; i < 60 * 600; ++i) {
        const SoundPlay one = a.tick(1 / 60.0, doing(EnemyMode::Idle)), two = b.tick(1 / 60.0, doing(EnemyMode::Idle));
        howls += one.id == "lobo_aullido";
        growls += one.id == "lobo_grunido";
        together += !one.id.empty() && !two.id.empty();
    }
    CHECK(howls + growls > 600 / 17 && howls + growls < 600 / 5);
    CHECK(howls > 0 && growls > howls);
    CHECK(together < 3);
}

TEST_CASE("Pasos: cada pata suena una vez por zancada, en diagonal al trote y por parejas al galope") {
    for (const CreatureKind k : {CreatureKind::Wolf, CreatureKind::Boar, CreatureKind::Deer}) {
        for (const bool gallop : {false, true}) {
            CreatureState s;
            s.run = 1;
            s.gallop = gallop;
            int count[4] = {}, moments = 0;
            for (int i = 0; i < 400; ++i) {
                CreatureState next = s;
                next.gait = std::fmod(s.gait + 2 * kPi / 40, 2 * kPi);  // 10 zancadas
                const unsigned feet = creatureFootfalls(k, s, next);
                moments += feet != 0;
                for (int leg = 0; leg < 4; ++leg) count[leg] += (feet >> leg) & 1;
                if (!gallop && feet) CHECK(feet == 0b1001u || feet == 0b0110u);
                s = next;
            }
            for (const int c : count) CHECK(c == 10);
            CHECK(moments == (gallop ? 40 : 20));
        }
    }
}

TEST_CASE("Pasos: suenan cuando la pata llega abajo, no parado, ni muerto, ni al cambiar de marcha") {
    CreatureState s;
    s.run = 1;
    for (int i = 0; i < 200; ++i) {
        CreatureState next = s;
        next.gait = std::fmod(s.gait + 0.05, 2 * kPi);
        if (creatureFootfalls(CreatureKind::Wolf, s, next) & 1u) {
            // La delantera izquierda sigue adelantada, pero ya baja: ni en lo más alto del paso ni debajo del cuerpo.
            const double pitch = creaturePose(CreatureKind::Wolf, next)[static_cast<std::size_t>(CreatureBone::Upper0)].pitch;
            CHECK(pitch > 14 && pitch < 19);
        }
        s = next;
    }
    CreatureState before = s, still = s, dead = s, switched = s;
    before.gait = 2.3;
    still.gait = dead.gait = 2.6;
    still.run = 0;
    dead.fall = 0.5;
    CHECK(creatureFootfalls(CreatureKind::Wolf, before, still) == 0 && creatureFootfalls(CreatureKind::Wolf, before, dead) == 0);
    switched.gait = before.gait;
    switched.gallop = true;
    CHECK(creatureFootfalls(CreatureKind::Wolf, before, switched) == 0);
}

TEST_CASE("Pasos: la larva repiquetea anillo a anillo y la bestia apoya sus cuatro zarpas") {
    CreatureState s;
    s.run = 1;
    int taps = 0, paws[4] = {};
    for (int i = 0; i < 600; ++i) {
        CreatureState next = s;
        next.time += 1 / 60.0;
        next.gait = std::fmod(s.gait + 8 / 60.0, 2 * kPi);
        const unsigned feet = creatureFootfalls(CreatureKind::Larva, s, next);
        CHECK((feet & (feet - 1)) == 0);  // De uno en uno
        taps += feet != 0;
        s = next;
    }
    CHECK(taps > 80 && taps < 95);  // Unos nueve por segundo
    double gait = 0;
    for (int i = 0; i < 400; ++i) {
        const double next = std::fmod(gait + 2 * kPi / 40, 2 * kPi);
        const unsigned feet = bossFootfalls(gait, next, 0.9);
        for (int leg = 0; leg < 4; ++leg) paws[leg] += (feet >> leg) & 1;
        gait = next;
    }
    for (const int c : paws) CHECK(c == 10);
}
