#include "Test.h"

#include "forge/Combat.h"
#include "forge/Drama.h"

#include <algorithm>
#include <cmath>

using namespace forge;

namespace {
Staging stage(bool finisher, bool broke, double impact, int hits = 1, bool channel = false) {
    const BeatInput in{finisher, broke, impact, hits, channel};
    return stagingFor(beatOf(in));
}
} // namespace

TEST_CASE("Puesta en escena: el combo corre y solo el último golpe se acentúa") {
    const WeaponMoveset m = gauntletMoveset();
    for (std::size_t i = 0; i < m.combo.size(); ++i) {
        BeatInput in;
        in.impact = m.combo[i].impact;
        CHECK(beatOf(in) == (i + 1 == m.combo.size() ? Beat::Accent : Beat::Tap));
    }
    BeatInput charged;
    charged.impact = m.charged.impact;
    CHECK(beatOf(charged) == Beat::Accent);
}

TEST_CASE("Puesta en escena: cada momento pesa más que el anterior y lo exclusivo del remate es solo suyo") {
    const Staging tap = stage(false, false, 12), accent = stage(false, false, 32), broke = stage(false, true, 12), finisher = stage(true, false, 12);
    CHECK(tap.freeze < accent.freeze && accent.freeze < broke.freeze && broke.freeze < finisher.freeze);
    CHECK(tap.camera.empty() && tap.slowSeconds == 0 && accent.slowSeconds == 0);
    CHECK(finisher.slowScale < broke.slowScale && finisher.slowSeconds > broke.slowSeconds);
    CHECK(finisher.impactFrame > 0 && finisher.throwSpeed > 0);
    for (const Staging& s : {tap, accent, broke}) CHECK(s.impactFrame == 0 && s.throwSpeed == 0);
}

TEST_CASE("Puesta en escena: las ráfagas no se paran en cada puño, pero romper o rematar con una sí se nota") {
    CHECK(stage(false, false, 40, 5).freeze == 0);
    CHECK(stage(false, false, 40, 1, true).freeze == 0);
    CHECK(stage(false, true, 5, 1, true).freeze > 0);
    CHECK(stage(true, false, 5, 5).impactFrame > 0);
}

TEST_CASE("Puesta en escena: el remate cambia los tiempos y siempre es el golpe más fuerte") {
    const AttackAction light = gauntletMoveset().combo[1];
    const AttackAction f = finisherAction(light);
    CHECK(f.windup > light.windup && f.recovery > light.recovery);
    CHECK(f.id == light.id && f.impact == light.impact && f.reach == light.reach);
    CHECK(f.technicalCoef == light.technicalCoef && f.powerCoef == light.powerCoef);
    // Con la suerte en contra (remate con el puño más flojo) gana a todo lo demás: contraataque, combo y carga completa.
    const WeaponMoveset set = gauntletMoveset();
    const auto damage = [](const AttackAction& a, bool broken, bool counter) {
        Random rng(1);
        HitContext ctx;
        ctx.baseDamage = 100;
        ctx.targetVulnerable = broken;
        ctx.counter = counter;
        return resolvePlayerHit(a, ctx, rng).damage;
    };
    for (const AttackAction& step : set.combo) {
        const double finisher = damage(finisherAction(step), true, false);
        CHECK(finisher > damage(answerAction(true), false, true) && finisher > damage(answerAction(false), false, true));
        CHECK(finisher > damage(chargedAction(set, set.charge.fullCharge), false, false));
        for (const AttackAction& other : set.combo) CHECK(finisher > damage(other, false, false));
        CHECK(finisherAction(step).damageMultiplier >= step.damageMultiplier);  // Nunca lo baja
    }
    const AttackAction last = finisherAction(gauntletMoveset().combo.back());
    CHECK(last.backstep == 0 && last.chain < 0);  // Sus tiempos y su avance son los del remate
    // La preparación cabe de sobra en el tiempo que el enemigo queda roto.
    CHECK(f.windup * 1.4 < BreakConfig{}.vulnerableSeconds * 0.25);
}

TEST_CASE("Puesta en escena: el remate se queda clavado mientras carga y llega aunque el enemigo recule") {
    const DramaConfig cfg;
    const double windup = cfg.finisherWindup * 1.4;
    for (double fps : {30.0, 60.0, 144.0}) {
        for (double start : {0.0, 20.0, 90.0}) {
            const double dt = 1 / fps;
            double room = start, still = 0;
            for (double t = dt; t < windup; t += dt) {
                const double away = t < 0.25 ? 300 : 0;  // Recién roto recula
                const double v = finisherApproach(windup - t, windup, room, away, dt, cfg);
                const double done = t / windup;
                if (done >= cfg.finisherStepUntil && done < cfg.finisherDashFrom) {
                    CHECK(v == 0);
                    still += dt;
                }
                CHECK(v >= 0 && v <= cfg.finisherDashSpeed);
                room += (away - v) * dt;
            }
            CHECK(room < 12);  // El puño tiene de sobra con eso
            CHECK(still > 0.1);
        }
    }
    CHECK(finisherApproach(0.02, windup, -5, 0, 0.016, cfg) == 0);
}

TEST_CASE("Puesta en escena: el directo relámpago salta atrás, se queda clavado y cruza hasta el enemigo") {
    const DramaConfig cfg;
    const AttackAction a = gauntletMoveset().combo.back();
    const double windup = a.windup * 1.4;
    for (double fps : {30.0, 60.0, 144.0}) {
        for (double start : {0.0, 60.0}) {
            const double dt = 1 / fps;
            double room = start, far = start, still = 0;
            for (double t = dt; t < windup; t += dt) {
                const double v = finisherApproach(windup - t, windup, room, 0, dt, cfg, a.backstep);
                if (v == 0) still += dt;
                room -= v * dt;
                far = std::max(far, room);
            }
            CHECK(far - start > a.backstep * 0.7 && far - start < a.backstep * 1.3);
            CHECK(still > 0.2 && room < 12);
        }
    }
}

TEST_CASE("Puesta en escena: el golpe corto sigue al enemigo recién roto que recula") {
    for (double fps : {30.0, 60.0, 144.0}) {
        const double windup = 0.112, dt = 1 / fps;
        double room = 25;
        for (double t = dt; t < windup; t += dt) room += (300 - chaseSpeed(windup - t, room, 300, dt)) * dt;
        CHECK(room < 14);
    }
    CHECK(chaseSpeed(0.05, -3, 200, 0.016) == 0);
}

TEST_CASE("Puesta en escena: la cámara lenta arranca de golpe, no acelera hacia atrás y siempre acaba") {
    const Staging s = stage(true, false, 12);
    CHECK(worldSpeed(s, 0) == s.slowScale);
    double last = 0;
    for (double t = 0; t < 2; t += 0.01) {
        const double v = worldSpeed(s, t);
        CHECK(v >= last && v > 0 && v <= 1);
        last = v;
    }
    CHECK(worldSpeed(s, s.slowSeconds) == 1);
    CHECK(worldSpeed(stage(false, false, 12), 0) == 1);
}

TEST_CASE("Puesta en escena: la cámara sigue suave aunque un golpe pise a otro y acaba donde siempre") {
    CameraTrack track;
    track.play(windupCamera(true, 0.336));
    double last = 0, biggest = 0;
    auto run = [&](double seconds) {
        for (double t = 0; t < seconds; t += 1.0 / 60) {
            const double d = track.tick(1.0 / 60).dolly;
            biggest = std::max(biggest, std::abs(d - last));
            last = d;
        }
    };
    run(0.336);
    CHECK(last > 90);
    track.play(stage(true, false, 12).camera);
    CHECK(track.pose().dolly == last);  // Empezar la siguiente no mueve la cámara
    run(2);
    CHECK(!track.active() && track.pose().dolly == 0 && track.pose().roll == 0);
    CHECK(biggest < 80);
    // Un golpe al aire también devuelve la cámara a su sitio.
    track.play(windupCamera(false, 0.27));
    run(2);
    CHECK(track.pose().dolly == 0 && track.pose().roll == 0);
}

TEST_CASE("Los golpes del combo cruzan hasta el enemigo cercano, pero no persiguen al lejano") {
    const DramaConfig cfg;
    CHECK(std::abs(stepStretch(80, 14, cfg) * 14 - 80) < 1e-9);  // A unos 2 m: llega
    CHECK(std::abs(stepStretch(7, 14, cfg) - 0.5) < 1e-9);       // Cerca: acorta el paso
    CHECK(stepStretch(-5, 14, cfg) == 0);
    CHECK(stepStretch(cfg.comboDash + 1, 14, cfg) == 1);         // Lejos: solo su paso
    CHECK(stepStretch(80, 0, cfg) == 1);
}

TEST_CASE("Esquive perfecto: el mundo se frena sin color, el jugador casi no lo nota y todo vuelve solo") {
    const DramaConfig cfg;
    const Staging s = dodgeStaging(cfg);
    CHECK(std::abs(worldSpeed(s, 0) - cfg.dodgeSlow) < 1e-9 && worldSpeed(s, s.slowSeconds) == 1);
    CHECK(dodgeGray(cfg.dodgeSlow, cfg) == 1 && dodgeGray(1, cfg) == 0);
    CHECK(dodgeOwnSpeed(1, cfg) == 1);
    const double felt = dodgeOwnSpeed(cfg.dodgeSlow, cfg) * cfg.dodgeSlow;  // Velocidad real del jugador
    CHECK(felt > 0.8 && felt <= 1);
    CHECK(s.freeze == 0 && s.impactFrame == 0);
}

TEST_CASE("Contraataque: espera agazapado y llega justo al enemigo, esté pegado o a cinco metros") {
    for (const bool dodge : {true, false}) {
        const AttackAction a = answerAction(dodge);
        CHECK(isAnswer(a.id) && a.damageMultiplier == gauntletMoveset().counter.damageMultiplier);
        const double windup = a.windup * 1.4;
        for (const double start : {0.0, 60.0, dodge ? 500.0 : 180.0}) {
            for (const double fps : {30.0, 60.0, 144.0}) {
                const double dt = 1 / fps;
                double room = start;
                CHECK(counterApproach(windup * 0.9, windup, room, 0, dt) == 0);
                for (double t = dt; t < windup; t += dt) room -= counterApproach(windup - t, windup, room, 0, dt) * dt;
                CHECK(std::abs(room) < 1);  // El gancho solo tiene unos cm de margen
            }
        }
    }
}

TEST_CASE("Contraataque: el mundo sigue sin color hasta que llega el puño y luego vuelve solo") {
    const DramaConfig cfg;
    const double windup = 0.30;
    const Staging s = counterHold(windup, cfg);
    double own = 0, real = 0;
    while (own < windup && real < 2) {
        const double speed = worldSpeed(s, real);
        CHECK(dodgeGray(speed, cfg) == 1);
        own += speed * dodgeOwnSpeed(speed, cfg) / 240;
        real += 1.0 / 240;
    }
    CHECK(real < 0.5);
    CHECK(worldSpeed(s, s.slowSeconds) == 1);
    BeatInput in;
    in.counter = true;
    in.impact = 30;
    CHECK(beatOf(in) == Beat::Counter);
    in.brokeGuard = true;
    CHECK(beatOf(in) == Beat::Break);
    in.finisher = true;
    CHECK(beatOf(in) == Beat::Finisher);
}

TEST_CASE("Puesta en escena: entre los golpes fuertes manda el impacto, siempre por debajo del remate") {
    const auto hit = [](double impact) { BeatInput in; in.impact = impact; return stagingFor(in); };
    const double finisher = stage(true, false, 12).freeze;
    double last = 0;
    for (const double impact : {12.0, 32.0, 45.0, 60.0, 70.0}) {
        const Staging s = hit(impact);
        CHECK(s.freeze > last || impact == 12);
        CHECK(s.freeze < finisher && s.slowSeconds == 0);
        last = s.freeze;
    }
    CHECK(hit(90).freeze == hit(70).freeze);  // Con tope
    CHECK(std::abs(hit(70).camera.front().pose.dolly) > std::abs(hit(32).camera.front().pose.dolly) * 1.5);
    CHECK(std::abs(hit(90).camera.front().pose.dolly) < std::abs(stage(true, false, 12).camera.front().pose.dolly));
}

TEST_CASE("Puesta en escena: los cierres pesan y la cámara lenta al romper se reserva") {
    BeatInput last;
    last.impact = 25;
    last.hits = 5;
    CHECK(stagingFor(last).freeze == 0);
    last.closing = true;
    const Staging closing = stagingFor(last), finisher = stage(true, false, 12);
    CHECK(closing.freeze > DramaConfig{}.accentFreeze && closing.freeze < finisher.freeze);
    CHECK(closing.slowSeconds > closing.freeze && closing.slowSeconds < finisher.slowSeconds && closing.slowScale > finisher.slowScale);
    CHECK(closing.impactFrame == 0 && closing.throwSpeed == 0);
    BeatInput broke;
    broke.brokeGuard = true;
    broke.impact = 12;
    CHECK(stagingFor(broke).slowSeconds > 0);
    broke.crowd = true;
    CHECK(stagingFor(broke).slowSeconds == 0 && stagingFor(broke).freeze == stage(false, true, 12).freeze);
    CHECK(worldSpeed(stagingFor(broke), 0) == 1);
    // Matar con un golpe normal se nota un instante; en una ráfaga no corta el ritmo.
    BeatInput kill;
    kill.impact = 7;
    kill.killed = true;
    CHECK(stagingFor(kill).freeze > 0 && stagingFor(kill).freeze < DramaConfig{}.accentFreeze);
    kill.channel = true;
    CHECK(stagingFor(kill).freeze == 0);
}
