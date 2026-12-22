// Vuelca posturas de la bestia de la anomalía para dibujarlas fuera del motor (Tools/Editor/preview_boss.py).
//   forge_boss            una línea por pieza: postura forma pintura brillo y 12 números (origen y ejes por tamaño)
//   forge_boss --combate  simula combates con un jugador medio y resume cuánto duran
#include "forge/BossRig.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

using namespace forge;

namespace {

struct Shot {
    std::string name;
    BossPoseInput in;
};

BossPoseInput make(BossMode mode, BossAttack attack, double telegraph, double modeTime, double length = 1, int strike = 0, char kind = 'N') {
    BossPoseInput in;
    in.mode = mode;
    in.attack = attack;
    in.telegraph = telegraph;
    in.modeTime = modeTime;
    in.modeLength = length;
    in.strikeIndex = strike;
    in.strikeKind = kind;
    in.time = 0.4 + modeTime;
    return in;
}

void dump(const Shot& shot) {
    const BossPose pose = bossPose(shot.in);
    for (const RigPart& part : bossParts()) {
        // El giro propio de la pieza se aplica como un hueso más, con la misma cuenta.
        auto corner = [&](double x, double y, double z) {
            const double d = 3.14159265358979323846 / 180.0;
            const double sp = std::sin(part.pitch * d), cp = std::cos(part.pitch * d), sy = std::sin(part.yaw * d), cy = std::cos(part.yaw * d);
            const double sr = std::sin(part.roll * d), cr = std::cos(part.roll * d);
            return rigToBody(pose, part.bone, {
                x * cp * cy + y * (sr * sp * cy - cr * sy) - z * (cr * sp * cy + sr * sy) + part.x,
                x * cp * sy + y * (sr * sp * sy + cr * cy) + z * (cy * sr - cr * sp * sy) + part.y,
                x * sp - y * sr * cp + z * cr * cp + part.z});
        };
        std::cout << shot.name << ' ' << static_cast<int>(part.shape) << ' ' << static_cast<int>(part.paint) << ' ' << pose.glow;
        const RigPoint o = corner(0, 0, 0);
        std::cout << ' ' << o.x << ' ' << o.y << ' ' << o.z;
        for (const RigPoint& a : {corner(part.sx / 2, 0, 0), corner(0, part.sy / 2, 0), corner(0, 0, part.sz / 2)}) {
            std::cout << ' ' << a.x - o.x << ' ' << a.y - o.y << ' ' << a.z - o.z;
        }
        std::cout << '\n';
    }
}

void fights() {
    // Jugador medio: golpea en las ventanas y, a ratos, mientras acecha; las larvas le quitan parte del tiempo.
    for (const double damage : {35.0, 45.0, 60.0}) {
        double total = 0, breaks = 0, shortest = 1e9, longest = 0;
        const int runs = 200;
        for (int i = 0; i < runs; ++i) {
            BossBrain boss({}, static_cast<std::uint64_t>(i) + 1);
            Random rng(static_cast<std::uint64_t>(i) + 777);
            BossPerception p;
            p.engaged = true;
            p.distance = 220;
            double t = 0, nextHit = 0;
            while (boss.alive() && t < 1800) {
                boss.tick(1.0 / 30, p, true);
                t += 1.0 / 30;
                const BossMode m = boss.mode();
                const bool window = m == BossMode::Stuck || m == BossMode::Exposed || m == BossMode::Stunned || m == BossMode::Broken;
                if (!boss.canBeHurt() || t < nextHit) continue;
                nextHit = t + 0.5;
                if (!rng.chance(window ? 0.8 : (m == BossMode::Stalk ? 0.45 : 0.15))) continue;
                const bool finisher = boss.breakMeter().vulnerable();
                const double extra = finisher ? 1.5 * 1.4 : (boss.weakPointExposed() ? 1.5 : 1.0);
                if (boss.receiveHit(damage * extra, 20, finisher).brokeGuard) ++breaks;
            }
            total += t;
            shortest = std::min(shortest, t);
            longest = std::max(longest, t);
        }
        std::cout << "Golpe medio de " << damage << ": " << total / runs / 60 << " min de media (" << shortest / 60 << " a " << longest / 60
                  << "), " << breaks / runs << " rupturas\n";
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--combate") == 0) {
        fights();
        return 0;
    }
    using M = BossMode;
    using A = BossAttack;
    std::vector<Shot> shots = {
        {"dormida", make(M::Asleep, A::None, 0, 0)},
        {"acecha", make(M::Stalk, A::None, 0, 0)},
        {"ruge", make(M::Roar, A::None, 0, 0.9, 1.8)},
        {"zarpazo_aviso", make(M::Telegraph, A::Claws, 0.7, 0.6)},
        {"zarpazo_contacto", make(M::Telegraph, A::Claws, 1.0, 0.85)},
        {"imparable_aviso", make(M::Telegraph, A::Mixed, 0.75, 0.8, 1, 1, 'I')},
        {"embestida_aviso", make(M::Telegraph, A::Lunge, 0.8, 0.9)},
        {"embestida", make(M::Lunge, A::Lunge, 0, 0.4)},
        {"clavada", make(M::Stuck, A::Lunge, 0, 0.7, 2.0)},
        {"suelo_aviso", make(M::Telegraph, A::Slam, 0.8, 0.95)},
        {"suelo_golpe", make(M::Follow, A::Slam, 0, 0.0)},
        {"invoca", make(M::Telegraph, A::Summon, 0.95, 1.1)},
        {"nucleo_expuesto", make(M::Exposed, A::Summon, 0, 1.5, 3.0)},
        {"salto_aviso", make(M::Telegraph, A::Leap, 0.9, 0.9)},
        {"salto_sube", make(M::Leaping, A::Leap, 0, 0.25, 0.8)},
        {"salto_cae", make(M::Leaping, A::Leap, 0, 0.75, 0.8)},
        {"parry", make(M::Stunned, A::None, 0, 0.15, 1.0)},
        {"ruptura", make(M::Broken, A::None, 0, 1.0, 3.5)},
        {"muerta", make(M::Dead, A::None, 0, 1.6)},
    };
    shots[1].in.speed = 0.35;
    shots[1].in.gait = 0.6;
    shots[7].in.gait = 0.5;
    for (const Shot& s : shots) dump(s);
    return 0;
}
