#include "forge/BossRig.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = 180.0 / kPi;
constexpr double kUpperArm = 85;
constexpr double kForearm = 82;
constexpr double kThigh = 75;
constexpr double kShin = 60;

double clamp01(double v) { return std::clamp(v, 0.0, 1.0); }
double lerp(double a, double b, double t) { return a + (b - a) * t; }
double smooth(double t) { t = clamp01(t); return t * t * (3 - 2 * t); }
double easeOut(double t) { t = clamp01(t); return 1 - (1 - t) * (1 - t); }
double easeIn(double t) { t = clamp01(t); return t * t; }

// Postura en construcción: el cuerpo primero y las patas después, para que las garras se queden apoyadas.
struct Builder {
    BossPose pose;

    void body(double pitch, double z, double x = 0, double roll = 0, double yaw = 0) {
        pose[RigBone::Body] = {pitch, yaw, roll, x, 0, z, 1};
    }

    // Altura y avance de un punto del cuerpo (solo en el plano de cabeceo; el alabeo y la guiñada son pequeños).
    static void inBody(const BossPose& p, double ox, double oz, double& x, double& z) {
        const RigJoint& rest = bossJoints()[static_cast<std::size_t>(RigBone::Body)];
        const BonePose& b = p[RigBone::Body];
        const double rad = b.pitch / kDeg;
        x = rest.x + b.x + ox * std::cos(rad) - oz * std::sin(rad);
        z = rest.z + b.z + ox * std::sin(rad) + oz * std::cos(rad);
    }

    // Dobla una pata de dos huesos para que su planta quede en (footX, footZ). knee: -1 codo atrás, +1 rodilla delante.
    void plant(RigBone upper, RigBone lower, RigBone foot, double jointX, double jointZ, double upperLength, double lowerLength,
               double parentPitch, double footX, double footZ, double knee) {
        const double dx = footX - jointX, down = jointZ - footZ;
        const double reach = std::clamp(std::hypot(dx, down), std::fabs(upperLength - lowerLength) + 1.0, upperLength + lowerLength - 1.0);
        const double aim = std::atan2(dx, down) * kDeg;
        const double open = std::acos(std::clamp((upperLength * upperLength + reach * reach - lowerLength * lowerLength) / (2 * upperLength * reach), -1.0, 1.0)) * kDeg;
        const double inner = std::acos(std::clamp((upperLength * upperLength + lowerLength * lowerLength - reach * reach) / (2 * upperLength * lowerLength), -1.0, 1.0)) * kDeg;
        pose[upper].pitch = aim + knee * open - parentPitch;
        pose[lower].pitch = -knee * (180 - inner);
        pose[foot].pitch = -(parentPitch + pose[upper].pitch + pose[lower].pitch);  // La planta, plana
    }

    void plantArm(bool right, double footX, double lift = 0) {
        const RigBone arm = right ? RigBone::ArmR : RigBone::ArmL;
        const RigJoint& j = bossJoints()[static_cast<std::size_t>(arm)];
        double x = 0, z = 0;
        inBody(pose, j.x, j.z, x, z);
        plant(arm, right ? RigBone::ForeR : RigBone::ForeL, right ? RigBone::PawR : RigBone::PawL, x, z, kUpperArm, kForearm,
              pose[RigBone::Body].pitch, footX, lift + kBossPawSole, -1);
    }

    void plantLeg(bool right, double footX, double lift = 0) {
        const RigJoint& hips = bossJoints()[static_cast<std::size_t>(RigBone::Hips)];
        const RigBone thigh = right ? RigBone::ThighR : RigBone::ThighL;
        const RigJoint& j = bossJoints()[static_cast<std::size_t>(thigh)];
        double x = 0, z = 0;
        inBody(pose, hips.x + j.x, hips.z + j.z, x, z);
        plant(thigh, right ? RigBone::ShinR : RigBone::ShinL, right ? RigBone::FootR : RigBone::FootL, x, z, kThigh, kShin,
              pose[RigBone::Body].pitch + pose[RigBone::Hips].pitch, footX, lift + kBossFootSole, 1);
    }

    void plantAll(double armX = 55, double legX = -150) {
        plantArm(false, armX);
        plantArm(true, armX + 10);
        plantLeg(false, legX);
        plantLeg(true, legX);
    }

    // Mezcla un brazo ya apoyado con uno en alto. Cabeceo respecto al suelo: 0 cuelga, 90 al frente, 150 sobre la cabeza.
    void raiseArm(bool right, double worldPitch, double elbow, double spread, double weight) {
        BonePose& arm = pose[right ? RigBone::ArmR : RigBone::ArmL];
        BonePose& fore = pose[right ? RigBone::ForeR : RigBone::ForeL];
        arm.pitch = lerp(arm.pitch, worldPitch - pose[RigBone::Body].pitch, weight);
        arm.roll = lerp(arm.roll, (right ? -1 : 1) * spread, weight);
        fore.pitch = lerp(fore.pitch, elbow, weight);
        BonePose& paw = pose[right ? RigBone::PawR : RigBone::PawL];
        paw.pitch = lerp(paw.pitch, -48, weight);  // Garras por delante, algo recogidas
    }

    void shells(double open) {
        pose[RigBone::ShellL].roll = 78 * open;
        pose[RigBone::ShellR].roll = -78 * open;
        pose[RigBone::ShellL].y = -16 * open;
        pose[RigBone::ShellR].y = 16 * open;
    }

    void tail(double lift, double sway) {
        pose[RigBone::Tail1].pitch = -lift;
        pose[RigBone::Tail2].pitch = -lift * 0.6;
        pose[RigBone::Tail3].pitch = -lift * 0.4;
        pose[RigBone::Tail1].yaw = sway;
        pose[RigBone::Tail2].yaw = sway * 1.2;
        pose[RigBone::Tail3].yaw = sway * 1.4;
    }
};

// Marcha: en diagonal al acechar y a saltos (delanteras y traseras por parejas) a la carrera.
void walk(Builder& b, const BossPoseInput& in, double speed) {
    const double run = smooth((speed - 0.55) / 0.35);
    const double stride = lerp(34, 95, run) * std::min(1.0, speed * 3);
    auto foot = [&](double trot, double gallop, double& x, double& lift) {
        const double phase = in.gait + lerp(trot, gallop, run);
        x = std::cos(phase) * stride;
        lift = std::max(0.0, -std::sin(phase)) * stride * 0.45;  // En el aire mientras vuelve adelante
    };
    double x = 0, lift = 0;
    foot(0, 0, x, lift);
    b.plantArm(false, 55 + x, lift);
    foot(kPi, 0.5, x, lift);
    b.plantArm(true, 65 + x, lift);
    foot(kPi, kPi, x, lift);
    b.plantLeg(false, -150 + x, lift);
    foot(0, kPi + 0.5, x, lift);
    b.plantLeg(true, -150 + x, lift);
}

} // namespace

const std::array<RigJoint, kRigBones>& bossJoints() {
    using B = RigBone;
    static const std::array<RigJoint, kRigBones> joints{{
        {B::Root, 0, 0, 0},          // Root
        {B::Root, -20, 0, 160},      // Body
        {B::Body, -105, 0, -18},     // Hips
        {B::Body, 88, 0, 26},        // Neck
        {B::Neck, 38, 0, -16},       // Jaw
        {B::Body, 58, -78, 4},       // ArmL
        {B::ArmL, 0, 0, -85},        // ForeL
        {B::ForeL, 0, -6, -82},      // PawL
        {B::Body, 58, 84, 8},        // ArmR
        {B::ArmR, 0, 0, -85},        // ForeR
        {B::ForeR, 0, 6, -82},       // PawR
        {B::Hips, -8, -52, -6},      // ThighL
        {B::ThighL, 0, 0, -75},      // ShinL
        {B::ShinL, 0, 0, -60},       // FootL
        {B::Hips, -8, 52, -6},       // ThighR
        {B::ThighR, 0, 0, -75},      // ShinR
        {B::ShinR, 0, 0, -60},       // FootR
        {B::Hips, -48, 0, 14},       // Tail1
        {B::Tail1, -62, 0, 0},       // Tail2
        {B::Tail2, -56, 0, 0},       // Tail3
        {B::Body, -8, -6, 62},       // ShellL
        {B::Body, -8, 6, 62},        // ShellR
        {B::Body, -8, 0, 40},        // Core
    }};
    return joints;
}

const std::vector<RigPart>& bossParts() {
    using B = RigBone;
    using S = RigShape;
    using P = RigPaint;
    static const std::vector<RigPart> parts = [] {
        std::vector<RigPart> p = {
            // Tronco: pecho ancho, joroba y vientre hundido.
            {B::Body, S::Sphere, P::Hide, 30, 0, 0, 170, 165, 130},
            {B::Body, S::Sphere, P::Hide, -45, 0, -4, 150, 120, 104},
            {B::Hips, S::Sphere, P::Hide, 0, 0, 0, 120, 124, 100},
            // Hueco del núcleo y costillas a los lados.
            {B::Core, S::Sphere, P::Core, 0, 0, 0, 62, 52, 62},
            {B::ShellL, S::Cube, P::Plate, 0, -30, -10, 130, 62, 20, 0, 0, -32},
            {B::ShellR, S::Cube, P::Plate, 0, 30, -10, 130, 62, 20, 0, 0, 32},
            {B::ShellL, S::Cube, P::Plate, -58, -26, -22, 60, 50, 16, 14, 0, -34},
            {B::ShellR, S::Cube, P::Plate, -58, 26, -22, 60, 50, 16, 14, 0, 34},
            // Cristales de la anomalía, más y mayores en el lado derecho, el deformado.
            {B::ShellR, S::Cone, P::Crystal, 34, 44, 22, 26, 26, 84, 18, 0, 30},
            {B::ShellR, S::Cone, P::Crystal, -6, 50, 24, 34, 34, 118, -6, 0, 36},
            {B::ShellR, S::Cone, P::Crystal, -44, 40, 14, 24, 24, 78, -26, 0, 28},
            {B::ShellL, S::Cone, P::Crystal, 14, -40, 16, 20, 20, 58, 8, 0, -30},
            {B::ShellL, S::Cone, P::Crystal, -34, -36, 12, 24, 24, 70, -20, 0, -26},
            {B::Hips, S::Cone, P::Crystal, -20, 14, 58, 18, 18, 52, -30, 0, 12},
            // Cuello, cráneo, hocico, cuernos y ojos.
            {B::Neck, S::Sphere, P::Hide, 8, 0, -6, 92, 82, 78},
            {B::Neck, S::Cube, P::Plate, 44, 0, 14, 84, 58, 30, -12, 0, 0},
            {B::Neck, S::Cube, P::Hide, 62, 0, -6, 62, 44, 24, -6, 0, 0},
            {B::Neck, S::Cone, P::Claw, 22, -34, 40, 18, 18, 74, 38, 0, -34},
            {B::Neck, S::Cone, P::Crystal, 20, 36, 46, 24, 24, 96, 34, 0, 38},
            {B::Neck, S::Sphere, P::Eye, 66, -27, 14, 11, 9, 9},
            {B::Neck, S::Sphere, P::Eye, 66, 27, 14, 14, 9, 12},
            {B::Neck, S::Sphere, P::Eye, 54, 31, 22, 9, 7, 8},
            {B::Jaw, S::Cube, P::Hide, 26, 0, -10, 66, 38, 14, 4, 0, 0},
            // Cola con púa.
            {B::Tail1, S::Cube, P::Hide, -28, 0, 0, 74, 34, 32},
            {B::Tail2, S::Cube, P::Hide, -28, 0, 0, 66, 24, 22},
            {B::Tail3, S::Cone, P::Crystal, -34, 0, 0, 22, 22, 78, 90, 0, 0},
        };
        for (const double side : {-1.0, 1.0}) {
            const bool right = side > 0;
            const double big = right ? 1.3 : 1.0;  // El brazo derecho está hinchado por la anomalía
            const B arm = right ? B::ArmR : B::ArmL, fore = right ? B::ForeR : B::ForeL, paw = right ? B::PawR : B::PawL;
            p.push_back({arm, S::Sphere, P::Hide, 0, side * 6, -4, 74 * big, 62 * big, 74 * big});
            p.push_back({arm, S::Cylinder, P::Hide, 0, side * 6, -44, 40 * big, 40 * big, 90});
            p.push_back({arm, S::Cube, P::Plate, 6, side * 26 * big, -6, 56 * big, 16, 60 * big, 0, 0, side * 14});
            p.push_back({fore, S::Sphere, P::Hide, 0, side * 6, 0, 46 * big, 46 * big, 46 * big});
            p.push_back({fore, S::Cylinder, P::Hide, 0, side * 6, -40, 46 * big, 46 * big, 78});
            p.push_back({paw, S::Sphere, P::Hide, 0, 0, 0, 44 * big, 48 * big, 34});
            p.push_back({paw, S::Cube, P::Hide, 14, 0, -4, 62 * big, 54 * big, 20});
            for (int claw = -1; claw <= 1; ++claw) {
                p.push_back({paw, S::Cone, right && claw == 0 ? P::Crystal : P::Claw, 58 * (right ? 1.18 : 1.0), claw * 19 * big, -5, 14 * big, 14 * big, 46 * big, -98, claw * 10.0, 0});
            }
            if (right) {
                p.push_back({fore, S::Cone, P::Crystal, -22, 14, -14, 18, 18, 64, -38, 0, 24});
                p.push_back({fore, S::Cone, P::Crystal, -20, 20, -44, 14, 14, 44, -52, 0, 20});
            }
            for (int tooth = 0; tooth < 3; ++tooth) {
                p.push_back({B::Jaw, S::Cone, P::Claw, 22.0 + 14 * tooth, side * 15, 4, 7, 7, 18, 0, 0, 0});
                p.push_back({B::Neck, S::Cone, P::Claw, 56.0 + 14 * tooth, side * 17, -22, 7, 7, 20, 180, 0, 0});
            }
            const B thigh = right ? B::ThighR : B::ThighL, shin = right ? B::ShinR : B::ShinL, foot = right ? B::FootR : B::FootL;
            p.push_back({thigh, S::Sphere, P::Hide, 0, 0, -18, 72, 48, 84});
            p.push_back({thigh, S::Cylinder, P::Hide, 0, 0, -46, 36, 34, 62});
            p.push_back({shin, S::Cylinder, P::Hide, 0, 0, -28, 28, 28, 64});
            p.push_back({foot, S::Cube, P::Hide, 14, 0, -4, 58, 36, 20});
        }
        return p;
    }();
    return parts;
}

BossPose bossPose(const BossPoseInput& in) {
    Builder b;
    BossPose& pose = b.pose;
    const double breath = std::sin(in.time * 2.0);
    const double share = clamp01(in.modeTime / std::max(0.05, in.modeLength));
    const double t = in.telegraph;
    pose[RigBone::Core].scale = 1.0 + 0.05 * std::sin(in.time * 5.0);
    b.tail(8 + 3 * breath, 10 * std::sin(in.time * 1.4));

    switch (in.mode) {
        case BossMode::Asleep:
            // Encogida: el pecho en el suelo y la cabeza entre las garras.
            b.body(-4, -82 + 3 * std::sin(in.time * 1.2));
            pose[RigBone::Neck].pitch = -22;
            b.plantAll(110, -120);
            b.tail(-2, 34);
            pose.glow = 0.35 + 0.15 * std::sin(in.time * 1.2);
            break;

        case BossMode::Roar: {
            // Se levanta sobre las patas traseras, abre los brazos y ruge; al final vuelve al suelo.
            const double up = smooth(share / 0.25) * (1 - smooth((share - 0.8) / 0.2));
            const double shake = up * std::sin(in.time * 42.0);
            b.body(38 * up + shake * 0.8, 26 * up, -14 * up);
            b.plantAll();
            b.raiseArm(false, 62, 38, 38, up);
            b.raiseArm(true, 66, 42, 42, up);
            pose[RigBone::Neck].pitch = 14 * up + shake * 1.5;
            pose[RigBone::Neck].yaw = 10 * up * std::sin(in.time * 5.0);
            pose[RigBone::Jaw].pitch = -42 * up;
            b.shells(0.25 * up);
            pose.glow = 1 + 3 * up;
            break;
        }

        case BossMode::Stalk: {
            const double run = smooth((in.speed - 0.55) / 0.35);
            const double bob = std::fabs(std::sin(in.gait)) * lerp(4, 16, run) * std::min(1.0, in.speed * 3);
            b.body(run * 7 * std::sin(in.gait), -8 + 3 * breath + bob);
            walk(b, in, in.speed);
            pose[RigBone::Neck].pitch = -8 + 3 * breath;
            pose[RigBone::Neck].yaw = 9 * std::sin(in.time * 1.1) * (1 - run);
            pose[RigBone::Jaw].pitch = -6 - 4 * breath;
            break;
        }

        case BossMode::Telegraph:
            switch (in.attack) {
                case BossAttack::Lunge: {
                    // Se agacha echándose atrás, baja la cabeza y escarba con la garra derecha.
                    const double k = easeOut(t / 0.45);
                    b.body(-9 * k, -34 * k, -42 * k);
                    b.plantAll(55 + 20 * k, -150);
                    const double scrape = std::sin(in.modeTime * 13.0);
                    b.plantArm(true, 65 + 38 * k * scrape, 16 * k * std::max(0.0, std::cos(in.modeTime * 13.0)));
                    pose[RigBone::Neck].pitch = -14 * k;
                    pose[RigBone::Jaw].pitch = -12 * k;
                    b.tail(26 * k, 6 * scrape);
                    pose.glow = 1 + t;
                    break;
                }
                case BossAttack::Slam: {
                    // Erguida con los dos puños sobre la cabeza; en el último tramo caen al suelo.
                    const double up = easeOut(t / 0.6) * (1 - easeIn((t - 0.86) / 0.14));
                    b.body(46 * up - 6 * (1 - up) * smooth(t), 34 * up - 12 * smooth((t - 0.86) / 0.14), -20 * up);
                    b.plantAll(95, -140);
                    b.raiseArm(false, 158, 26, 8, up);
                    b.raiseArm(true, 162, 26, 8, up);
                    pose[RigBone::Neck].pitch = -16 * up;
                    pose[RigBone::Jaw].pitch = -22 * up;
                    pose.glow = 1 + 2 * t;
                    break;
                }
                case BossAttack::Summon: {
                    // Clava las garras, hunde el pecho y el caparazón empieza a separarse.
                    const double k = smooth(t);
                    b.body(-12 * k, -40 * k);
                    b.plantAll(105, -140);
                    pose[RigBone::Neck].pitch = lerp(0, 24, k) + 3 * std::sin(in.time * 30.0) * k;
                    pose[RigBone::Jaw].pitch = -38 * k;
                    b.shells(0.45 * k * k);
                    pose.glow = 1 + 3 * k;
                    break;
                }
                case BossAttack::Leap: {
                    // Se encoge sobre las cuatro patas como un muelle.
                    const double k = easeOut(t / 0.6);
                    b.body(12 * k, -62 * k, -34 * k);
                    b.plantAll(70, -120);
                    pose[RigBone::Neck].pitch = 6 * k;
                    pose[RigBone::Jaw].pitch = -10 * k;
                    b.tail(30 * k, 0);
                    pose.glow = 1 + 2 * t;
                    break;
                }
                default: {
                    // Zarpazo: alza la garra que toca (derecha e izquierda por turnos; la hinchada da los imparables)
                    // y en el último tramo la baja de golpe hasta el contacto.
                    const bool right = in.strikeKind == 'I' || in.strikeIndex % 2 == 0;
                    const double swing = easeIn((t - 0.8) / 0.2);
                    const double up = easeOut(t / 0.55);
                    const double high = in.strikeKind == 'I' ? 165 : 138;
                    b.body((in.strikeKind == 'I' ? 26 : 15) * up * (1 - swing) - 7 * swing, -4 - 8 * swing, 18 * swing, 0, (right ? 14 : -14) * up * (1 - 1.8 * swing));
                    b.plantAll();
                    const double weight = std::max(up, swing);
                    b.raiseArm(right, lerp(high, 74, swing), lerp(48, 8, swing), lerp(30, -16, swing), weight);
                    pose[RigBone::Neck].pitch = -6 * up;
                    pose[RigBone::Jaw].pitch = -16 * up;
                    pose.glow = in.strikeKind == 'I' ? 1 + 2.5 * t : 1;
                    break;
                }
            }
            break;

        case BossMode::Follow: {
            const double back = smooth(in.modeTime / 0.3);
            if (in.attack == BossAttack::Slam) {
                b.body(-10 * (1 - back), -26 * (1 - back) - 4);
                b.plantAll(lerp(105, 60, back), -145);
                pose[RigBone::Neck].pitch = -10;
                pose.glow = 1 + 3 * (1 - back);
                break;
            }
            // El zarpazo pasa de largo y la garra vuelve al suelo.
            const bool right = in.strikeKind == 'I' || (in.strikeIndex + 1) % 2 == 0;
            b.body(-7 * (1 - back), -10, 18 * (1 - back), 0, (right ? -14 : 14) * (1 - back));
            b.plantAll();
            b.raiseArm(right, lerp(52, 34, back), 6, lerp(-30, -6, back), 1 - back);
            pose[RigBone::Neck].pitch = -8;
            pose[RigBone::Jaw].pitch = -10;
            break;
        }

        case BossMode::Lunge: {
            BossPoseInput gallop = in;
            b.body(-6 + 9 * std::sin(in.gait), -26 + 14 * std::fabs(std::sin(in.gait)), 12);
            walk(b, gallop, 1.0);
            pose[RigBone::Neck].pitch = -12;
            pose[RigBone::Jaw].pitch = -24;
            b.tail(18, 0);
            pose.glow = 2;
            break;
        }

        case BossMode::Leaping: {
            // Sube estirada, y al caer lleva los brazos por delante.
            const double fall = smooth((share - 0.45) / 0.55);
            b.body(lerp(30, -26, fall), 0);
            b.plantLeg(false, lerp(-205, -110, fall), 26);
            b.plantLeg(true, lerp(-215, -110, fall), 26);
            b.raiseArm(false, lerp(120, 70, fall), lerp(40, 10, fall), 14, 1);
            b.raiseArm(true, lerp(126, 72, fall), lerp(40, 10, fall), 14, 1);
            pose[RigBone::Neck].pitch = lerp(4, 16, fall);
            pose[RigBone::Jaw].pitch = -30;
            b.tail(lerp(-10, 34, fall), 0);
            pose.glow = 3;
            break;
        }

        case BossMode::Stuck: {
            // Con las garras hundidas en el suelo, tira para soltarse; al final lo consigue.
            const double freed = smooth((share - 0.8) / 0.2);
            const double pull = std::sin(in.modeTime * 9.0) * (1 - freed);
            b.body(lerp(-15, 0, freed) + 3 * pull, lerp(-44, -6, freed) + 5 * pull, -6 * pull);
            b.plantAll(lerp(118, 60, freed), -140);
            pose[RigBone::PawL].z = pose[RigBone::PawR].z = -10 * (1 - freed);
            pose[RigBone::PawL].pitch -= 30 * (1 - freed);
            pose[RigBone::PawR].pitch -= 30 * (1 - freed);
            pose[RigBone::Neck].pitch = -14 * (1 - freed) + 5 * pull;
            pose[RigBone::Neck].roll = 9 * pull;
            pose[RigBone::Jaw].pitch = -10 - 6 * pull;
            pose.glow = 0.7;
            break;
        }

        case BossMode::Exposed: {
            // El caparazón abierto y el núcleo fuera, latiendo deprisa.
            const double open = smooth(share / 0.12) * (1 - smooth((share - 0.88) / 0.12));
            b.body(-12, -46 + 2 * breath);
            b.plantAll(105, -140);
            b.shells(open);
            pose[RigBone::Core].z = 44 * open;
            pose[RigBone::Core].scale = 1 + open * (0.45 + 0.14 * std::sin(in.time * 11.0));
            pose[RigBone::Neck].pitch = -24;
            pose[RigBone::Neck].yaw = 7 * std::sin(in.time * 3.0);
            pose[RigBone::Jaw].pitch = -16;
            pose.glow = 1 + 5 * open;
            break;
        }

        case BossMode::Stunned: {
            const double hit = 1 - smooth(share);
            b.body(17 * hit, -6, -30 * hit, 0, 10 * hit);
            b.plantAll(40, -160);
            b.raiseArm(true, 118, 60, 44, hit);
            pose[RigBone::Neck].pitch = 18 * hit;
            pose[RigBone::Neck].yaw = 24 * hit * std::cos(in.modeTime * 8.0);
            pose[RigBone::Jaw].pitch = -14;
            break;
        }

        case BossMode::Broken: {
            // Se desploma de pecho, con el caparazón entreabierto.
            const double k = easeOut(in.modeTime / 0.35);
            b.body(-13 * k, -78 * k + 3 * breath, 0, 5 * k);
            b.plantAll(lerp(55, 128, k), -130);
            pose[RigBone::Neck].pitch = -20 * k;
            pose[RigBone::Neck].roll = 14 * k;
            pose[RigBone::Jaw].pitch = -20 * k;
            b.shells(0.4 * k);
            b.tail(-6, 26);
            pose.glow = 1.5;
            break;
        }

        case BossMode::Dead: {
            // Un último espasmo hacia arriba y cae de lado; el núcleo se apaga.
            const double rise = smooth(in.modeTime / 0.5) * (1 - smooth((in.modeTime - 0.5) / 0.5));
            const double fall = easeIn((in.modeTime - 0.5) / 0.9);
            b.body(26 * rise - 6 * fall, 12 * rise - 40 * fall);
            b.plantAll(60, -145);
            b.raiseArm(false, 40, 20, 10, fall);
            b.raiseArm(true, 62, 30, 6, fall);
            pose[RigBone::Root].roll = 78 * fall;
            pose[RigBone::Root].z = 40 * fall;
            pose[RigBone::Neck].pitch = 20 * rise - 16 * fall;
            pose[RigBone::Jaw].pitch = -34 * std::max(rise, fall * 0.6);
            b.shells(0.7 * fall);
            pose[RigBone::Core].scale = 1 - 0.6 * smooth((in.modeTime - 1.0) / 1.5);
            pose.glow = 4 * rise + (1 - smooth((in.modeTime - 1.0) / 1.5));
            break;
        }
    }
    return pose;
}

BossPose blendPose(const BossPose& a, const BossPose& b, double alpha) {
    const double t = clamp01(alpha);
    BossPose out;
    for (std::size_t i = 0; i < kRigBones; ++i) {
        const BonePose& p = a.bones[i];
        const BonePose& q = b.bones[i];
        out.bones[i] = {lerp(p.pitch, q.pitch, t), lerp(p.yaw, q.yaw, t), lerp(p.roll, q.roll, t),
                        lerp(p.x, q.x, t), lerp(p.y, q.y, t), lerp(p.z, q.z, t), lerp(p.scale, q.scale, t)};
    }
    out.glow = lerp(a.glow, b.glow, t);
    return out;
}

RigPoint rigToBody(const BossPose& pose, RigBone bone, const RigPoint& local) {
    RigPoint v = local;
    for (RigBone at = bone;; at = bossJoints()[static_cast<std::size_t>(at)].parent) {
        const RigJoint& joint = bossJoints()[static_cast<std::size_t>(at)];
        const BonePose& b = pose[at];
        const double sp = std::sin(b.pitch / kDeg), cp = std::cos(b.pitch / kDeg);
        const double sy = std::sin(b.yaw / kDeg), cy = std::cos(b.yaw / kDeg);
        const double sr = std::sin(b.roll / kDeg), cr = std::cos(b.roll / kDeg);
        const double x = v.x * b.scale, y = v.y * b.scale, z = v.z * b.scale;
        // Ejes de FRotationMatrix de Unreal.
        v.x = x * cp * cy + y * (sr * sp * cy - cr * sy) - z * (cr * sp * cy + sr * sy) + joint.x + b.x;
        v.y = x * cp * sy + y * (sr * sp * sy + cr * cy) + z * (cy * sr - cr * sp * sy) + joint.y + b.y;
        v.z = x * sp - y * sr * cp + z * cr * cp + joint.z + b.z;
        if (at == RigBone::Root) return v;
    }
}

} // namespace forge
