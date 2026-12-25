#include "forge/Graphics.h"

#include <algorithm>

namespace forge {

namespace {
// costMs PROVISIONAL hasta medir en el PC de Paola: de aquí sale el orden en que cada calidad apaga elementos.
const GraphicsInfo kInfo[kGraphicsElements] = {
    {"lumen", "Luz rebotada", "El sol y las luces iluminan de rebote las zonas en sombra", 4.0},
    {"sombras", "Sombras suaves", "Nítidas junto al objeto y más suaves al alejarse", 2.0},
    {"niebla", "Niebla volumétrica", "Las luces de la mazmorra se ven en el aire", 1.0},
    {"ruido", "Ruido procedural", "Pinceladas en suelo, piedra y madera", 0.6},
    {"traslucidez", "Paso de luz en hojas y telas", "Hojas y banderines dejan pasar el sol", 0.4},
    {"relieve", "Relieve fino", "Cantos de losas, vetas y juntas de piedra", 0.35},
    {"oclusion", "Oclusión ambiental", "Sombra de contacto en rincones y apoyos", 0.3},
    {"rugosidad", "Rugosidad variada", "Piedra pisada, madera y zonas húmedas reflejan distinto", 0.15},
    {"bloom", "Resplandor", "Halo de runas, faroles y magia", 0.12},
    {"contorno", "Luz de contorno", "Borde cálido que separa a los personajes del fondo", 0.08},
    {"tono", "Tono fílmico (ACES)", "Contraste y color finales de la imagen", 0.02},
};
const char* const kLevelIds[] = {"baja", "media", "alta", "personalizada"};

int offCount(GraphicsLevel level, const GraphicsConfig& cfg) {
    const int n = level == GraphicsLevel::Low ? cfg.lowOff : level == GraphicsLevel::Medium ? cfg.mediumOff : 0;
    return std::clamp(n, 0, kGraphicsElements);
}
} // namespace

const GraphicsInfo& graphicsInfo(GraphicsElement e) { return kInfo[std::clamp(static_cast<int>(e), 0, kGraphicsElements - 1)]; }

const char* graphicsLevelName(GraphicsLevel level) {
    switch (level) {
    case GraphicsLevel::Low: return "Baja";
    case GraphicsLevel::Medium: return "Media";
    case GraphicsLevel::High: return "Alta";
    default: return "Personalizada";
    }
}

std::array<GraphicsElement, kGraphicsElements> graphicsByCost() {
    std::array<GraphicsElement, kGraphicsElements> order{};
    for (int i = 0; i < kGraphicsElements; ++i) order[static_cast<std::size_t>(i)] = static_cast<GraphicsElement>(i);
    std::stable_sort(order.begin(), order.end(), [](GraphicsElement a, GraphicsElement b) { return graphicsInfo(a).costMs > graphicsInfo(b).costMs; });
    return order;
}

GraphicsChoice GraphicsChoice::preset(GraphicsLevel level, const GraphicsConfig& cfg) {
    GraphicsChoice c;
    c.base_ = level == GraphicsLevel::Custom ? GraphicsLevel::High : level;
    const auto order = graphicsByCost();
    for (int i = 0; i < offCount(c.base_, cfg); ++i) c.set(order[static_cast<std::size_t>(i)], false);
    return c;
}

GraphicsLevel GraphicsChoice::level(const GraphicsConfig& cfg) const {
    return on_ == preset(base_, cfg).on_ ? base_ : GraphicsLevel::Custom;
}

std::string GraphicsChoice::toText() const {
    std::string out = std::string("base=") + kLevelIds[static_cast<int>(base_)];
    for (int i = 0; i < kGraphicsElements; ++i) out += std::string(";") + kInfo[i].id + "=" + (on_[static_cast<std::size_t>(i)] ? "1" : "0");
    return out;
}

GraphicsChoice GraphicsChoice::fromText(const std::string& text, const GraphicsConfig& cfg) {
    GraphicsChoice c = preset(GraphicsLevel::High, cfg);
    std::size_t from = 0;
    while (from < text.size()) {
        const std::size_t to = std::min(text.find(';', from), text.size());
        const std::string part = text.substr(from, to - from);
        from = to + 1;
        const std::size_t eq = part.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = part.substr(0, eq), value = part.substr(eq + 1);
        if (key == "base") {
            for (int i = 0; i < 3; ++i) if (value == kLevelIds[i]) c.base_ = static_cast<GraphicsLevel>(i);
            continue;
        }
        for (int i = 0; i < kGraphicsElements; ++i) if (key == kInfo[i].id && (value == "0" || value == "1")) c.on_[static_cast<std::size_t>(i)] = value == "1";
    }
    return c;
}

} // namespace forge
