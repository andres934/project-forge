// Generador pseudoaleatorio determinista e idéntico en cualquier plataforma.
// No usamos <random> porque sus distribuciones cambian entre compiladores,
// y una misma semilla debe dar la misma mazmorra en Windows y en Linux.
#pragma once

#include <cstdint>

namespace forge {

class Random {
public:
    explicit Random(std::uint64_t seed) : state_(seed) {}

    // SplitMix64: rápido, sin estado oculto y suficiente para generación de contenido.
    std::uint64_t next() {
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    // Entero en [min, max], ambos incluidos.
    int range(int min, int max) {
        if (max <= min) return min;
        const std::uint64_t span = static_cast<std::uint64_t>(max - min) + 1;
        return min + static_cast<int>(next() % span);
    }

    // Real en [0, 1).
    double unit() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }

    bool chance(double probability) { return unit() < probability; }

private:
    std::uint64_t state_;
};

} // namespace forge
