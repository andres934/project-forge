#include "forge/Dodge.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDiagonal = 0.7071067811865476;

double size(Flat v) { return std::hypot(v.x, v.y); }
Flat unit(Flat v, Flat fallback) {
    const double l = size(v);
    return l > 1e-6 ? Flat{v.x / l, v.y / l} : fallback;
}
Flat turned(Flat v, double a) {
    const double c = std::cos(a), s = std::sin(a);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
double angleOf(Flat v) { return std::atan2(v.y, v.x); }
double shortest(double a) { return std::remainder(a, 2 * kPi); }
double smooth(double u) {
    u = std::clamp(u, 0.0, 1.0);
    return u * u * (3 - 2 * u);
}

SlideSide sideOf(double ahead, double right) {
    if (std::abs(ahead) >= std::abs(right)) return ahead >= 0 ? SlideSide::Forward : SlideSide::Back;
    return right < 0 ? SlideSide::Left : SlideSide::Right;
}

} // namespace

DodgePath DodgePath::straight(Flat want, double distance, double facing, const DodgeConfig& cfg) {
    DodgePath p;
    p.cfg_ = cfg;
    p.facing_ = facing;
    p.direction_ = unit(want, turned({-1, 0}, facing));
    p.length_ = std::max(0.0, distance);
    const Flat local = turned(p.direction_, -facing);
    p.side_ = sideOf(local.x, local.y);
    return p;
}

DodgePath DodgePath::locked(Flat want, double distance, Flat target, double bodies, double hint, const DodgeConfig& cfg) {
    const double d = size(target);
    if (d < 1) return straight(want, distance, 0, cfg);
    const Flat ahead{target.x / d, target.y / d};
    DodgePath p = straight(want, distance, angleOf(ahead), cfg);
    p.target_ = target;
    p.watch_ = true;
    const double along = p.direction_.x * ahead.x + p.direction_.y * ahead.y;
    const double right = ahead.x * p.direction_.y - ahead.y * p.direction_.x;
    const double gap = std::max(0.0, bodies) + cfg.passGap;

    if (std::abs(along) < kDiagonal) {
        const double sign = right < 0 ? -1 : 1;
        const double close = std::max(cfg.nearEnd, gap);
        p.shape_ = Shape::Orbit;
        p.side_ = sign < 0 ? SlideSide::Left : SlideSide::Right;
        p.from_ = d;
        // En diagonal se acerca o se aleja mientras rodea, pero nunca hasta tocarlo ni más cerca que el alcance.
        p.to_ = std::max(d - along * p.length_ * 0.6, close);
        p.angle_ = sign * std::min(cfg.orbitMax * kPi / 180, p.length_ / std::max(1.0, (p.from_ + p.to_) / 2));
        return p;
    }
    if (along < 0 || d * along - gap >= p.length_ || d * std::abs(right) >= gap) return p;  // No lo toca: recta

    const double sign = std::abs(right) > 0.05 ? (right < 0 ? -1 : 1) : (hint < 0 ? -1 : 1);
    const double beside = std::sqrt(std::max(0.0, d * d - gap * gap));
    const double end = std::max(cfg.nearEnd, gap + 60);
    p.shape_ = Shape::Pass;
    p.watch_ = false;
    p.side_ = SlideSide::Forward;
    p.direction_ = turned(ahead, sign * std::asin(std::min(1.0, gap / d)));
    p.length_ = std::min(p.length_, beside + std::sqrt(end * end - gap * gap));
    return p;
}

double DodgePath::pace(double u) const {
    u = std::clamp(u, 0.0, 1.0);
    const double rest = 1 - u;
    return (1 - cfg_.early) * u + cfg_.early * (1 - rest * rest * rest);
}

Flat DodgePath::at(double u) const {
    const double g = pace(u);
    if (shape_ != Shape::Orbit) return {direction_.x * length_ * g, direction_.y * length_ * g};
    const Flat ahead = unit(target_, {1, 0});
    const double r = from_ + (to_ - from_) * g;
    const Flat back = turned(ahead, -angle_ * g);
    return {target_.x - back.x * r, target_.y - back.y * r};
}

double DodgePath::facing(double u) const {
    const Flat here = at(u);
    const double enemy = angleOf({target_.x - here.x, target_.y - here.y});
    if (watch_) return enemy;
    if (shape_ != Shape::Pass) return facing_;
    // Cruzando: primero los pies hacia donde va y, ya al otro lado, se vuelve por donde ha quedado el enemigo.
    const double heading = angleOf(direction_);
    if (u < cfg_.turnFrom) return facing_ + shortest(heading - facing_) * smooth(u / 0.2);
    const Flat last = at(1);
    const double behind = angleOf({target_.x - last.x, target_.y - last.y});
    return heading + shortest(behind - heading) * smooth((u - cfg_.turnFrom) / std::max(1e-3, 1 - cfg_.turnFrom));
}

} // namespace forge
