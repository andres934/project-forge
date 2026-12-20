// Curva de niveles, multiplicador decreciente y estado de progresión (GDD 1.3 y 1.4).
// Todo configurable; las cifras por defecto son PROVISIONALES y se ajustan con el simulador.
#pragma once

#include "forge/Skills.h"

namespace forge {

// XP_acumulada(L) = maxXp * (s * t + (1 - s) * t ^ exponent), con t = (L - minLevel) / (maxLevel - minLevel)  (1.4.2).
// La parte lineal (s = linearShare) da un mínimo de XP a cada nivel: sin ella la potencia regala los primeros
// niveles (de 1 a 4 en un solo combate, prueba del hito 5). Con s = 0 queda la curva potencial pura.
struct CurveConfig {
    int minLevel = 1;
    int maxLevel = 99;
    double maxXp = 1'000'000.0;
    double exponent = 2.4;
    double linearShare = 0.0;
    // Multiplicador de obtención decreciente: 1 al nivel mínimo, baja hasta multiplierMin
    // en el nivel máximo siguiendo (t ^ multiplierShape).
    double multiplierMin = 0.6;
    double multiplierShape = 1.0;
};

// Perfiles de balance para desarrollo y pruebas (1.4.2). No son modos de jugador.
enum class BalanceProfile { Development, Testing, Normal, Extended };
FORGECORE_API double profileMultiplier(BalanceProfile profile);  // x5, x2, x1, x0,75
FORGECORE_API const char* profileName(BalanceProfile profile);

struct ProgressionConfig {
    PerSkill<CurveConfig> curves{};
    BalanceProfile profile = BalanceProfile::Normal;
};

FORGECORE_API double xpForLevel(const CurveConfig& curve, int level);
FORGECORE_API int levelForXp(const CurveConfig& curve, double xp);
FORGECORE_API double levelMultiplier(const CurveConfig& curve, int level);

// Origen de la XP, para las métricas de 1.4.3.
enum class XpSource { Base, Execution, Milestone, Count };

struct GrantResult {
    int levelBefore = 1;
    int levelAfter = 1;
    double xpGranted = 0;
    bool leveledUp() const { return levelAfter > levelBefore; }
};

class Progression {
public:
    FORGECORE_API explicit Progression(const ProgressionConfig& config = {});

    FORGECORE_API int level(Skill s) const;
    double xp(Skill s) const { return xp_[index(s)]; }
    FORGECORE_API double levelMultiplierFor(Skill s) const;

    // Aplica el perfil de balance y suma la XP. La cantidad ya debe incluir M_nivel.
    FORGECORE_API GrantResult grant(Skill s, double amount, XpSource source = XpSource::Base);

    // Cargar una partida (14.5): se guarda la XP, no el nivel, y el nivel sale de la curva vigente.
    // La XP se limita al máximo de la curva actual.
    FORGECORE_API void restoreXp(Skill s, double xp, const std::array<double, static_cast<std::size_t>(XpSource::Count)>& bySource);
    const std::array<double, static_cast<std::size_t>(XpSource::Count)>& xpBySourceAll(Skill s) const { return bySource_[index(s)]; }

    // Para pruebas y para el panel de desarrollo: fija el nivel exacto.
    FORGECORE_API void setLevel(Skill s, int level);

    FORGECORE_API int totalLevel() const;  // Suma de las 19 disciplinas, sin afinidades (informativo)
    FORGECORE_API double xpBySource(Skill s, XpSource source) const;

    const ProgressionConfig& config() const { return config_; }
    void setProfile(BalanceProfile profile) { config_.profile = profile; }

private:
    ProgressionConfig config_;
    PerSkill<double> xp_{};
    PerSkill<std::array<double, static_cast<std::size_t>(XpSource::Count)>> bySource_{};
};

} // namespace forge
