// Objetos de recuperación (GDD 1.2.4.8, 1.2.4.9 y 1.5.3): pociones (vida al momento, con espera) y alimentos (vida o
// estamina poco a poco). Un catálogo único: lo que se añada aquí ya se puede llevar, comprar, soltar y poner en los
// accesos directos. Todavía no se fabrican (MVP1.2). Nombres y cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Export.h"
#include "forge/Loot.h"

#include <array>
#include <string>
#include <vector>

namespace forge {

inline constexpr const char* kTravelBread = "Pan de viaje";
inline constexpr const char* kDriedMeat = "Cecina de ciervo";

// Cada clase tiene su propia espera: una poción no bloquea un alimento, pero sí otra poción.
enum class RecoveryKind { Potion, Food, Count };
constexpr std::size_t kRecoveryKindCount = static_cast<std::size_t>(RecoveryKind::Count);

struct RecoveryDef {
    std::string id;         // Nombre visible y clave del guardado
    std::string shortName;  // Para la barra de accesos directos
    RecoveryKind kind = RecoveryKind::Potion;
    double health = 0;           // Parte de la vida máxima
    double stamina = 0;          // Parte de la estamina máxima
    double overSeconds = 0;      // En cuánto tiempo se reparte (0 = al momento)
    double useSeconds = 0.8;     // Lo que se tarda en tomarlo; un golpe recibido lo corta sin gastarlo
    double cooldownSeconds = 12; // Hasta poder tomar otro de la misma clase
};

struct RecoveryConfig {
    std::vector<RecoveryDef> items = {
        {kMinorPotion, "Pocion", RecoveryKind::Potion, 0.35, 0, 0, 0.8, 12},
        {kTravelBread, "Pan", RecoveryKind::Food, 0.30, 0, 15, 1.5, 20},
        {kDriedMeat, "Cecina", RecoveryKind::Food, 0, 0.60, 10, 1.5, 20},
    };
};

FORGECORE_API const RecoveryDef* findRecovery(const std::string& id, const RecoveryConfig& cfg);
// Si el objeto recupera algo, según el catálogo de serie (no depende de los ajustes).
FORGECORE_API bool isRecovery(const std::string& id);
// Si tomarlo ahora serviría de algo (fracciones actuales de vida y estamina).
FORGECORE_API bool wouldRecover(const RecoveryDef& def, double healthFraction, double staminaFraction);

struct RecoveryGain {
    double health = 0;   // Parte de la vida máxima
    double stamina = 0;  // Parte de la estamina máxima
};

// Esperas y lo que queda por recuperar del último alimento.
class FORGECORE_API RecoveryState {
public:
    bool ready(RecoveryKind kind) const { return cooldown(kind) <= 0; }
    double cooldown(RecoveryKind kind) const { return cooldown_[static_cast<std::size_t>(kind)]; }
    // Se acaba de tomar: devuelve lo que da al momento; lo gradual sale de tick(). No se acumula: el nuevo
    // sustituye a lo que quedara del anterior.
    RecoveryGain consume(const RecoveryDef& def);
    RecoveryGain tick(double dt);
    bool recovering() const { return left_ > 0; }
    double effectLeft() const { return left_; }
    void stopEffect() { left_ = 0; }  // Al morir

private:
    std::array<double, kRecoveryKindCount> cooldown_{};
    RecoveryGain perSecond_;
    double left_ = 0;
};

} // namespace forge
