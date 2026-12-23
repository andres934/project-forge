// Muerte y penalización (GDD 2.6): bolsa recuperable con los materiales de la salida actual durante
// 24 horas de juego jugado, y reglas de muerte en mazmorra (3 intentos, puerta del jefe, botón de salida).
// Sin inventario todavía (hito 11): los materiales son listas de nombre y cantidad.
// Cifras PROVISIONALES y configurables.
#pragma once

#include "forge/Export.h"

#include <optional>
#include <string>
#include <vector>

namespace forge {

struct MaterialStack {
    std::string id;
    int count = 0;
};
using MaterialList = std::vector<MaterialStack>;

FORGECORE_API void addMaterials(MaterialList& list, const std::string& id, int count);
FORGECORE_API void addMaterials(MaterialList& list, const MaterialList& other);
FORGECORE_API int totalCount(const MaterialList& list);
FORGECORE_API int countOf(const MaterialList& list, const std::string& id);

struct WorldPoint {
    double x = 0, y = 0, z = 0;
};

struct DeathConfig {
    double bagLifetime = 24.0 * 3600.0;  // s de juego jugado (solo cuentan mientras se juega)
    int dungeonAttempts = 3;
};

// Bolsa que queda donde se murió.
struct RecoverableBag {
    MaterialList materials;         // Recogido fuera de la mazmorra en esta salida
    MaterialList dungeonMaterials;  // Botín de la mazmorra (se pierde con ella)
    WorldPoint location;
    double timeLeft = 0;  // s de juego jugado
    bool inDungeon = false;
    int total() const { return totalCount(materials) + totalCount(dungeonMaterials); }
};

enum class RespawnPlace {
    SafePoint,     // Último punto seguro del mundo abierto
    DungeonEntry,  // Entrada de la mazmorra
    BossDoor       // Puerta del jefe, si ya se llegó
};

struct DeathReport {
    RespawnPlace respawn = RespawnPlace::SafePoint;
    bool bagCreated = false;
    int bagMaterials = 0;
    bool previousBagLost = false;  // Morir antes de recuperarla: la nueva reemplaza a la anterior
    int previousBagMaterials = 0;
    bool expelled = false;         // Tercera muerte en la mazmorra: se sale y desaparece
    int dungeonLootLost = 0;
    int attemptsLeft = 0;
    bool bossResets = false;       // El jefe recupera toda su vida
};

struct DungeonExitReport {
    int securedLoot = 0;
    int bagLostWithDungeon = 0;  // La bolsa que quedó dentro desaparece con la mazmorra
};

// Instantánea de una salida para el guardado (hito 7).
struct ExpeditionState {
    MaterialList carried, dungeonLoot, secured;
    std::optional<RecoverableBag> bag;
    bool inDungeon = false;
    bool bossDoor = false;
    int attemptsLeft = 0;
};

// Estado de la salida actual: lo recogido sin asegurar, lo asegurado, la bolsa y la mazmorra en curso.
class FORGECORE_API Expedition {
public:
    explicit Expedition(DeathConfig config = {}) : config_(config) {}

    // Recoger materiales: dentro de una mazmorra cuentan como botín de la mazmorra.
    void collect(const std::string& id, int count);
    // Fabricación (hito 10): lo que hay entre lo llevado, el botín y el almacén, y gastarlo (primero lo que está en
    // riesgo, para no vaciar el almacén). spend() no toca nada si no alcanza.
    int available(const std::string& id) const;
    bool spend(const std::string& id, int count);
    // Guarda directamente en el almacén (lo fabricado en la estación del pueblo ya está a salvo).
    void store(const std::string& id, int count) { addMaterials(secured_, id, count); }
    // Tirar lo que se lleva encima (o del botín de la mazmorra): desaparece. No toca el almacén.
    bool discard(const std::string& id, int count, bool fromDungeon);
    // Llegar a un punto seguro: lo recogido queda a salvo. Devuelve cuánto se aseguró.
    int secure();

    DeathReport die(const WorldPoint& where);
    // Tiempo de juego jugado (la bolsa caduca solo mientras se juega). Devuelve true si la bolsa acaba de caducar.
    bool tick(double playedSeconds);
    // Recoger la bolsa: su contenido vuelve a lo recogido (sigue sin asegurar). Devuelve cuánto se recuperó.
    int recoverBag();

    // ---- Mazmorra ----
    void enterDungeon();
    void reachBossDoor();
    // Botón de salida: sale asegurando el botín conseguido; la mazmorra desaparece.
    DungeonExitReport exitDungeon();

    bool inDungeon() const { return inDungeon_; }
    bool reachedBossDoor() const { return bossDoor_; }
    int attemptsLeft() const { return attemptsLeft_; }
    int attemptsMax() const { return config_.dungeonAttempts; }

    const MaterialList& carried() const { return carried_; }
    const MaterialList& dungeonLoot() const { return dungeonLoot_; }
    const MaterialList& secured() const { return secured_; }
    int unsecuredCount() const { return totalCount(carried_) + totalCount(dungeonLoot_); }
    const std::optional<RecoverableBag>& bag() const { return bag_; }
    void setBagTimeLeft(double seconds);
    const DeathConfig& config() const { return config_; }

    ExpeditionState snapshot() const;
    void restore(const ExpeditionState& state);

private:
    DeathConfig config_;
    MaterialList carried_;
    MaterialList dungeonLoot_;
    MaterialList secured_;
    std::optional<RecoverableBag> bag_;
    bool inDungeon_ = false;
    bool bossDoor_ = false;
    int attemptsLeft_ = 0;
};

} // namespace forge
