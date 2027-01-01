#include "forge/Effects.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {

constexpr double kPi = 3.14159265358979323846;

FxVec add(const FxVec& a, const FxVec& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
FxVec sub(const FxVec& a, const FxVec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
FxVec mul(const FxVec& a, double k) { return {a.x * k, a.y * k, a.z * k}; }
double dot(const FxVec& a, const FxVec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
FxVec cross(const FxVec& a, const FxVec& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(const FxVec& a) { return std::sqrt(dot(a, a)); }
FxVec unit(const FxVec& a, const FxVec& fallback) {
    const double l = length(a);
    return l > 1e-6 ? mul(a, 1.0 / l) : fallback;
}
FxVec sideOf(const FxVec& n) {
    const FxVec ref = std::abs(n.z) < 0.95 ? FxVec{0, 0, 1} : FxVec{1, 0, 0};
    return unit(cross(ref, n), {0, 1, 0});
}
double lerp(double a, double b, double t) { return a + (b - a) * t; }

// ---- Piezas con las que se montan las recetas ----

using C = FxCell;
using F = FxFacing;

// Fogonazo: aparece ya grande y se apaga en un suspiro.
FxEmitter flash(C cell, double size, double life, FxColor from, FxColor to, double bright) {
    FxEmitter e;
    e.cell = e.altCell = cell;
    e.size = {size, size};
    e.grow = 1.25;
    e.life = {life, life};
    e.from = from;
    e.to = to;
    e.bright = std::min(bright, 6.0);  // Más quema la imagen y se pierde el color
    e.fade = 1.6;
    e.pull = 45;
    return e;
}

// Chispas que salen disparadas, se frenan y caen.
FxEmitter sparks(int count, double speed, double cone, double size, double life, FxColor from, FxColor to, double bright) {
    FxEmitter e;
    e.cell = e.altCell = C::Spark;
    e.facing = F::Velocity;
    e.count = count;
    e.speed = {speed * 0.45, speed * 1.15};
    e.cone = cone;
    e.size = {size * 1.0, size * 2.4};
    e.grow = 0.3;
    e.stretch = 7;
    e.life = {life * 0.6, life * 1.4};
    e.drag = 5.0;
    e.gravity = 700;
    e.from = from;
    e.to = to;
    e.bright = bright;
    e.fade = 0.7;
    e.radius = 6;
    e.pull = 25;
    return e;
}

// Onda que se abre de golpe y se deshace.
FxEmitter wave(C cell, F facing, double from, double to, double life, FxColor a, FxColor b, double bright) {
    FxEmitter e;
    e.cell = e.altCell = cell;
    e.facing = facing;
    e.size = {from, from};
    e.grow = to / from;
    e.life = {life, life};
    e.from = a;
    e.to = b;
    e.bright = bright;
    e.fade = 1.1;
    e.erodeTo = 0.55;
    return e;
}

FxEmitter dust(int count, double speed, double cone, double size, double life, FxColor color, double opacity) {
    FxEmitter e;
    e.cell = C::SmokeA;
    e.altCell = C::SmokeB;
    e.blend = FxBlend::Alpha;
    e.count = count;
    e.speed = {speed * 0.4, speed};
    e.cone = cone;
    e.size = {size * 0.7, size * 1.3};
    e.grow = 2.4;
    e.life = {life * 0.7, life * 1.2};
    e.drag = 4.5;
    e.spin = 50;
    e.from = e.to = color;
    e.opacity = opacity;
    e.fade = 1.2;
    e.erodeTo = 0.45;
    return e;
}

FxEmitter shards(int count, double speed, double cone, double size, double life, FxColor from, FxColor to, FxBlend blend, double bright) {
    FxEmitter e;
    e.cell = C::ShardA;
    e.altCell = C::ShardB;
    e.blend = blend;
    e.count = count;
    e.speed = {speed * 0.4, speed * 1.2};
    e.cone = cone;
    e.size = {size * 0.5, size * 1.4};
    e.grow = 0.5;
    e.life = {life * 0.6, life * 1.3};
    e.drag = 1.4;
    e.gravity = 1300;
    e.spin = 720;
    e.from = from;
    e.to = to;
    e.bright = bright;
    e.fade = 0.5;
    e.radius = 14;
    return e;
}

FxEmitter with(FxEmitter e, double delay, double along = 0, double height = 0) {
    e.delay = delay;
    e.along = along;
    e.height = height;
    return e;
}

FxLight light(FxColor c, double strength, double radius, double life) { return {c, strength, radius, life}; }

std::vector<FxRecipe> buildCatalog() {
    using namespace fxcolor;
    std::vector<FxRecipe> r;
    const FxColor hot{0.80, 0.97, 1.0};

    // ================= Golpes del jugador =================
    r.push_back({"golpe_ligero", {
        flash(C::Star, 90, 0.09, White, Flow, 4),
        flash(C::Glow, 130, 0.13, Flow, DeepFlow, 1.6),
        wave(C::Ring, F::Axis, 25, 120, 0.17, hot, DeepFlow, 2.6),
        sparks(12, 950, 62, 7, 0.24, White, Flow, 8),
    }, light(Flow, 1.0, 320, 0.10)});

    r.push_back({"golpe_medio", {
        flash(C::Star, 130, 0.10, White, Flow, 5),
        flash(C::Speed, 175, 0.11, Flow, DeepFlow, 2),
        flash(C::Glow, 190, 0.15, Flow, DeepFlow, 1.8),
        wave(C::Ring, F::Axis, 30, 185, 0.21, hot, DeepFlow, 4),
        sparks(20, 1250, 58, 8, 0.30, White, Flow, 9),
        dust(4, 260, 80, 34, 0.38, Dust, 0.22),
    }, light(Flow, 1.8, 420, 0.13)});

    {
        FxEmitter second = with(wave(C::Ring, F::Axis, 40, 210, 0.30, Flow, DeepFlow, 3), 0.045, 55);
        FxEmitter splash = flash(C::Splash, 210, 0.19, hot, DeepFlow, 3);
        splash.erodeTo = 0.75;
        r.push_back({"golpe_pesado", {
            flash(C::Star, 180, 0.12, White, Flow, 6),
            splash,
            flash(C::Speed, 270, 0.13, Flow, DeepFlow, 2.2),
            flash(C::Glow, 290, 0.19, Flow, DeepFlow, 2.0),
            wave(C::Ring, F::Axis, 40, 300, 0.27, White, DeepFlow, 5.5),
            second,
            sparks(34, 1750, 52, 10, 0.38, White, Flow, 11),
            shards(8, 750, 70, 11, 0.55, Rock, Rock, FxBlend::Alpha, 1),
            dust(8, 420, 85, 50, 0.55, Dust, 0.30),
        }, light(Flow, 3.2, 620, 0.17)});
    }
    {
        // Remate: núcleo blanco breve, corona dorada y dos ondas encadenadas que salen por la espalda del enemigo.
        FxEmitter splash = flash(C::Splash, 300, 0.26, White, Ember, 3.5);
        splash.erodeTo = 0.8;
        r.push_back({"golpe_remate", {
            flash(C::Star, 250, 0.14, White, Gold, 8),
            splash,
            flash(C::Speed, 400, 0.17, Gold, Ember, 2.4),
            flash(C::Glow, 380, 0.26, Gold, Ember, 1.8),
            wave(C::Ring, F::Axis, 60, 400, 0.32, White, Flow, 4.5),
            with(wave(C::Ring, F::Axis, 50, 300, 0.34, Gold, Ember, 4), 0.05, 90),
            sparks(46, 2300, 52, 17, 0.5, White, Gold, 13),
            sparks(20, 1200, 120, 8, 0.6, Gold, Ember, 9),
            shards(14, 1000, 75, 14, 0.75, Rock, Rock, FxBlend::Alpha, 1),
            dust(12, 600, 88, 70, 0.75, Dust, 0.34),
        }, light(Gold, 5, 900, 0.24)});
    }
    r.push_back({"critico", {
        flash(C::Glint, 230, 0.16, White, Gold, 6),
        wave(C::Ring, F::Camera, 30, 170, 0.20, Gold, Ember, 4),
        sparks(16, 1500, 110, 9, 0.42, White, Gold, 12),
    }, light(Gold, 2.2, 480, 0.14)});
    {
        // Contraataques: un corte de aire en la dirección del golpe. El gancho sube y levanta el suelo; el directo atraviesa.
        FxEmitter gust = sparks(10, 2600, 9, 13, 0.28, White, Wind, 4);
        gust.gravity = 0;
        gust.stretch = 10;
        FxEmitter splash = flash(C::Splash, 210, 0.20, White, Wind, 1.6);
        splash.erodeTo = 0.8;
        r.push_back({"contra_gancho", {
            flash(C::Star, 150, 0.10, White, Wind, 2.6),
            splash,
            gust,
            wave(C::Ring, F::Axis, 40, 230, 0.22, White, Wind, 2.6),
            with(wave(C::Ring, F::Axis, 35, 180, 0.28, Wind, DeepFlow, 2), 0.06, 95),
            sparks(24, 1500, 60, 9, 0.42, White, Wind, 8),
            shards(7, 760, 60, 10, 0.55, Rock, Rock, FxBlend::Alpha, 1),
        }, light(Wind, 2.4, 620, 0.16)});
        r.push_back({"contra_directo", {
            flash(C::Star, 150, 0.10, White, Wind, 2.6),
            splash,
            flash(C::Speed, 330, 0.13, White, Wind, 1.4),
            gust,
            wave(C::Ring, F::Axis, 45, 280, 0.22, White, Wind, 2.6),
            with(wave(C::Ring, F::Axis, 40, 220, 0.28, Wind, DeepFlow, 2), 0.05, 110),
            sparks(26, 1700, 55, 9, 0.40, White, Wind, 8),
            dust(6, 420, 85, 48, 0.5, Dust, 0.28),
        }, light(Wind, 2.4, 620, 0.16)});
    }
    r.push_back({"contraataque", {
        flash(C::Glint, 300, 0.20, White, Flow, 12),
        wave(C::Speed, F::Camera, 120, 330, 0.18, hot, Flow, 4),
    }, light(Flow, 2.0, 520, 0.16)});
    {
        // Ruptura: la guardia salta en pedazos como un cristal.
        FxEmitter dome = wave(C::Ring, F::Camera, 60, 360, 0.30, White, Glass, 3.5);
        r.push_back({"ruptura", {
            flash(C::Star, 210, 0.13, White, Glass, 6),
            dome,
            shards(34, 1300, 150, 34, 0.75, White, Glass, FxBlend::Add, 3),
            shards(22, 600, 180, 22, 0.95, Glass, DeepFlow, FxBlend::Add, 3),
            flash(C::Glow, 340, 0.24, Glass, DeepFlow, 1.7),
        }, light(Glass, 5, 800, 0.22)});
    }
    {
        FxEmitter motes = sparks(26, 380, 180, 7, 0.95, White, Flow, 6);
        motes.gravity = -220;
        motes.stretch = 2;
        motes.drag = 2.2;
        motes.radius = 45;
        motes.cell = motes.altCell = C::Ember;
        r.push_back({"muerte_enemigo", {
            motes,
            wave(C::DustRing, F::Ground, 70, 330, 0.45, Flow, DeepFlow, 1.8),
            dust(9, 300, 180, 60, 0.8, Dust, 0.30),
        }, light(Flow, 1.6, 500, 0.3)});
    }

    // ================= De qué está hecho lo golpeado =================
    r.push_back({"trozos_tela", {dust(5, 300, 70, 20, 0.32, {0.62, 0.55, 0.45}, 0.35)}, {}});
    {
        FxEmitter tufts = shards(7, 380, 75, 9, 0.5, {0.30, 0.25, 0.20}, {0.30, 0.25, 0.20}, FxBlend::Alpha, 1);
        tufts.drag = 5;
        tufts.gravity = 320;  // El pelo flota
        r.push_back({"trozos_pelo", {tufts, dust(3, 220, 80, 18, 0.35, {0.42, 0.36, 0.30}, 0.3)}, {}});
    }
    r.push_back({"trozos_placa", {
        sparks(10, 1100, 75, 6, 0.28, White, Gold, 6),
        shards(5, 620, 70, 8, 0.5, {0.34, 0.34, 0.36}, {0.24, 0.24, 0.26}, FxBlend::Alpha, 1),
    }, {}});
    r.push_back({"trozos_quitina", {
        shards(9, 680, 75, 8, 0.5, {0.24, 0.16, 0.30}, {0.16, 0.10, 0.20}, FxBlend::Alpha, 1),
        sparks(5, 800, 70, 5, 0.25, {0.75, 0.45, 1.0}, {0.45, 0.15, 0.8}, 3),
    }, {}});
    r.push_back({"trozos_madera", {
        shards(9, 560, 75, 10, 0.55, {0.46, 0.31, 0.17}, {0.34, 0.22, 0.12}, FxBlend::Alpha, 1),
        dust(3, 220, 80, 20, 0.4, {0.55, 0.42, 0.28}, 0.3),
    }, {}});

    // ================= Combo Relámpago =================
    const FxColor pale{1.0, 0.86, 0.50};
    {
        // Puños repetidos: destellos alargados que salen a la vez alrededor del de verdad.
        FxEmitter fists = sparks(5, 620, 5, 15, 0.13, pale, Volt, 4);
        fists.radius = 24;
        fists.stretch = 5;
        fists.gravity = 0;
        fists.along = -30;
        r.push_back({"rayo_toque", {
            flash(C::Star, 85, 0.07, pale, Volt, 2.6),
            flash(C::Glow, 120, 0.11, Volt, Ember, 1.2),
            fists,
            sparks(9, 1250, 60, 6, 0.20, pale, Volt, 9),
        }, light(Volt, 1.2, 340, 0.08)});
        FxEmitter wide = fists;
        wide.count = 7;
        r.push_back({"rayo_costado", {
            flash(C::Star, 120, 0.09, pale, Volt, 3),
            flash(C::Splash, 130, 0.13, pale, Volt, 1.4),
            flash(C::Glow, 180, 0.14, Volt, Ember, 1.4),
            wave(C::Ring, F::Axis, 30, 140, 0.15, pale, Volt, 1.6),
            wide,
            sparks(18, 1500, 58, 8, 0.28, pale, Volt, 10),
        }, light(Volt, 2.0, 460, 0.12)});
        FxEmitter splash = flash(C::Splash, 200, 0.17, pale, Volt, 1.6);
        splash.erodeTo = 0.8;
        FxEmitter lance = sparks(12, 3400, 7, 15, 0.26, pale, Volt, 10);  // Lo que atraviesa al enemigo y sigue
        lance.gravity = 0;
        lance.stretch = 11;
        r.push_back({"rayo_final", {
            flash(C::Star, 180, 0.10, pale, Volt, 4),
            splash,
            flash(C::Speed, 380, 0.13, Volt, Ember, 1.3),
            flash(C::Glow, 300, 0.20, Volt, Ember, 1.1),
            wave(C::Ring, F::Axis, 45, 250, 0.20, pale, Volt, 2),
            with(wave(C::Ring, F::Axis, 40, 210, 0.26, Volt, Ember, 2), 0.05, 110),
            lance,
            sparks(34, 1900, 60, 10, 0.42, pale, Volt, 11),
            shards(8, 800, 75, 12, 0.6, Rock, Rock, FxBlend::Alpha, 1),
            dust(9, 520, 88, 55, 0.6, Dust, 0.30),
        }, light(Volt, 4.2, 800, 0.18)});
        // El silencio: la luz acude al puño escondido.
        FxEmitter in = sparks(5, 420, 180, 5, 0.20, Volt, pale, 7);
        in.inward = true;
        in.radius = 95;
        in.gravity = in.drag = 0;
        in.stretch = 9;
        in.grow = 0.4;
        r.push_back({"rayo_carga", {in}, {}});
        r.push_back({"rayo_salida", {
            wave(C::DustRing, F::Ground, 60, 420, 0.32, Volt, Ember, 0.9),
            dust(8, 480, 88, 48, 0.5, Dust, 0.32),
        }, light(Gold, 1.8, 460, 0.1)});
    }

    // ================= Habilidades y acciones =================
    {
        // Brasas que acuden al puño mientras se carga.
        FxEmitter in = sparks(3, 260, 180, 4.5, 0.26, Flow, White, 6);
        in.inward = true;
        in.radius = 75;
        in.gravity = 0;
        in.drag = 0;
        in.stretch = 6;
        in.grow = 0.4;
        r.push_back({"carga_brasas", {in}, {}});
        r.push_back({"carga_lista", {
            flash(C::Glint, 210, 0.22, White, Gold, 12),
            wave(C::Ring, F::Camera, 150, 24, 0.20, Gold, White, 5),
            sparks(14, 520, 180, 6, 0.35, White, Gold, 9),
        }, light(Gold, 2.6, 480, 0.2)});
    }
    {
        // Pisotón: el suelo se raja y levanta un anillo de polvo.
        FxEmitter crack = wave(C::Crack, F::Ground, 250, 330, 0.95, Flow, DeepFlow, 3);
        crack.erodeTo = 0.9;
        FxEmitter rocks = shards(14, 620, 65, 12, 0.75, Rock, Rock, FxBlend::Alpha, 1);
        rocks.lift = 380;
        r.push_back({"pisoton", {
            crack,
            wave(C::DustRing, F::Ground, 80, 520, 0.38, hot, DeepFlow, 2.2),
            rocks,
            dust(14, 640, 90, 55, 0.65, Dust, 0.36),
        }, light(Flow, 2.5, 560, 0.2)});

        FxEmitter bigCrack = wave(C::Crack, F::Ground, 430, 560, 1.5, Gold, Ember, 3.5);
        bigCrack.erodeTo = 0.9;
        FxEmitter bigRocks = shards(30, 900, 60, 18, 1.0, Rock, Rock, FxBlend::Alpha, 1);
        bigRocks.lift = 620;
        FxEmitter pillar = sparks(26, 1700, 26, 12, 0.5, White, Gold, 11);
        pillar.facing = F::Velocity;
        r.push_back({"suelo_roto", {
            bigCrack,
            flash(C::Glow, 480, 0.22, Gold, Ember, 1.6),
            wave(C::DustRing, F::Ground, 120, 900, 0.48, Gold, Ember, 1.6),
            with(wave(C::Ring, F::Ground, 90, 700, 0.36, Gold, Ember, 4), 0.06),
            bigRocks,
            pillar,
            dust(22, 900, 90, 90, 0.95, Dust, 0.42),
        }, light(Gold, 6, 950, 0.3)});
    }
    {
        // Rueda de torsión: media luna que gira con el talón a la altura de la cadera.
        FxEmitter arc = wave(C::Arc, F::Ground, 380, 500, 0.26, White, DeepFlow, 6);
        arc.spin = 900;
        arc.erodeTo = 0.8;
        FxEmitter trail = arc;
        trail.delay = 0.035;
        trail.from = Flow;
        trail.bright = 3.5;
        r.push_back({"torsion", {arc, trail,
            wave(C::Ring, F::Ground, 200, 560, 0.28, Flow, DeepFlow, 2.5),
            sparks(26, 1300, 95, 8, 0.32, White, Flow, 8),
        }, light(Flow, 2.6, 600, 0.18)});
        FxEmitter rise = wave(C::Arc, F::Camera, 260, 380, 0.30, White, DeepFlow, 6);
        rise.erodeTo = 0.8;
        rise.randomAngle = false;
        FxEmitter up = sparks(24, 1500, 30, 9, 0.4, White, Flow, 9);
        r.push_back({"hacha", {rise, up, dust(8, 420, 90, 45, 0.5, Dust, 0.28)}, light(Flow, 2.2, 520, 0.16)});
    }
    {
        // Doble palma: tres anillos que avanzan y empujan el aire.
        FxEmitter a = wave(C::Ring, F::Axis, 60, 260, 0.26, White, Flow, 6);
        FxEmitter b = with(wave(C::Ring, F::Axis, 60, 360, 0.30, Flow, DeepFlow, 5), 0.04, 70);
        FxEmitter c = with(wave(C::Ring, F::Axis, 60, 460, 0.34, Flow, DeepFlow, 4), 0.08, 150);
        for (FxEmitter* e : {&a, &b, &c}) e->speed = {420, 420}, e->cone = 0;
        r.push_back({"palma", {a, b, c, flash(C::Splash, 260, 0.16, White, Flow, 6),
            sparks(30, 2200, 22, 10, 0.34, White, Flow, 10), dust(10, 900, 30, 60, 0.6, Dust, 0.28)}, light(Flow, 3, 640, 0.18)});
    }
    {
        FxEmitter ring = wave(C::Ring, F::Axis, 46, 78, 0.16, White, DeepFlow, 4);
        FxEmitter core = flash(C::Glow, 78, 0.10, White, Flow, 5);
        core.pull = 0;
        FxEmitter bits = sparks(3, 260, 180, 5, 0.22, White, Flow, 6);
        r.push_back({"onda_vuelo", {core, ring, bits}, {}});
        r.push_back({"onda_lanzar", {flash(C::Star, 130, 0.10, White, Flow, 8), wave(C::Ring, F::Axis, 30, 190, 0.20, White, DeepFlow, 5),
            sparks(14, 1500, 25, 7, 0.24, White, Flow, 9)}, light(Flow, 1.6, 420, 0.1)});
        r.push_back({"onda_choque", {flash(C::Splash, 170, 0.15, White, Flow, 6), wave(C::Ring, F::Axis, 40, 200, 0.22, White, DeepFlow, 4),
            sparks(16, 1000, 90, 7, 0.28, White, Flow, 8)}, light(Flow, 1.6, 420, 0.12)});
    }
    {
        FxEmitter burst = sparks(16, 1900, 90, 9, 0.36, White, Flow, 10);
        burst.coneMin = 70;
        r.push_back({"mil_direcciones", {
            flash(C::Speed, 400, 0.15, Flow, DeepFlow, 2.5),
            wave(C::Ring, F::Ground, 120, 760, 0.34, White, DeepFlow, 5),
            burst,
            dust(8, 700, 90, 60, 0.55, Dust, 0.26)}, light(Flow, 4, 850, 0.18)});
    }
    {
        FxEmitter lines = sparks(16, 700, 14, 6, 0.24, White, Flow, 5);
        lines.speed = {-900, -350};  // Quedan atrás
        lines.stretch = 14;
        lines.gravity = 0;
        lines.radius = 60;
        r.push_back({"embestida", {lines, wave(C::Ring, F::Axis, 50, 280, 0.24, White, DeepFlow, 4),
            dust(10, 420, 85, 48, 0.55, Dust, 0.34)}, light(Flow, 1.6, 460, 0.14)});
        FxEmitter soft = lines;
        soft.count = 9;
        soft.bright = 2.2;
        soft.from = Steel;
        r.push_back({"esquiva", {soft, dust(6, 260, 85, 36, 0.45, Dust, 0.26)}, {}});
        // Esquive a ras de suelo: sale con un soplo, abre un surco (briznas en la hierba, polvo en lo demás) y frena.
        r.push_back({"ras_salida", {wave(C::DustRing, F::Ground, 50, 270, 0.30, White, Wind, 0.7), dust(5, 280, 85, 36, 0.45, Dust, 0.26)}, {}});
        FxEmitter blades = shards(7, 300, 80, 17, 0.60, FxColor{0.42, 0.62, 0.14}, FxColor{0.20, 0.32, 0.06}, FxBlend::Alpha, 1);
        blades.lift = 290;
        blades.gravity = 900;
        r.push_back({"ras_hierba", {blades, dust(1, 150, 85, 30, 0.40, Dust, 0.20)}, {}});
        r.push_back({"ras_polvo", {dust(3, 210, 85, 36, 0.50, Dust, 0.28)}, {}});
        r.push_back({"ras_freno", {dust(8, 330, 80, 44, 0.55, Dust, 0.32)}, {}});
        r.push_back({"esquiva_perfecta", {
            flash(C::Glint, 260, 0.24, White, FxColor{0.25, 1.0, 0.45}, 9),
            wave(C::Ring, F::Camera, 60, 420, 0.34, White, FxColor{0.15, 0.9, 0.4}, 4),
            sparks(18, 700, 180, 6, 0.5, White, FxColor{0.25, 1.0, 0.45}, 7)}, light(FxColor{0.25, 1.0, 0.45}, 2.2, 520, 0.22)});
    }
    {
        FxEmitter calm = wave(C::Ring, F::Ground, 320, 70, 0.34, Flow, White, 3);
        r.push_back({"postura", {calm, with(flash(C::Glint, 150, 0.22, White, Flow, 4), 0, 0, 110)}, light(Flow, 1.2, 380, 0.2)});
    }

    // ================= Defensa del jugador =================
    r.push_back({"bloqueo", {
        flash(C::Star, 110, 0.09, White, Steel, 7),
        wave(C::Ring, F::Axis, 40, 170, 0.18, Steel, DeepFlow, 2.6),
        sparks(16, 900, 85, 6, 0.32, White, Ember, 9),
    }, light(Steel, 1.3, 360, 0.1)});
    r.push_back({"bloqueo_perfecto", {
        flash(C::Glint, 280, 0.20, White, Gold, 12),
        flash(C::Star, 170, 0.11, White, Gold, 10),
        wave(C::Ring, F::Axis, 50, 330, 0.27, White, Gold, 5),
        sparks(28, 1400, 88, 8, 0.45, White, Gold, 12),
    }, light(Gold, 3, 620, 0.18)});
    r.push_back({"parry", {
        flash(C::Glint, 380, 0.24, White, Flow, 15),
        flash(C::Star, 220, 0.13, White, Flow, 13),
        wave(C::Ring, F::Camera, 50, 420, 0.30, White, Flow, 6),
        wave(C::Speed, F::Camera, 160, 460, 0.18, hot, DeepFlow, 4),
        sparks(38, 1900, 100, 9, 0.5, White, Ember, 13),
    }, light(Flow, 4.5, 780, 0.2)});
    r.push_back({"guardia_rota", {
        flash(C::Star, 240, 0.13, White, Ember, 10),
        shards(22, 1000, 140, 16, 0.7, Gold, Ember, FxBlend::Add, 5),
        wave(C::Ring, F::Camera, 60, 340, 0.28, Gold, Hurt, 4),
    }, light(Ember, 3, 620, 0.2)});

    // ================= Golpes de los enemigos al jugador =================
    {
        FxEmitter cut = flash(C::Splash, 130, 0.17, Hurt, DarkHurt, 4);
        cut.erodeTo = 0.7;
        r.push_back({"recibido_ligero", {
            flash(C::Star, 105, 0.09, White, Hurt, 7), cut,
            sparks(14, 850, 75, 7, 0.32, FxColor{1, 0.55, 0.45}, Hurt, 7)}, light(Hurt, 1.2, 340, 0.12)});
        FxEmitter big = flash(C::Splash, 240, 0.24, Hurt, DarkHurt, 5);
        big.erodeTo = 0.75;
        r.push_back({"recibido_pesado", {
            flash(C::Star, 200, 0.12, White, Hurt, 11), big,
            flash(C::Speed, 280, 0.13, Hurt, DarkHurt, 2.5),
            wave(C::Ring, F::Axis, 40, 300, 0.26, FxColor{1, 0.6, 0.5}, Hurt, 4.5),
            sparks(30, 1500, 70, 9, 0.45, White, Hurt, 9),
            shards(8, 700, 80, 10, 0.6, Hurt, DarkHurt, FxBlend::Alpha, 1),
            dust(7, 380, 88, 48, 0.5, Dust, 0.28)}, light(Hurt, 3, 620, 0.2)});
    }
    {
        FxEmitter crack = wave(C::Crack, F::Ground, 420, 520, 1.2, Ember, Hurt, 3);
        crack.erodeTo = 0.9;
        FxEmitter rocks = shards(22, 800, 65, 17, 0.9, Rock, Rock, FxBlend::Alpha, 1);
        rocks.lift = 480;
        r.push_back({"suelo_enemigo", {crack, wave(C::DustRing, F::Ground, 120, 780, 0.42, FxColor{1, 0.6, 0.35}, Hurt, 2.4),
            rocks, dust(18, 800, 90, 80, 0.85, Dust, 0.42)}, light(Ember, 3.5, 760, 0.22)});
        r.push_back({"embestida_enemigo", {dust(5, 260, 80, 50, 0.6, Dust, 0.34), shards(3, 420, 60, 9, 0.5, Rock, Rock, FxBlend::Alpha, 1)}, {}});
        r.push_back({"aviso_imparable", {
            flash(C::Glint, 270, 0.30, White, Hurt, 11),
            wave(C::Ring, F::Camera, 210, 30, 0.24, Hurt, White, 4)}, light(Hurt, 2, 520, 0.24)});
        r.push_back({"rugido", {
            wave(C::Ring, F::Camera, 120, 900, 0.5, Anomaly, FxColor{0.2, 0.02, 0.6}, 3),
            with(wave(C::Ring, F::Camera, 120, 1100, 0.6, Anomaly, FxColor{0.2, 0.02, 0.6}, 2.4), 0.16),
            with(wave(C::Speed, F::Camera, 300, 1000, 0.45, FxColor{0.8, 0.5, 1}, Anomaly, 2), 0.05),
            dust(14, 700, 90, 100, 1.1, Dust, 0.32)}, light(Anomaly, 5, 1200, 0.6)});
        r.push_back({"paso_jefe", {dust(7, 330, 90, 60, 0.7, Dust, 0.32)}, {}});
    }

    // ================= Pasos y aterrizajes =================
    r.push_back({"paso_polvo", {dust(3, 95, 90, 15, 0.45, Dust, 0.20)}, {}});
    r.push_back({"paso_piedra", {dust(2, 80, 90, 11, 0.32, FxColor{0.4, 0.4, 0.42}, 0.13)}, {}});
    {
        FxEmitter blades = shards(5, 200, 65, 9, 0.40, FxColor{0.16, 0.28, 0.06}, FxColor{0.10, 0.20, 0.04}, FxBlend::Alpha, 1);
        blades.lift = 80;
        r.push_back({"paso_hierba", {blades}, {}});
    }
    r.push_back({"aterrizaje", {wave(C::DustRing, F::Ground, 50, 260, 0.36, FxColor{0.6, 0.55, 0.5}, Dust, 0.5),
        dust(9, 330, 90, 34, 0.55, Dust, 0.30)}, {}});

    // ================= Cuerpos que se deshacen =================
    {
        // Láminas de ceniza: se desprenden despacio, el viento las lleva y se deshacen en el aire. El eje es el viento.
        const FxColor ash{0.11, 0.092, 0.08}, paleAsh{0.25, 0.23, 0.21};
        FxEmitter flakes = shards(2, 200, 24, 3.6, 1.7, ash, paleAsh, FxBlend::Alpha, 1);
        flakes.facing = FxFacing::Velocity;  // Alargadas: de cara a la cámara y tan pequeñas parecían cuadrados
        flakes.stretch = 1.9;
        flakes.grow = 0.25;
        flakes.lift = 60;
        flakes.drag = 0.25;
        flakes.gravity = -25;
        flakes.spin = 260;
        flakes.radius = 5;
        flakes.spread = 0.12;
        flakes.erodeTo = 0.5;
        // Polvo fino entre las láminas: es lo que da la estela.
        FxEmitter grains = flakes;
        grains.cell = C::SmokeA;
        grains.altCell = C::SmokeB;
        grains.facing = FxFacing::Camera;
        grains.stretch = 1;
        grains.count = 4;
        grains.size = {1.4, 4.0};
        grains.speed = {60, 300};
        grains.life = {0.9, 2.0};
        grains.grow = 0.6;
        grains.radius = 8;
        r.push_back({"ceniza", {flakes, grains}, {}, true});
        // La misma, clara: para lugares oscuros como la mazmorra.
        for (FxEmitter* e : {&flakes, &grains}) {
            e->from = FxColor{0.62, 0.58, 0.55};
            e->to = FxColor{0.95, 0.92, 0.90};
        }
        r.push_back({"ceniza_clara", {flakes, grains}, {}, true});
        FxEmitter veil = dust(1, 110, 25, 26, 1.3, FxColor{0.13, 0.115, 0.10}, 0.16);
        veil.lift = 35;
        veil.drag = 0.5;
        r.push_back({"ceniza_velo", {veil}, {}, true});
    }
    return r;
}

FxColor retint(const FxColor& c, const FxColor& tint) {
    // Los núcleos blancos se quedan blancos; lo que tiene color pasa al pedido.
    const double low = std::min({c.r, c.g, c.b}), high = std::max({c.r, c.g, c.b});
    const double k = high > 1e-6 ? 1.0 - low / high : 0.0;
    return {lerp(c.r, tint.r * high, k), lerp(c.g, tint.g * high, k), lerp(c.b, tint.b * high, k)};
}

} // namespace

const std::vector<FxRecipe>& fxCatalog() {
    static const std::vector<FxRecipe> catalog = buildCatalog();
    return catalog;
}

const FxRecipe* findFx(const std::string& id) {
    for (const FxRecipe& r : fxCatalog()) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

void FxSystem::spawn(const FxRecipe& recipe, const FxSpawn& where) {
    const FxVec axis = unit(where.axis, {1, 0, 0});
    const FxVec side = sideOf(axis);
    const FxVec lift = cross(axis, side);
    const int limit = recipe.ambient ? static_cast<int>(budget_ * kFxAmbientShare) : budget_;
    auto pick = [this](const FxRange& range) { return lerp(range.min, range.max, rng_.unit()); };
    for (const FxEmitter& e : recipe.emitters) {
        for (int i = 0; i < e.count; ++i) {
            if (static_cast<int>(particles_.size()) >= limit) return;
            FxParticle p;
            // Dirección dentro del cono, repartida por igual en la esfera.
            const double open = std::cos(e.cone * kPi / 180), close = std::cos(e.coneMin * kPi / 180);
            const double c = lerp(close, open, rng_.unit());
            const double s = std::sqrt(std::max(0.0, 1 - c * c));
            const double turn = rng_.unit() * 2 * kPi;
            const FxVec dir = add(mul(axis, c), add(mul(side, s * std::cos(turn)), mul(lift, s * std::sin(turn))));
            const double speed = pick(e.speed) * where.scale;
            p.life = std::max(0.01, pick(e.life));
            p.age = -(e.delay + e.spread * rng_.unit());
            p.at = add(where.at, add(mul(axis, e.along * where.scale), {0, 0, e.height * where.scale}));
            if (e.inward) {
                p.at = add(p.at, mul(dir, e.radius * where.scale * (0.6 + 0.4 * rng_.unit())));
                p.velocity = mul(dir, -speed);
            } else {
                if (e.radius > 0) {
                    const double z = rng_.unit() * 2 - 1, a = rng_.unit() * 2 * kPi, q = std::sqrt(std::max(0.0, 1 - z * z));
                    p.at = add(p.at, mul({q * std::cos(a), q * std::sin(a), z}, e.radius * where.scale * rng_.unit()));
                }
                p.velocity = add(mul(dir, speed), {0, 0, e.lift * where.scale * lerp(0.4, 1.0, rng_.unit())});
            }
            p.axis = axis;
            p.size = pick(e.size) * where.scale;
            p.grow = e.grow;
            p.stretch = e.stretch;
            p.drag = e.drag;
            p.gravity = e.gravity;
            p.floor = where.floor;
            p.angle = e.randomAngle ? rng_.unit() * 360 : 0;
            p.spin = e.spin * lerp(0.6, 1.2, rng_.unit());
            if (e.facing == FxFacing::Camera && rng_.chance(0.5)) p.spin = -p.spin;
            p.pull = e.pull * where.scale;
            p.from = where.tinted ? retint(e.from, where.tint) : e.from;
            p.to = where.tinted ? retint(e.to, where.tint) : e.to;
            p.bright = e.bright;
            p.opacity = e.opacity;
            p.fade = e.fade;
            p.erodeFrom = e.erodeFrom;
            p.erodeTo = e.erodeTo;
            p.cell = rng_.chance(0.5) ? e.cell : e.altCell;
            p.blend = e.blend;
            p.facing = e.facing;
            particles_.push_back(p);
        }
    }
}

void FxSystem::segment(const FxVec& a, const FxVec& b, double width, double life, const FxColor& color, double bright) {
    if (static_cast<int>(particles_.size()) >= budget_ || length(sub(b, a)) < 0.5) return;
    FxParticle p;
    p.at = a;
    p.end = b;
    p.size = width;
    p.grow = 0.15;
    p.life = std::max(0.01, life);
    p.from = {lerp(color.r, 1, 0.7), lerp(color.g, 1, 0.7), lerp(color.b, 1, 0.7)};
    p.to = color;
    p.bright = bright;
    p.fade = 1.3;
    p.cell = FxCell::Trail;
    p.facing = FxFacing::Segment;
    particles_.push_back(p);
}

void FxSystem::bolt(const FxVec& a, const FxVec& b, double width, double life, double sway, const FxColor& color, double bright, double delay) {
    const FxVec whole = sub(b, a);
    const double reach = length(whole);
    if (reach < 1) return;
    const FxVec side = sideOf(mul(whole, 1 / reach)), lift = cross(mul(whole, 1 / reach), side);
    const int parts = std::clamp(static_cast<int>(reach / 24), 3, 16);
    FxVec from = a;
    for (int i = 1; i <= parts; ++i) {
        const double u = static_cast<double>(i) / parts;
        FxVec to = b;
        if (i < parts) {
            // A un lado y a otro, no al azar puro: así se lee como un rayo y no como un hilo arrugado.
            const double out = (i % 2 ? 1 : -1) * sway * lerp(0.35, 1.0, rng_.unit());
            const double turn = rng_.unit() * 2 * kPi;
            to = add(add(a, mul(whole, u)), add(mul(side, out * std::cos(turn)), mul(lift, out * std::abs(std::sin(turn)))));
        }
        const std::size_t before = particles_.size();
        segment(from, to, width * lerp(1.0, 0.35, u), life, color, bright);
        if (particles_.size() > before) {
            FxParticle& p = particles_.back();
            p.age = -delay;
            p.from = {lerp(color.r, 1, 0.45), lerp(color.g, 1, 0.45), lerp(color.b, 1, 0.45)};  // Más color que la estela de un puño
        }
        from = to;
    }
}

void FxSystem::tick(double dt) {
    if (dt <= 0) return;
    std::size_t kept = 0;
    for (FxParticle& p : particles_) {
        const double before = p.age;
        p.age += dt;
        if (p.age >= p.life) continue;
        const double step = std::min(dt, before < 0 ? std::max(0.0, p.age) : dt);
        if (step > 0 && p.facing != FxFacing::Segment) {
            p.velocity = mul(p.velocity, std::exp(-p.drag * step));
            p.velocity.z -= p.gravity * step;
            p.at = add(p.at, mul(p.velocity, step));
            p.angle += p.spin * step;
            if (p.gravity > 0 && p.at.z < p.floor + 2 && p.velocity.z < 0) {
                // Rebota sin apenas fuerza y se queda rodando.
                p.at.z = p.floor + 2;
                p.velocity = {p.velocity.x * 0.45, p.velocity.y * 0.45, -p.velocity.z * 0.3};
                p.spin *= 0.4;
            }
        }
        particles_[kept++] = p;
    }
    particles_.resize(kept);
}

void FxSystem::layout(const FxVec& camera, std::vector<FxQuad>& out) const {
    out.clear();
    for (const FxBlend pass : {FxBlend::Add, FxBlend::Alpha}) {
        for (const FxParticle& p : particles_) {
            if (p.blend != pass || p.age < 0) continue;
            const double t = std::min(1.0, p.age / p.life);
            const double out3 = 1 - (1 - t) * (1 - t) * (1 - t);  // Se abre deprisa y se frena
            const double half = p.size * lerp(1, p.grow, out3) * 0.5;
            FxQuad q;
            q.cell = static_cast<int>(p.cell);
            q.blend = p.blend;
            q.opacity = p.opacity * std::pow(1 - t, p.fade);
            if (p.blend == FxBlend::Alpha) q.opacity *= std::min(1.0, p.age / 0.04);  // El polvo no aparece de golpe
            q.erosion = lerp(p.erodeFrom, p.erodeTo, t);
            const double tone = std::min(1.0, t * 1.6);
            q.color = {lerp(p.from.r, p.to.r, tone) * p.bright, lerp(p.from.g, p.to.g, tone) * p.bright, lerp(p.from.b, p.to.b, tone) * p.bright};
            const FxVec toCamera = unit(sub(camera, p.at), {0, 0, 1});
            q.center = add(p.at, mul(toCamera, std::min(p.pull, length(sub(camera, p.at)) * 0.5)));

            FxVec x, y;
            double halfX = half;
            const double ca = std::cos(p.angle * kPi / 180), sa = std::sin(p.angle * kPi / 180);
            switch (p.facing) {
            case FxFacing::Segment: {
                const FxVec along = sub(p.end, p.at);
                q.center = mul(add(p.at, p.end), 0.5);
                x = unit(along, {1, 0, 0});
                y = unit(cross(toCamera, x), {0, 0, 1});
                halfX = length(along) * 0.5 * 1.04;  // Solapa un pelo con el siguiente tramo
                break;
            }
            case FxFacing::Velocity:
                x = unit(p.velocity, p.axis);
                y = unit(cross(toCamera, x), sideOf(x));
                // Al frenarse la chispa se encoge.
                halfX = half * lerp(1, p.stretch, std::min(1.0, length(p.velocity) / 450));
                break;
            default: {
                const FxVec normal = p.facing == FxFacing::Camera ? toCamera : (p.facing == FxFacing::Ground ? FxVec{0, 0, 1} : p.axis);
                const FxVec u = sideOf(normal), v = cross(normal, u);
                x = add(mul(u, ca), mul(v, sa));
                y = add(mul(v, ca), mul(u, -sa));
                break;
            }
            }
            q.right = mul(x, halfX);
            q.up = mul(y, half);
            out.push_back(q);
        }
    }
}

} // namespace forge
