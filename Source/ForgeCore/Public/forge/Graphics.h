// Ajustes gráficos (Paola, 25 dic): once elementos que se activan por separado y tres calidades. La regla de las calidades
// es una sola: los elementos van del que más consume al que menos, y cada calidad apaga los primeros de esa lista.
// Alta los lleva todos. Si se cambia uno a mano, la calidad pasa a «Personalizada».
#pragma once

#include "forge/Export.h"

#include <array>
#include <string>

namespace forge {

enum class GraphicsElement {
    BouncedLight,   // Luz rebotada (Lumen)
    SoftShadows,    // Sombras direccionales suaves (mapas de sombras virtuales)
    VolumetricFog,  // Niebla que recoge la luz de las salas, solo en la mazmorra
    Noise,          // Pinceladas de ruido procedural
    Translucency,   // Paso de luz en hojas y telas (subsurface)
    Relief,         // Relieve fino (normal mapping)
    Occlusion,      // Ambient occlusion
    Roughness,      // Variación de rugosidad
    Bloom,          // Resplandor de lo que emite luz
    RimLight,       // Luz de contorno (Fresnel)
    FilmicTone,     // Tono fílmico ACES
    Count
};
constexpr int kGraphicsElements = static_cast<int>(GraphicsElement::Count);

enum class GraphicsLevel { Low, Medium, High, Custom };

struct GraphicsInfo {
    const char* id;
    const char* name;
    const char* hint;
    double costMs;  // ms de tarjeta gráfica que ahorra apagarlo, medidos en el PC de referencia (RX 6700 XT, 1440p). Negativo: apagarlo cuesta más
};
FORGECORE_API const GraphicsInfo& graphicsInfo(GraphicsElement e);
FORGECORE_API const char* graphicsLevelName(GraphicsLevel level);
// Del que más consume al que menos, según costMs.
FORGECORE_API std::array<GraphicsElement, kGraphicsElements> graphicsByCost();

struct GraphicsConfig {
    int mediumOff = 2;  // Cuántos elementos, empezando por el más caro, apaga la calidad media
    int lowOff = 7;     // Lo mismo en la baja
};

class FORGECORE_API GraphicsChoice {
public:
    GraphicsChoice() { on_.fill(true); }
    static GraphicsChoice preset(GraphicsLevel level, const GraphicsConfig& cfg = {});

    bool on(GraphicsElement e) const { return on_[static_cast<std::size_t>(e)]; }
    void set(GraphicsElement e, bool value) { on_[static_cast<std::size_t>(e)] = value; }
    // La calidad que coincide con lo que hay activado, o Custom.
    GraphicsLevel level(const GraphicsConfig& cfg = {}) const;
    // Última calidad elegida: manda en el detalle general del motor (texturas, distancia…) aunque se retoque algún elemento.
    GraphicsLevel base() const { return base_; }

    std::string toText() const;  // «base=alta;lumen=1;…»
    // Lo que falte o no se entienda queda como en la calidad alta: así un elemento nuevo no se pierde con ajustes viejos.
    static GraphicsChoice fromText(const std::string& text, const GraphicsConfig& cfg = {});

private:
    std::array<bool, kGraphicsElements> on_{};
    GraphicsLevel base_ = GraphicsLevel::High;
};

} // namespace forge
