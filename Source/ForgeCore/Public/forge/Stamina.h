// Estamina del jugador (GDD 1.2.2, 1.5.4, 2.1, 6.2).
// Solo la gastan esquiva, sprint, escalada, nado y bloqueo; atacar no gasta.
// Al llegar a cero, agotamiento: solo caminar hasta recuperarla entera.
#pragma once

#include "forge/Export.h"

namespace forge {

struct StaminaConfig {
    double regenDelay = 0.5;        // s desde el último gasto
    double blockingRegenFactor = 0.4;
    double exhaustedRegenFactor = 1.0;  // Ritmo de recuperación durante el agotamiento
};

class Stamina {
public:
    FORGECORE_API Stamina(double max = 100, double regenPerSecond = 25, StaminaConfig config = {});

    // Gasto puntual (esquiva). Falla sin gastar si está agotado o vacío.
    // Si cuesta más de lo que queda, gasta lo que hay y provoca el agotamiento.
    FORGECORE_API bool trySpend(double amount);

    // Gasto continuo (sprint, escalada). Devuelve false si ya no se puede mantener.
    FORGECORE_API bool drain(double perSecond, double dt);

    FORGECORE_API void tick(double dt, bool blocking = false);

    // Recuperación de un alimento. Llenarla así también saca del agotamiento, pero no cuenta como ciclo para la XP.
    FORGECORE_API void restore(double amount);

    FORGECORE_API void setLimits(double max, double regenPerSecond);

    double current() const { return current_; }
    double max() const { return max_; }
    double fraction() const { return max_ > 0 ? current_ / max_ : 0; }
    bool exhausted() const { return exhausted_; }
    bool canAct() const { return !exhausted_ && current_ > 0; }

    // Para la XP de Resistencia: lo gastado desde la última consulta y ciclos completados.
    FORGECORE_API double takeSpent();
    FORGECORE_API int takeCompletedCycles();

private:
    FORGECORE_API void spend(double amount);

    StaminaConfig config_;
    double max_;
    double regen_;
    double current_;
    double sinceSpend_ = 1e9;
    bool exhausted_ = false;
    double spentPending_ = 0;
    int cyclesPending_ = 0;
};

} // namespace forge
