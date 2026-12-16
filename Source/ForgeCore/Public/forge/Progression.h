// Curva de niveles, multiplicador decreciente y estado de progresión (GDD 1.3 y 1.4).
// Todo configurable; las cifras por defecto son PROVISIONALES y se ajustan con el simulador.
#pragma once

#include "forge/Skills.h"

namespace forge {

// XP_acumulada(L) = maxXp * ((L - minLevel) / (maxLevel - minLevel)) ^ exponent  (1.4.2)
struct CurveConfig {
    int minLevel = 1;
    int maxLevel = 99;
    double maxXp = 1'000'000.0;
    double exponent = 2.4;
    // Multiplicador de obtención decreciente: 1 al nivel mínimo, baja hasta multiplierMin
    // en el nivel máximo siguiendo (t ^ multiplierShape).
    double multiplierMin = 0.6;
    double multiplierShape = 1.0;
};

// Perfiles de balance para desarrollo y pruebas (1.4.2). No son modos de jugador.
enum class BalanceProfile { Development, Testing, Normal, Extended };
double profileMultiplier(BalanceProfile profile);  // x5, x2, x1, x0,75
const char* profileName(BalanceProfile profile);

struct ProgressionConfig {
    PerSkill<CurveConfig> curves{};
    BalanceProfile profile = BalanceProfile::Normal;
};

double xpForLevel(const CurveConfig& curve, int level);
int levelForXp(const CurveConfig& curve, double xp);
double levelMultiplier(const CurveConfig& curve, int level);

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
    explicit Progression(const ProgressionConfig& config = {});

    int level(Skill s) const;
    double xp(Skill s) const { return xp_[index(s)]; }
    double levelMultiplierFor(Skill s) const;

    // Aplica el perfil de balance y suma la XP. La cantidad ya debe incluir M_nivel.
    GrantResult grant(Skill s, double amount, XpSource source = XpSource::Base);

    // Para pruebas y para el panel de desarrollo: fija el nivel exacto.
    void setLevel(Skill s, int level);

    int totalLevel() const;  // Suma de las 19 disciplinas, sin afinidades (informativo)
    double xpBySource(Skill s, XpSource source) const;

    const ProgressionConfig& config() const { return config_; }

private:
    ProgressionConfig config_;
    PerSkill<double> xp_{};
    PerSkill<std::array<double, static_cast<std::size_t>(XpSource::Count)>> bySource_{};
};

} // namespace forge
