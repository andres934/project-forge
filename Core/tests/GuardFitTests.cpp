#include "Test.h"

#include "forge/GuardFit.h"

#include <cmath>
#include <cstdio>

using namespace forge;

namespace {
double gap(const RigPoint& a, const RigPoint& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
// La postura de bloqueo (flow_anims.py) vista desde la cabeza.
const GuardArm kLeft{{4.7, 18.7, 144.5}, {27.3, 15.5, 160.4}, {8.6, 12.0, 179.9}, {2.1, 10.7, 186.8}};
const GuardArm kRight{{-3.2, -18.7, 143.9}, {20.6, -12.5, 156.9}, {5.3, -4.2, 177.8}, {-0.1, -1.3, 185.2}};
// Cuerpo endurecido: antebrazos cruzados delante de la cara.
const GuardArm kCrossLeft{{4.4, 18.8, 145.2}, {23.4, 9.8, 163.3}, {27.2, -10.5, 181.1}, {28.5, -17.6, 187.4}};
const GuardArm kCrossRight{{0.4, -19.1, 144.9}, {18.6, -6.1, 161.4}, {25.7, 13.5, 178.9}, {28.2, 20.3, 185.1}};
const HeadShape kHeads[] = {bareHeadShape(), headShape(ArmourStyle::Light), headShape(ArmourStyle::Medium), headShape(ArmourStyle::Heavy)};
} // namespace

TEST_CASE("Guardia: el volumen del casco sale de su malla y cubre la cabeza") {
    for (const HeadShape& head : kHeads) {
        for (int i = 0; i < 24; ++i) {
            const double angle = i * 0.2618;
            CHECK(head.at(168, angle) >= kHeads[0].at(168, angle) && head.at(168, angle) < 20);
        }
        CHECK(head.at(200, 0) == 0 && head.at(120, 0) == 0);
    }
    for (int i = 1; i < 4; ++i) CHECK(kHeads[i].at(170, 1.57) > kHeads[0].at(170, 1.57) + 1);
    CHECK(kHeads[3].at(164, 0) > kHeads[2].at(164, 0));  // La visera de placas sale más que la cara descubierta
}

TEST_CASE("Guardia: los brazos se apartan de cualquier casco sin cambiar de largo") {
    const GuardFitConfig cfg;
    for (const HeadShape& head : kHeads) {
        for (const auto& [arm, left] : {std::pair{kLeft, true}, std::pair{kRight, false}, std::pair{kCrossLeft, true}, std::pair{kCrossRight, false}}) {
            const GuardArm fit = fitGuard(head, arm, left, cfg);
            CHECK(guardClearance(head, fit, cfg) > cfg.gap - 0.1);
            CHECK(gap(fit.wrist, arm.wrist) < cfg.maxMove - 1);
            CHECK(std::abs(gap(fit.elbow, fit.shoulder) - gap(arm.elbow, arm.shoulder)) < 0.05);
            CHECK(std::abs(gap(fit.wrist, fit.elbow) - gap(arm.wrist, arm.elbow)) < 0.05);
            CHECK(std::abs(gap(fit.knuckles, fit.wrist) - gap(arm.knuckles, arm.wrist)) < 0.05);
        }
    }
    CHECK(guardClearance(kHeads[2], kRight) < -5);  // Sin ajustar, el puño atraviesa el yelmo
}

TEST_CASE("Guardia: cruzados en X, los antebrazos no se atraviesan ni tocan el casco") {
    const GuardFitConfig cfg;
    const GuardPair crossed{kCrossLeft, kCrossRight}, normal{kLeft, kRight};
    CHECK(armGap(crossed.left, crossed.right) < 5);
    for (const HeadShape& head : kHeads) {
        const GuardPair fit = fitGuards(head, crossed, cfg);
        CHECK(armGap(fit.left, fit.right) > 2 * cfg.cross - 0.1);
        CHECK(guardClearance(head, fit.left, cfg) > cfg.gap - 0.1 && guardClearance(head, fit.right, cfg) > cfg.gap - 0.1);
        CHECK(fit.left.wrist.y < fit.right.wrist.y);  // Siguen en X
        // La guardia normal no cambia por mirar los dos brazos a la vez.
        CHECK(gap(fitGuards(head, normal, cfg).right.wrist, fitGuard(head, kRight, false, cfg).wrist) == 0);
        // Con la postura ya puesta, moverse un poco no la hace temblar.
        GuardPair before = fit;
        for (int i = 99; i >= 80; --i) {
            const auto mix = [&](const GuardArm& a, const GuardArm& b) {
                const auto at = [&](const RigPoint& p, const RigPoint& q) { const double t = i / 100.0; return RigPoint{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + (q.z - p.z) * t}; };
                return GuardArm{at(a.shoulder, b.shoulder), at(a.elbow, b.elbow), at(a.wrist, b.wrist), at(a.knuckles, b.knuckles)};
            };
            const GuardPair now = fitGuards(head, {mix(kLeft, kCrossLeft), mix(kRight, kCrossRight)}, cfg);
            CHECK(gap(now.left.wrist, before.left.wrist) < 1 && gap(now.right.wrist, before.right.wrist) < 1);
            before = now;
        }
    }
}

TEST_CASE("Guardia: la X queda en espejo con cualquier armadura") {
    // Con los hombros de frente, como en la animación.
    GuardPair arms{kCrossLeft, kCrossRight};
    for (const auto& [arm, side] : {std::pair{&arms.left, 1.0}, std::pair{&arms.right, -1.0}}) {
        const RigPoint to{2.4, side * 19, 145}, by{to.x - arm->shoulder.x, to.y - arm->shoulder.y, to.z - arm->shoulder.z};
        for (RigPoint* p : {&arm->shoulder, &arm->elbow, &arm->wrist, &arm->knuckles}) p->x += by.x, p->y += by.y, p->z += by.z;
    }
    CHECK(armThickness(ArmourStyle::Medium) < 5.5 && armThickness(ArmourStyle::Light) > 6 && armThickness(ArmourStyle::Heavy) > 6);
    const std::pair<HeadShape, double> worn[] = {{kHeads[0], 0}, {kHeads[1], armThickness(ArmourStyle::Light)}, {kHeads[2], armThickness(ArmourStyle::Medium)}, {kHeads[3], armThickness(ArmourStyle::Heavy)}};
    for (const auto& [head, bracer] : worn) {
        GuardFitConfig cfg;
        cfg.bracer = bracer;
        const GuardPair fit = fitGuards(head, arms, cfg);
        // Vistos de frente: codos a la misma altura y separación, y antebrazos con la misma inclinación.
        CHECK(std::abs(fit.left.elbow.y + fit.right.elbow.y) < 0.5 && std::abs(fit.left.elbow.z - fit.right.elbow.z) < 0.5);
        CHECK(std::abs(fit.left.wrist.y + fit.right.wrist.y) < 2.5 && std::abs(fit.left.wrist.z - fit.right.wrist.z) < 2.5);
        const auto slope = [](const GuardArm& a) { return (a.wrist.z - a.elbow.z) / std::abs(a.wrist.y - a.elbow.y); };
        CHECK(std::abs(slope(fit.left) - slope(fit.right)) < 0.05);
        CHECK(fit.left.wrist.y < 0 && fit.right.wrist.y > 0 && fit.left.wrist.x > fit.right.wrist.x + 8);
        CHECK(armGap(fit.left, fit.right) > 2 * cfg.cross - 0.1 && guardClearance(head, fit.left, cfg) > 0.5 && guardClearance(head, fit.right, cfg) > 0.5);
    }
}

TEST_CASE("Guardia: el pulgar del brazo de atrás tampoco toca el casco") {
    for (const HeadShape& head : kHeads) {
        const GuardFitConfig cfg;
        GuardPair arms{kCrossLeft, kCrossRight};
        const GuardPair without = fitGuards(head, arms, cfg);
        // Con la palma hacia la cara, el pulgar sale del puño hacia el casco.
        for (GuardArm* arm : {&arms.left, &arms.right}) arm->thumb = {arm->knuckles.x - 9, arm->knuckles.y, arm->knuckles.z};
        const GuardPair fit = fitGuards(head, arms, cfg);
        CHECK(guardClearance(head, fit.left, cfg) > cfg.gap - 0.1 && guardClearance(head, fit.right, cfg) > cfg.gap - 0.1);
        CHECK(fit.right.wrist.x > without.right.wrist.x + 0.5);
        // Va con la mano: ni se estira ni se queda atrás.
        CHECK(std::abs(gap(fit.right.thumb, fit.right.wrist) - gap(arms.right.thumb, arms.right.wrist)) < 0.05);
        CHECK(std::abs(gap(fit.right.thumb, fit.right.knuckles) - 9) < 0.05);
        CHECK(armGap(fit.left, fit.right) > 2 * cfg.cross - 0.1);
    }
}

TEST_CASE("Guardia: se aparta lo justo, más cuanto más ocupa el casco, y sin saltos") {
    const auto shift = [](const HeadShape& head) { return gap(fitGuard(head, kRight, false).wrist, kRight.wrist); };
    CHECK(shift(kHeads[0]) > 3);
    for (int i = 1; i < 4; ++i) CHECK(shift(kHeads[i]) > shift(kHeads[0]) + 1);
    GuardArm away = kRight;
    away.wrist.y -= 30, away.knuckles.y -= 30, away.elbow.y -= 30, away.shoulder.y -= 30;
    CHECK(gap(fitGuard(kHeads[3], away, false).wrist, away.wrist) == 0);
    // La postura se mueve un poco cada fotograma: el ajuste no puede temblar.
    for (const HeadShape& head : kHeads) {
        GuardArm before = fitGuard(head, kRight, false);
        for (int i = 1; i <= 60; ++i) {
            GuardArm now = kRight;
            for (RigPoint* p : {&now.elbow, &now.wrist, &now.knuckles}) p->y -= 0.1 * i, p->x += 0.05 * i;
            const GuardArm fit = fitGuard(head, now, false);
            CHECK(gap(fit.wrist, before.wrist) < 1.0);
            before = fit;
        }
    }
}
