#include "forge/DungeonLayout.h"

#include "forge/Random.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace forge {

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Side {
    int dx, dy;
    double yaw;
};
constexpr Side kSides[4] = {{1, 0, 0}, {0, 1, 90}, {-1, 0, 180}, {0, -1, -90}};

double yawTo(double fromX, double fromY, double toX, double toY) {
    return std::atan2(toY - fromY, toX - fromX) * 180.0 / kPi;
}

// Lado de la sala (índice de kSides) por el que sale hacia su vecina.
int sideTowards(const Room& a, const Room& b) {
    for (int s = 0; s < 4; ++s) {
        if (b.x - a.x == kSides[s].dx && b.y - a.y == kSides[s].dy) return s;
    }
    return -1;
}

bool hasEnemies(RoomType t) {
    return t == RoomType::Combat || t == RoomType::Elite || t == RoomType::Boss;
}

class Builder {
public:
    Builder(const Dungeon& plan, int level, const LayoutConfig& cfg)
        : plan_(plan), level_(level), cfg_(cfg),
          rng_(plan.seed * 0x9E3779B97F4A7C15ull + 0x51ED270B9ull + static_cast<std::uint64_t>(plan.attempt)) {}

    DungeonLayout run() {
        for (const Room& room : plan_.rooms) placeRoom(room);
        for (const Room& room : plan_.rooms) {
            for (int other : room.neighbours) {
                if (other > room.id) placePassage(room, plan_.rooms[static_cast<std::size_t>(other)]);
            }
        }
        for (const Room& room : plan_.rooms) shell(room);
        for (const Room& room : plan_.rooms) furnish(room);
        landmarks();
        for (const Room& room : plan_.rooms) encounter(room);
        return std::move(out_);
    }

private:
    PlacedRoom& placed(int id) { return out_.rooms[static_cast<std::size_t>(id)]; }

    double pickSide(const RoomSize& size) {
        const int steps = static_cast<int>((size.max - size.min) / cfg_.sizeStep + 0.5);
        return size.min + cfg_.sizeStep * rng_.range(0, steps);
    }

    void placeRoom(const Room& room) {
        const RoomSize& size = cfg_.sizes[static_cast<std::size_t>(room.type)];
        PlacedRoom p;
        p.id = room.id;
        p.type = room.type;
        p.x = room.x * cfg_.cell;
        p.y = room.y * cfg_.cell;
        p.width = pickSide(size);
        p.depth = pickSide(size);
        p.height = size.height;
        if (std::min(p.width, p.depth) >= cfg_.chamferMinSide && (room.type == RoomType::Boss || rng_.chance(0.6))) p.chamfer = cfg_.chamfer;
        out_.rooms.push_back(p);
    }

    void piece(PieceKind kind, double x, double y, double z, double sx, double sy, double sz, int room, double yaw = 0) {
        out_.pieces.push_back({kind, x, y, z, sx, sy, sz, yaw, room});
    }

    void placePassage(const Room& a, const Room& b) {
        const bool forward = a.depth <= b.depth;
        const Room& from = forward ? a : b;
        const Room& to = forward ? b : a;
        const int s = sideTowards(from, to);
        if (s < 0) return;  // Imposible con el generador de rejilla; la validación lo detecta
        const Side& side = kSides[s];
        const PlacedRoom& pf = placed(from.id);
        const PlacedRoom& pt = placed(to.id);
        const bool alongX = side.dx != 0;
        const double halfFrom = (alongX ? pf.width : pf.depth) / 2;
        const double halfTo = (alongX ? pt.width : pt.depth) / 2;
        const double sign = side.dx + side.dy;
        // Coordenada a lo largo del pasillo de cada pared interior.
        const double start = (alongX ? pf.x : pf.y) + sign * halfFrom;
        const double end = (alongX ? pt.x : pt.y) - sign * halfTo;
        const double mid = (start + end) / 2;

        PlacedPassage p;
        p.from = from.id;
        p.to = to.id;
        p.boss = to.type == RoomType::Boss;
        p.length = std::fabs(end - start);
        p.yaw = side.yaw;
        p.width = cfg_.corridorWidth;
        p.height = cfg_.corridorHeight;
        p.x = alongX ? mid : pf.x;
        p.y = alongX ? pf.y : mid;
        const double seal = start + sign * cfg_.wall / 2;
        p.sealX = alongX ? seal : pf.x;
        p.sealY = alongX ? pf.y : seal;

        const double T = cfg_.wall, W = cfg_.corridorWidth, H = cfg_.corridorHeight;
        auto put = [&](PieceKind kind, double across, double z, double length, double width, double height) {
            const double x = alongX ? p.x : p.x + across;
            const double y = alongX ? p.y + across : p.y;
            piece(kind, x, y, z, alongX ? length : width, alongX ? width : length, height, -1);
        };
        put(PieceKind::Floor, 0, -T / 2, p.length, W, T);
        const double outer = p.length - 2 * T;  // Entre las caras exteriores de los dos muros
        put(PieceKind::Wall, -(W + T) / 2, (H - T) / 2, outer, T, H + T);
        put(PieceKind::Wall, (W + T) / 2, (H - T) / 2, outer, T, H + T);
        put(PieceKind::Ceiling, 0, H + T / 2, outer, W + 2 * T, T);

        const bool first = from.id == 0;
        if (!first && !p.boss && outer > cfg_.trapLength + 200 && rng_.chance(cfg_.trapChance)) {
            TrapPlate plate;
            plate.x = p.x;
            plate.y = p.y;
            plate.sx = alongX ? cfg_.trapLength : W;
            plate.sy = alongX ? W : cfg_.trapLength;
            plate.phase = rng_.unit() * 3.0;
            out_.traps.push_back(plate);
        }
        out_.passages.push_back(p);
    }

    bool opensTo(const Room& room, int side) const {
        for (int n : room.neighbours) {
            if (sideTowards(room, plan_.rooms[static_cast<std::size_t>(n)]) == side) return true;
        }
        return false;
    }

    // Suelo, muros (con el hueco de cada pasillo) y techo.
    void shell(const Room& room) {
        const PlacedRoom p = placed(room.id);
        const double T = cfg_.wall, H = p.height, hw = p.width / 2, hd = p.depth / 2;
        piece(PieceKind::Floor, p.x, p.y, -T / 2, p.width, p.depth, T, room.id);
        piece(PieceKind::Ceiling, p.x, p.y, H + T / 2, p.width + 2 * T, p.depth + 2 * T, T, room.id);
        for (int s = 0; s < 4; ++s) {
            const bool alongX = kSides[s].dx != 0;  // La pared mira a X, así que se extiende en Y
            const double sign = kSides[s].dx + kSides[s].dy;
            const double offset = sign * ((alongX ? hw : hd) + T / 2);
            const double span = alongX ? p.depth + 2 * T : p.width;  // Las de X tapan las esquinas
            auto wall = [&](double along, double length, double bottom, double top) {
                const double cx = alongX ? p.x + offset : p.x + along;
                const double cy = alongX ? p.y + along : p.y + offset;
                piece(PieceKind::Wall, cx, cy, (bottom + top) / 2, alongX ? T : length, alongX ? length : T, top - bottom, room.id);
            };
            if (!opensTo(room, s)) {
                wall(0, span, -T, H);
                continue;
            }
            const double W = cfg_.corridorWidth;
            const double part = (span - W) / 2;
            wall(-(W + part) / 2, part, -T, H);
            wall((W + part) / 2, part, -T, H);
            wall(0, W, cfg_.corridorHeight, H);
        }
        if (p.chamfer > 0) {
            // La cara interior pasa por los dos puntos a `chamfer` de la esquina.
            const double length = p.chamfer * std::sqrt(2.0) + 2 * T;
            const double push = T / 2 / std::sqrt(2.0);
            for (int sx : {-1, 1}) {
                for (int sy : {-1, 1}) {
                    piece(PieceKind::Wall, p.x + sx * (hw - p.chamfer / 2 + push), p.y + sy * (hd - p.chamfer / 2 + push), (H - T) / 2,
                          length, T, H + T, room.id, sx == sy ? -45 : 45);
                }
            }
        }
    }

    void furnish(const Room& room) {
        const PlacedRoom p = placed(room.id);
        const double hw = p.width / 2, hd = p.depth / 2;
        const bool big = hasEnemies(room.type);
        if (big) {
            // Columnas en diagonal respecto al centro: dan cobertura y dejan libres el centro y las entradas.
            const double at = room.type == RoomType::Boss ? 0.6 : 0.5;
            const int pattern = room.type == RoomType::Boss ? 3 : rng_.range(0, 3);  // Ninguna, dos, dos o cuatro
            for (int i = 0; i < 4; ++i) {
                const int sx = i < 2 ? -1 : 1, sy = i % 2 == 0 ? -1 : 1;
                if (pattern == 0 || (pattern == 1 && sx != sy) || (pattern == 2 && sx == sy)) continue;
                const double size = cfg_.columnMin + rng_.unit() * (cfg_.columnMax - cfg_.columnMin);
                piece(PieceKind::Column, p.x + sx * hw * at, p.y + sy * hd * at, p.height / 2, size, size, p.height, room.id);
            }
        }
        // Ocho sitios pegados a las paredes, a medio camino entre la entrada y la esquina: cristales que alumbran y,
        // en las salas grandes, escombros.
        std::array<int, 8> spots{0, 1, 2, 3, 4, 5, 6, 7};
        for (int i = 7; i > 0; --i) std::swap(spots[static_cast<std::size_t>(i)], spots[static_cast<std::size_t>(rng_.range(0, i))]);
        const int crystals = big ? rng_.range(3, 4) : rng_.range(1, 2);
        const int rubble = big ? rng_.range(1, 3) : 0;
        for (int i = 0; i < crystals + rubble; ++i) {
            const int spot = spots[static_cast<std::size_t>(i)];
            const Side& side = kSides[spot / 2];
            const double along = spot % 2 == 0 ? -0.5 : 0.5;
            const bool crystal = i < crystals;
            const double sx = crystal ? 80 : 120 + 80 * rng_.unit();
            const double sy = crystal ? 80 : 120 + 80 * rng_.unit();
            const double sz = crystal ? 120 + 100 * rng_.unit() : 60 + 70 * rng_.unit();
            const double x = side.dx != 0 ? p.x + side.dx * (hw - sx / 2) : p.x + along * hw;
            const double y = side.dy != 0 ? p.y + side.dy * (hd - sy / 2) : p.y + along * hd;
            piece(crystal ? PieceKind::Crystal : PieceKind::Rubble, x, y, sz / 2, sx, sy, sz, room.id);
        }
    }

    // Entrada, puerta del jefe, grietas de salida y cofres.
    void landmarks() {
        const Room& first = plan_.rooms.front();
        const PlacedRoom entrance = placed(0);
        // La entrada está siempre en la primera fila de la rejilla: su pared de -Y nunca tiene pasillo.
        out_.entryRift = {entrance.x, entrance.y - entrance.depth / 2 + 120, 90};
        double look = 90;
        if (!first.neighbours.empty()) {
            const PlacedRoom next = placed(first.neighbours.front());
            look = yawTo(entrance.x, entrance.y, next.x, next.y);
        }
        out_.entry = {entrance.x, entrance.y - entrance.depth / 2 + 420, look};

        for (const PlacedPassage& p : out_.passages) {
            if (!p.boss) continue;
            const double rad = p.yaw * kPi / 180.0;
            out_.bossDoor = {p.sealX - std::cos(rad) * 400, p.sealY - std::sin(rad) * 400, p.yaw};
            const PlacedRoom arena = placed(p.to);
            out_.exitRift = {arena.x + std::cos(rad) * (arena.width / 2 - 120), arena.y + std::sin(rad) * (arena.depth / 2 - 120), p.yaw + 180};
            out_.chests.push_back({p.to, {arena.x, arena.y, p.yaw + 180}});
        }
        for (const Room& room : plan_.rooms) {
            if (room.type != RoomType::Treasure) continue;
            const PlacedRoom p = placed(room.id);
            const PlacedRoom from = placed(room.neighbours.front());
            out_.chests.push_back({room.id, {p.x, p.y, yawTo(p.x, p.y, from.x, from.y)}});
        }
    }

    const EncounterTemplate* pickEncounter(const std::vector<EncounterTemplate>& list, std::vector<int>& unused) {
        if (list.empty()) return nullptr;
        if (unused.empty()) {
            for (std::size_t i = 0; i < list.size(); ++i) unused.push_back(static_cast<int>(i));
        }
        const std::size_t at = static_cast<std::size_t>(rng_.range(0, static_cast<int>(unused.size()) - 1));
        const int index = unused[at];
        unused.erase(unused.begin() + static_cast<std::ptrdiff_t>(at));
        return &list[static_cast<std::size_t>(index)];
    }

    void encounter(const Room& room) {
        const EncounterTemplate* t = nullptr;
        if (room.type == RoomType::Combat) t = pickEncounter(cfg_.combat, unusedCombat_);
        else if (room.type == RoomType::Elite) t = pickEncounter(cfg_.elite, unusedElite_);
        else if (room.type == RoomType::Boss) t = &cfg_.guardian;
        if (!t) return;
        PlacedRoom& p = placed(room.id);
        p.encounter = t->name;
        const int level = level_ + (cfg_.levelEveryRooms > 0 ? room.depth / cfg_.levelEveryRooms : 0) + (room.type == RoomType::Boss ? cfg_.bossLevelBonus : 0);

        const PlacedPassage* way = nullptr;  // Por donde se llega: miran hacia allí
        for (const PlacedPassage& q : out_.passages) {
            if (q.to == room.id) { way = &q; break; }
        }
        std::vector<LayoutPoint> used;
        for (const EncounterMember& m : t->members) {
            for (int i = 0; i < m.count; ++i) {
                LayoutPoint at = spawnPoint(p, used, room.type == RoomType::Boss && !m.eliteTraits.empty());
                if (way) at.yaw = yawTo(at.x, at.y, way->x, way->y);
                used.push_back(at);
                out_.enemies.push_back({room.id, m.enemy, level, m.eliteTraits, at.x, at.y, at.yaw});
            }
        }
    }

    LayoutPoint spawnPoint(const PlacedRoom& p, const std::vector<LayoutPoint>& used, bool centre) {
        if (centre) return {p.x, p.y, 0};
        LayoutPoint best{p.x, p.y, 0};
        double bestScore = -1e18;
        const double hw = p.width / 2 - cfg_.spawnGap, hd = p.depth / 2 - cfg_.spawnGap;
        for (int attempt = 0; attempt < 60; ++attempt) {
            const double x = p.x + (rng_.unit() * 2 - 1) * hw;
            const double y = p.y + (rng_.unit() * 2 - 1) * hd;
            // Margen respecto a cada regla: el peor de todos debe ser positivo.
            double score = 1e18;
            if (p.chamfer > 0) {
                const double corner = std::fabs(x - p.x) + std::fabs(y - p.y);
                score = std::min(score, (p.width / 2 + p.depth / 2 - p.chamfer - corner) / std::sqrt(2.0) - cfg_.spawnGap);
            }
            for (const PlacedPassage& q : out_.passages) {
                if (q.from != p.id && q.to != p.id) continue;
                const double rad = q.yaw * kPi / 180.0;
                const double sign = q.from == p.id ? -1 : 1;
                const double mouthX = q.x + sign * std::cos(rad) * q.length / 2;
                const double mouthY = q.y + sign * std::sin(rad) * q.length / 2;
                score = std::min(score, std::hypot(x - mouthX, y - mouthY) - cfg_.doorClear);
            }
            for (const LayoutPiece& o : out_.pieces) {
                if (o.room != p.id || (o.kind != PieceKind::Column && o.kind != PieceKind::Rubble && o.kind != PieceKind::Crystal)) continue;
                score = std::min(score, std::hypot(x - o.x, y - o.y) - std::max(o.sx, o.sy) / 2 - cfg_.spawnGap);
            }
            for (const LayoutPoint& o : used) score = std::min(score, std::hypot(x - o.x, y - o.y) - cfg_.spawnGap);
            if (score > bestScore) {
                bestScore = score;
                best = {x, y, 0};
            }
            if (score >= 0) break;
        }
        return best;
    }

    const Dungeon& plan_;
    int level_;
    const LayoutConfig& cfg_;
    Random rng_;
    DungeonLayout out_;
    std::vector<int> unusedCombat_, unusedElite_;
};

// Rejilla de 50 cm del plano: dónde hay suelo y dónde estorba algo a la altura del cuerpo.
class WalkGrid {
public:
    static constexpr double kStep = 50;

    WalkGrid(const DungeonLayout& layout, double radius) {
        double maxX = -1e18, maxY = -1e18;
        minX_ = minY_ = 1e18;
        for (const LayoutPiece& p : layout.pieces) {
            const double reach = std::hypot(p.sx, p.sy) / 2 + 200;
            minX_ = std::min(minX_, p.x - reach);
            minY_ = std::min(minY_, p.y - reach);
            maxX = std::max(maxX, p.x + reach);
            maxY = std::max(maxY, p.y + reach);
        }
        w_ = layout.pieces.empty() ? 0 : static_cast<int>((maxX - minX_) / kStep) + 1;
        h_ = layout.pieces.empty() ? 0 : static_cast<int>((maxY - minY_) / kStep) + 1;
        cells_.assign(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_), kVoid);
        for (const LayoutPiece& p : layout.pieces) {
            if (p.kind == PieceKind::Floor) paint(p, 0, kFloor);
        }
        for (const LayoutPiece& p : layout.pieces) {
            const bool solid = p.kind != PieceKind::Floor && p.kind != PieceKind::Ceiling;
            if (solid && p.z - p.sz / 2 < 180) paint(p, radius, kBlocked);
        }
    }

    // Inunda desde un punto. Devuelve false si se sale del suelo (hay un hueco en los muros).
    bool flood(double x, double y) {
        const int start = index(x, y);
        if (start < 0 || cells_[static_cast<std::size_t>(start)] != kFloor) return false;
        std::queue<int> open;
        open.push(start);
        cells_[static_cast<std::size_t>(start)] = kReached;
        bool sealed = true;
        while (!open.empty()) {
            const int c = open.front();
            open.pop();
            const int cx = c % w_, cy = c / w_;
            for (const Side& s : kSides) {
                const int nx = cx + s.dx, ny = cy + s.dy;
                if (nx < 0 || ny < 0 || nx >= w_ || ny >= h_) { sealed = false; continue; }
                const std::size_t n = static_cast<std::size_t>(ny) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(nx);
                if (cells_[n] == kVoid) sealed = false;
                if (cells_[n] != kFloor) continue;
                cells_[n] = kReached;
                open.push(static_cast<int>(n));
            }
        }
        return sealed;
    }

    bool reached(double x, double y) const {
        const int i = index(x, y);
        return i >= 0 && cells_[static_cast<std::size_t>(i)] == kReached;
    }

private:
    enum : unsigned char { kVoid, kFloor, kBlocked, kReached };

    int index(double x, double y) const {
        const int cx = static_cast<int>(std::floor((x - minX_) / kStep)), cy = static_cast<int>(std::floor((y - minY_) / kStep));
        return cx < 0 || cy < 0 || cx >= w_ || cy >= h_ ? -1 : cy * w_ + cx;
    }

    void paint(const LayoutPiece& p, double grow, unsigned char value) {
        const double rad = p.yaw * kPi / 180.0, c = std::cos(rad), s = std::sin(rad);
        const double hx = p.sx / 2 + grow, hy = p.sy / 2 + grow;
        const double reach = std::hypot(hx, hy);
        const int x0 = std::max(0, static_cast<int>((p.x - reach - minX_) / kStep)), x1 = std::min(w_ - 1, static_cast<int>((p.x + reach - minX_) / kStep));
        const int y0 = std::max(0, static_cast<int>((p.y - reach - minY_) / kStep)), y1 = std::min(h_ - 1, static_cast<int>((p.y + reach - minY_) / kStep));
        for (int cy = y0; cy <= y1; ++cy) {
            for (int cx = x0; cx <= x1; ++cx) {
                const double dx = minX_ + (cx + 0.5) * kStep - p.x, dy = minY_ + (cy + 0.5) * kStep - p.y;
                if (std::fabs(dx * c + dy * s) <= hx && std::fabs(dy * c - dx * s) <= hy) {
                    cells_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(cx)] = value;
                }
            }
        }
    }

    double minX_ = 0, minY_ = 0;
    int w_ = 0, h_ = 0;
    std::vector<unsigned char> cells_;
};

} // namespace

const char* pieceKindName(PieceKind k) {
    switch (k) {
        case PieceKind::Floor: return "suelo";
        case PieceKind::Wall: return "muro";
        case PieceKind::Ceiling: return "techo";
        case PieceKind::Column: return "columna";
        case PieceKind::Rubble: return "escombro";
        case PieceKind::Crystal: return "cristal";
        case PieceKind::Count: break;
    }
    return "?";
}

int DungeonLayout::roomAt(double x, double y) const {
    for (const PlacedRoom& r : rooms) {
        if (std::fabs(x - r.x) <= r.width / 2 && std::fabs(y - r.y) <= r.depth / 2) return r.id;
    }
    return -1;
}

int DungeonLayout::passageAt(double x, double y) const {
    for (std::size_t i = 0; i < passages.size(); ++i) {
        const PlacedPassage& p = passages[i];
        const bool alongX = std::fabs(std::cos(p.yaw * kPi / 180.0)) > 0.5;
        const double hx = (alongX ? p.length : p.width) / 2, hy = (alongX ? p.width : p.length) / 2;
        if (std::fabs(x - p.x) <= hx && std::fabs(y - p.y) <= hy) return static_cast<int>(i);
    }
    return -1;
}

DungeonLayout layoutDungeon(const Dungeon& plan, int level, const LayoutConfig& cfg) {
    if (plan.rooms.empty()) return {};
    return Builder(plan, level, cfg).run();
}

ValidationResult validateLayout(const Dungeon& plan, const DungeonLayout& d, const LayoutConfig& cfg) {
    ValidationResult result;
    auto fail = [&](const std::string& msg) {
        result.ok = false;
        result.errors.push_back(msg);
    };
    if (d.rooms.size() != plan.rooms.size() || d.rooms.empty()) {
        fail("Faltan salas por colocar");
        return result;
    }
    std::size_t links = 0;
    for (const Room& r : plan.rooms) links += r.neighbours.size();
    if (d.passages.size() * 2 != links) fail("Faltan pasillos");
    for (const PlacedPassage& p : d.passages) {
        if (p.length < 4 * cfg.wall) fail("Pasillo demasiado corto entre " + std::to_string(p.from) + " y " + std::to_string(p.to));
    }
    for (const PlacedRoom& a : d.rooms) {
        if (hasEnemies(a.type) && std::min(a.width, a.depth) < cfg.minCombatSide) fail("Sala de combate pequena: " + std::to_string(a.id));
        for (const PlacedRoom& b : d.rooms) {
            if (b.id <= a.id) continue;
            const double gapX = std::fabs(a.x - b.x) - (a.width + b.width) / 2, gapY = std::fabs(a.y - b.y) - (a.depth + b.depth) / 2;
            if (std::max(gapX, gapY) < 2 * cfg.wall) fail("Salas solapadas: " + std::to_string(a.id) + " y " + std::to_string(b.id));
        }
    }
    for (const LayoutPiece& p : d.pieces) {
        if (p.kind != PieceKind::Column && p.kind != PieceKind::Rubble) continue;
        const PlacedRoom& r = d.rooms[static_cast<std::size_t>(p.room)];
        if (std::hypot(p.x - r.x, p.y - r.y) - std::max(p.sx, p.sy) / 2 < cfg.clearRadius) fail("Centro ocupado en la sala " + std::to_string(r.id));
    }

    WalkGrid grid(d, cfg.agentRadius);
    if (!grid.flood(d.entry.x, d.entry.y)) fail("Hay un hueco en los muros o la entrada esta bloqueada");
    auto reach = [&](double x, double y, const std::string& what) {
        if (!grid.reached(x, y)) fail("Inalcanzable: " + what);
    };
    for (const PlacedRoom& r : d.rooms) reach(r.x, r.y, "sala " + std::to_string(r.id));
    for (const EnemySpawn& e : d.enemies) {
        reach(e.x, e.y, e.enemy + " en la sala " + std::to_string(e.room));
        if (d.roomAt(e.x, e.y) != e.room) fail("Enemigo fuera de su sala: " + e.enemy);
    }
    for (const ChestSpot& c : d.chests) reach(c.at.x, c.at.y, "cofre de la sala " + std::to_string(c.room));
    reach(d.entryRift.x, d.entryRift.y, "grieta de entrada");
    reach(d.exitRift.x, d.exitRift.y, "grieta de salida");
    reach(d.bossDoor.x, d.bossDoor.y, "puerta del jefe");
    return result;
}

BuiltDungeon buildDungeon(std::uint64_t seed, int level, const DungeonConfig& plan, const LayoutConfig& cfg) {
    BuiltDungeon out;
    out.level = level;
    std::uint64_t s = seed;
    for (int attempt = 0; attempt < std::max(1, cfg.maxAttempts); ++attempt) {
        out.plan = generateDungeon(s, plan);
        out.layout = layoutDungeon(out.plan, level, cfg);
        if (validateDungeon(out.plan, plan).ok && validateLayout(out.plan, out.layout, cfg).ok) break;
        s = Random(s + static_cast<std::uint64_t>(attempt) + 1).next();
    }
    return out;
}

TrapPhase trapPhase(double seconds, const TrapPlate& plate, const TrapConfig& cfg) {
    const double cycle = cfg.safeSeconds + cfg.warningSeconds + cfg.activeSeconds;
    if (cycle <= 0) return TrapPhase::Safe;
    double t = std::fmod(seconds + plate.phase, cycle);
    if (t < 0) t += cycle;
    if (t < cfg.safeSeconds) return TrapPhase::Safe;
    return t < cfg.safeSeconds + cfg.warningSeconds ? TrapPhase::Warning : TrapPhase::Active;
}

} // namespace forge
