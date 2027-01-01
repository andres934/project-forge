#include "Test.h"

#include "forge/Abilities.h"
#include "forge/Combat.h"
#include "forge/Feel.h"

#include <cmath>
#include <set>

using namespace forge;

namespace {
double size(const FxVec& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

ImpactInput hit(double impact) {
    ImpactInput in;
    in.impact = impact;
    return in;
}
} // namespace

TEST_CASE("Sensación: cuanto más fuerte el golpe, más cámara, más luz y más partículas") {
    ImpactInput finisher = hit(60);
    finisher.finisher = true;
    const ImpactFeel feels[] = {impactFeel(hit(12)), impactFeel(hit(25)), impactFeel(hit(60)), impactFeel(finisher)};
    for (int i = 1; i < 4; ++i) {
        CHECK(static_cast<int>(feels[i].tier) == i);
        CHECK(feels[i].kick > feels[i - 1].kick);
        CHECK(feels[i].fovPunch > feels[i - 1].fovPunch);
        const FxRecipe* now = findFx(feels[i].effects[0]);
        const FxRecipe* before = findFx(feels[i - 1].effects[0]);
        CHECK(now && before && now->light.strength > before->light.strength);
        int a = 0, b = 0;
        for (const FxEmitter& e : now->emitters) a += e.count;
        for (const FxEmitter& e : before->emitters) b += e.count;
        CHECK(a > b);
    }
}

TEST_CASE("Sensación: todo efecto y sonido nombrado existe en su catálogo") {
    std::set<std::string> effects, sounds;
    for (int bits = 0; bits < 32; ++bits) {
        for (const double impact : {5.0, 20.0, 70.0}) {
            ImpactInput in = hit(impact);
            in.critical = bits & 1;
            in.finisher = bits & 2;
            in.brokeGuard = bits & 4;
            in.counter = bits & 8;
            in.killed = bits & 16;
            const ImpactFeel f = impactFeel(in);
            effects.insert(f.effects.begin(), f.effects.end());
            for (const SoundPlay& s : f.sounds) sounds.insert(s.id);
            in.action = "relampago_uno";
            const ImpactFeel ray = impactFeel(in);
            effects.insert(ray.effects.begin(), ray.effects.end());
            for (const SoundPlay& s : ray.sounds) sounds.insert(s.id);
            sounds.insert(whooshFor(impact));
        }
    }
    const DefenseResult results[] = {DefenseResult::Missed, DefenseResult::Hit, DefenseResult::Blocked, DefenseResult::PerfectBlock,
                                     DefenseResult::Parried, DefenseResult::Dodged, DefenseResult::PerfectDodge};
    for (const DefenseResult r : results) {
        for (const bool broken : {false, true}) {
            for (const double s : {0.0, 0.05, 0.5}) {
                effects.insert(defenseFeel(r, broken, s).effect);
                sounds.insert(defenseFeel(r, broken, s).sound);
            }
        }
    }
    std::vector<std::string> actions = {"punetazo_cargado", "remate_marcial_suelo", "rafaga_remate"};
    for (const AbilityDef* d : abilitiesOf(WeaponFamily::Gauntlets)) actions.push_back(d->id);
    for (const std::string& a : actions) {
        const ReleaseFeel r = releaseFeel(a);
        effects.insert({r.groundEffect, r.bodyEffect});
        sounds.insert(r.sound);
        CHECK(std::abs(size(strikeAxis(a)) - 1) < 1e-9);
    }
    for (const Surface s : {Surface::Grass, Surface::Dirt, Surface::Stone, Surface::Wood}) {
        effects.insert(stepEffect(s));
        sounds.insert(stepSound(s));
    }
    effects.erase("");
    sounds.erase("");
    for (const std::string& id : effects) CHECK(findFx(id) != nullptr);
    for (const std::string& id : sounds) CHECK(findSound(id) != nullptr);
}

TEST_CASE("Sensación: el combo Relámpago es dorado, su último golpe atraviesa y el remate sigue siendo el remate") {
    double bolt = 0;
    std::set<std::string> looks;
    for (const AttackAction& a : gauntletMoveset().combo) {
        ImpactInput in = hit(a.impact);
        in.action = a.id;
        const ImpactFeel f = impactFeel(in);
        CHECK(isLightning(a.id) && f.bolt >= bolt);
        bolt = f.bolt;
        looks.insert(f.effects[0]);
        in.finisher = true;
        CHECK(impactFeel(in).effects[0] == "golpe_remate" && impactFeel(in).bolt == 0);
    }
    CHECK(looks.size() == 3 && bolt > 250);
    CHECK(impactFeel(hit(60)).bolt == 0);
}

TEST_CASE("Efectos: el rayo une sus dos puntos, espera su turno y respeta el tope de partículas") {
    FxSystem fx(3, 40);
    std::vector<FxQuad> quads;
    fx.bolt({0, 0, 100}, {300, 0, 100}, 20, 0.2, 30, fxcolor::Gold, 4, 0.05);
    CHECK(fx.particles().front().at.x == 0 && fx.particles().back().end.x == 300);
    for (std::size_t i = 1; i < fx.particles().size(); ++i) CHECK(fx.particles()[i].at.x == fx.particles()[i - 1].end.x);
    fx.layout({0, -400, 200}, quads);
    CHECK(quads.empty());
    fx.tick(0.06);
    fx.layout({0, -400, 200}, quads);
    CHECK(quads.size() == fx.particles().size());
    for (int i = 0; i < 20; ++i) fx.bolt({0, 0, 0}, {300, 0, 0}, 20, 0.2, 30, fxcolor::Gold, 4);
    CHECK(fx.particles().size() <= 40);
    fx.tick(1);
    CHECK(fx.particles().empty());
}

TEST_CASE("Sensación: los ids de efectos y sonidos no se repiten y sus cifras tienen sentido") {
    std::set<std::string> seen;
    for (const FxRecipe& r : fxCatalog()) {
        CHECK(seen.insert(r.id).second);
        CHECK(!r.emitters.empty());
        for (const FxEmitter& e : r.emitters) CHECK(e.count > 0 && e.life.min > 0 && e.life.max <= 3 && e.size.min > 0);
    }
    seen.clear();
    for (const SoundCue& c : soundCatalog()) {
        CHECK(seen.insert(c.id).second);
        CHECK(c.variants >= 1 && c.volume > 0 && c.volume <= 1 && c.farRadius > c.nearRadius && c.voices >= 1);
    }
}

TEST_CASE("Sensación: encadenar golpes sube el tono hasta un tope") {
    ImpactInput in = hit(12);
    const double first = impactFeel(in).sounds[0].pitch;
    in.chain = 3;
    const double third = impactFeel(in).sounds[0].pitch;
    in.chain = 500;
    const double last = impactFeel(in).sounds[0].pitch;
    CHECK(first == 1 && third > first && last > third && last < 1.4);
}

TEST_CASE("Sensación: un golpe que quita mucha vida se nota más que un rasguño") {
    const DefenseFeel scratch = defenseFeel(DefenseResult::Hit, false, 0.03), brutal = defenseFeel(DefenseResult::Hit, false, 0.4);
    CHECK(scratch.effect == "recibido_ligero" && brutal.effect == "recibido_pesado");
    CHECK(brutal.hurt > scratch.hurt && brutal.kick > scratch.kick);
    CHECK(defenseFeel(DefenseResult::Dodged, false, 0).effect.empty());
}

TEST_CASE("Sonidos: nunca suena dos veces seguidas la misma variante y salen todas") {
    SoundPicker picker(7);
    const SoundCue& cue = *findSound("golpe_ligero");
    std::set<int> all;
    int last = 0;
    for (int i = 0; i < 300; ++i) {
        const SoundPicker::Pick p = picker.pick(cue);
        CHECK(p.variant != last && p.variant >= 1 && p.variant <= cue.variants);
        CHECK(std::abs(p.pitch - 1) <= cue.pitchJitter + 1e-9);
        all.insert(last = p.variant);
    }
    CHECK(static_cast<int>(all.size()) == cue.variants);
    CHECK(picker.pick(*findSound("carga")).variant == 1);
}

TEST_CASE("Pasos: el suelo se reconoce por el nombre de lo que se pisa") {
    CHECK(surfaceFromName("M_Suelo_Cesped") == Surface::Grass);
    CHECK(surfaceFromName("M_Suelo_Tierra") == Surface::Dirt);
    CHECK(surfaceFromName("M_MazmorraPiedra") == Surface::Stone);
    CHECK(surfaceFromName("MI_Nordic_Cliff_vk2") == Surface::Stone);
    CHECK(surfaceFromName("MI_WoodPlanks") == Surface::Wood);
    CHECK(surfaceFromName("") == Surface::Grass);
}

TEST_CASE("Pasos: una zancada, una pisada; de pie, ninguna") {
    for (const double base : {9.0, 14.0}) {          // Tobillo de animaciones distintas
        for (const double fps : {30.0, 60.0, 144.0}) {
            Footfall foot;
            int steps = 0;
            for (double t = 0; t < 6; t += 1 / fps) {
                const double swing = std::sin(t * 2 * 3.14159265 / 0.6);  // 0,6 s por ciclo
                if (foot.tick(1 / fps, base + 32 * std::max(0.0, swing))) ++steps;
            }
            CHECK(steps >= 9 && steps <= 10);
            Footfall still;
            for (double t = 0; t < 5; t += 1 / fps) CHECK(!still.tick(1 / fps, base + 0.6 * std::sin(t * 3)));
        }
    }
}

TEST_CASE("Efectos: duran poco, respetan el tope y no dejan restos") {
    for (const FxRecipe& r : fxCatalog()) {
        FxSystem fx(3);
        fx.spawn(r, {});
        CHECK(!fx.particles().empty());
        for (int i = 0; i < 60 * 4; ++i) fx.tick(1.0 / 60);
        CHECK(fx.particles().empty());
    }
    FxSystem crowded(3, 100);
    for (int i = 0; i < 20; ++i) crowded.spawn(*findFx("golpe_remate"), {});
    CHECK(crowded.particles().size() == 100);
}

TEST_CASE("Efectos: los rectángulos miran a la cámara, los del suelo quedan tumbados y todo es finito") {
    for (const FxRecipe& r : fxCatalog()) {
        FxSystem fx(11);
        fx.spawn(r, {{100, 50, 90}, {0, 0, 1}, 1, 0, false, {}});
        fx.segment({0, 0, 100}, {30, 10, 120}, 12, 0.2, fxcolor::Flow, 4);
        std::vector<FxQuad> quads;
        for (int i = 0; i < 40; ++i) {
            fx.tick(1.0 / 60);
            fx.layout({-300, 0, 200}, quads);
            bool alpha = false;
            for (const FxQuad& q : quads) {
                CHECK(std::isfinite(q.center.x + q.right.y + q.up.z + q.color.r + q.opacity));
                CHECK(q.opacity >= 0 && q.opacity <= 1 && q.cell >= 0 && q.cell < kFxGrid * kFxGrid);
                CHECK(std::abs(q.right.x * q.up.x + q.right.y * q.up.y + q.right.z * q.up.z) < 1e-3 * (1 + size(q.right) * size(q.up)));
                CHECK(!(alpha && q.blend == FxBlend::Add));  // Primero los de sumar
                alpha = q.blend == FxBlend::Alpha;
            }
        }
    }
    FxSystem ground(5);
    FxRecipe flat{"suelo", {findFx("pisoton")->emitters[0]}, {}};
    ground.spawn(flat, {});
    ground.tick(0.05);
    std::vector<FxQuad> quads;
    ground.layout({-300, 0, 200}, quads);
    CHECK(quads.size() == 1 && std::abs(quads[0].right.z) < 1e-9 && std::abs(quads[0].up.z) < 1e-9);
}

TEST_CASE("Efectos: las esquirlas no atraviesan el suelo") {
    FxSystem fx(9);
    fx.spawn(*findFx("suelo_roto"), {{0, 0, 5}, {0, 0, 1}, 1, 0, false, {}});
    for (int i = 0; i < 90; ++i) {
        fx.tick(1.0 / 60);
        for (const FxParticle& p : fx.particles()) CHECK(p.gravity <= 0 || p.at.z >= -1);
    }
}

TEST_CASE("Efectos: el mismo golpe con otro color conserva el núcleo blanco") {
    FxSystem fx(2);
    FxSpawn s;
    s.tinted = true;
    s.tint = fxcolor::Hurt;
    fx.spawn(*findFx("golpe_ligero"), s);
    const FxParticle& core = fx.particles()[0];
    CHECK(core.from.r > 0.99 && core.from.g > 0.99 && core.from.b > 0.99);
    CHECK(core.to.r > core.to.b);
}

TEST_CASE("Efectos: la ceniza deja sitio para los golpes y se va con el viento hacia arriba") {
    FxSystem fx(5, 100);
    for (int i = 0; i < 200; ++i) fx.spawn(*findFx("ceniza"), {{0, 0, 10}, {1, 0, 0.3}, 1, 0, false, {}});
    CHECK(fx.particles().size() == 60);
    for (int i = 0; i < 30; ++i) fx.tick(1.0 / 60);
    double x = 0, z = 0;
    for (const FxParticle& p : fx.particles()) x += p.at.x, z += p.at.z - 10;
    CHECK(x > 0 && z > 0);
    fx.spawn(*findFx("golpe_ligero"), {});
    CHECK(fx.particles().size() > 60);
}

TEST_CASE("Sensación: entre los golpes pesados la cámara crece con el impacto y nunca alcanza al remate") {
    ImpactInput finisher = hit(12);
    finisher.finisher = true;
    CHECK(impactFeel(hit(40)).kick < impactFeel(hit(70)).kick && impactFeel(hit(40)).scale < impactFeel(hit(70)).scale);
    ImpactInput all = hit(200);
    all.critical = all.counter = all.brokeGuard = all.killed = true;
    CHECK(impactFeel(all).kick < impactFeel(finisher).kick);
    ImpactInput kill = hit(7);
    kill.killed = true;
    CHECK(impactFeel(kill).kick > impactFeel(hit(7)).kick * 2);  // Matar con un golpe flojo también cierra
}

TEST_CASE("Sensación: cada material suena y salta distinto") {
    std::set<std::string> sounds, effects;
    for (const HitMaterial m : {HitMaterial::Cloth, HitMaterial::Fur, HitMaterial::Armour, HitMaterial::Chitin, HitMaterial::Wood}) {
        CHECK(findSound(materialSound(m)) && findFx(materialEffect(m)));
        sounds.insert(materialSound(m));
        effects.insert(materialEffect(m));
        ImpactInput in = hit(25);
        in.material = m;
        CHECK(impactFeel(in).sounds.back().id == materialSound(m) && impactFeel(in).effects.back() == materialEffect(m));
        in.burst = true;
        CHECK(impactFeel(in).effects.back() != materialEffect(m));
    }
    CHECK(sounds.size() == 5 && effects.size() == 5);
}

TEST_CASE("Cámara: la sacudida es suave, va en la dirección del golpe, espera a la pausa y se apaga") {
    for (const double fps : {30.0, 60.0, 144.0}) {
        CameraShake shake;
        shake.hit(1, 1, 0);
        double last = 0, side = 0, up = 0, biggest = 0;
        for (double t = 0; t < 1.2; t += 1 / fps) {
            const ShakeOffset o = shake.tick(1 / fps, false);
            biggest = std::max(biggest, std::abs(o.side - last));
            last = o.side;
            side = std::max(side, std::abs(o.side));
            up = std::max(up, std::abs(o.up));
        }
        CHECK(side > 2 && side <= ShakeConfig{}.distance && up < side * 0.6);
        CHECK(!shake.active() && shake.tick(1 / fps, false).side == 0);
        if (fps > 100) CHECK(biggest < 4);  // Ningún salto de un fotograma a otro
    }
    CameraShake held, free;
    held.hit(1, 0, 1);
    free.hit(1, 0, 1);
    for (int i = 0; i < 9; ++i) {
        held.tick(1.0 / 60, true);
        free.tick(1.0 / 60, false);
    }
    CHECK(held.strength() > free.strength() * 1.5);  // Lo fuerte queda para cuando el golpe sale
    held.hit(0.1, 1, 0);
    CHECK(held.strength() > 0.5);  // Uno flojo no pisa al fuerte
    CHECK(hitShudder(0, 0.15, 3) == 3 && hitShudder(0.15, 0.15, 3) == 0 && hitShudder(-1, 0.15, 3) == 0);
}
