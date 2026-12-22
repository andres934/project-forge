// Guardado de la partida (GDD 14.4 y 14.5): solo autoguardado continuo, sin guardado manual ni recarga.
// El núcleo decide qué se guarda, cómo se escribe, cómo se migra y cuándo toca guardar; el motor solo escribe
// el archivo (de forma atómica y con copias rotativas para recuperar archivos dañados).
// Formato de texto «clave=valor», legible y fácil de comparar; lleva versión de formato y de configuración.
// Se guarda la XP acumulada, no el nivel: si cambia una curva, el nivel se recalcula al cargar.
#pragma once

#include "forge/Death.h"
#include "forge/DungeonRun.h"
#include "forge/Progression.h"
#include "forge/SmithQuest.h"
#include "forge/Trade.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace forge {

// Sube cada vez que cambia la forma del archivo; migrateSave() lleva los antiguos al formato nuevo.
constexpr int kSaveFormatVersion = 4;

struct SavedPose {
    bool valid = false;
    WorldPoint location;
    double yaw = 0;
};

struct SaveData {
    int formatVersion = kSaveFormatVersion;
    std::string configVersion;  // Versión de la configuración de balance con la que se guardó (métricas, 14.5)
    std::string gameVersion;    // «hito7»
    std::int64_t saveCount = 0;
    double playedSeconds = 0;   // Tiempo de juego jugado acumulado

    // Progresión: XP acumulada y su origen por disciplina.
    PerSkill<double> xp{};
    PerSkill<std::array<double, static_cast<std::size_t>(XpSource::Count)>> xpBySource{};
    BalanceProfile profile = BalanceProfile::Normal;

    // Armas y habilidades.
    std::string activeFamily = "guanteletes";
    std::map<std::string, int> abilityRanks;
    std::array<std::array<std::string, 8>, 2> abilitySlots{};

    // Recolección (hito 9): herramientas con su desgaste y unidades recogidas por material. Una partida anterior no
    // trae herramientas (hasTools = false) y empieza con las de bronce.
    bool hasTools = false;
    std::map<std::string, double> tools;
    std::map<std::string, int> gathered;

    // Fabricación (hito 10): equipo, lo que se lleva puesto, recetas hechas, planos y encargo del herrero.
    // Una partida nueva no trae equipo (hasGear = false) y empieza con los guanteletes de bronce.
    bool hasGear = false;
    std::vector<GearItem> gear;
    Loadout loadout;
    CraftLog crafting;
    SmithQuest smith;

    // Inventario y comercio (hito 11): suministros, monedas, existencias del comerciante y conjuntos guardados.
    Supplies supplies;
    TradeState trade;
    PresetList presets{};

    // Salida en curso: materiales, bolsa recuperable y mazmorra.
    ExpeditionState expedition;
    // Mazmorra en curso (semilla y salas limpias, hito 13) o lo que falta para que se abra la grieta.
    DungeonRunState dungeon;
    // Dónde estaba el personaje (caído: donde va a reaparecer).
    SavedPose pose;

    // Claves que esta versión no entiende (de una disciplina u objeto retirados): se conservan tal cual y se
    // vuelven a escribir, para no borrar nada en silencio (14.5).
    std::map<std::string, std::string> unknown;
};

// Copia el estado de la progresión en la partida y al revés.
FORGECORE_API void storeProgression(SaveData& save, const Progression& p);
FORGECORE_API void loadProgression(const SaveData& save, Progression& p);

FORGECORE_API std::string serializeSave(const SaveData& save);

enum class LoadStatus {
    Ok,
    Migrated,       // Venía de un formato anterior y se ha convertido
    Empty,          // Archivo vacío o inexistente: partida nueva
    Corrupt,        // Suma de control incorrecta o archivo cortado: probar la copia de seguridad
    TooNew          // Formato de una versión posterior del juego: no se toca
};
FORGECORE_API const char* loadStatusName(LoadStatus s);

struct LoadResult {
    LoadStatus status = LoadStatus::Empty;
    SaveData data;
    int formatFound = 0;
    std::vector<std::string> warnings;  // Claves desconocidas, habilidades retiradas…
    bool usable() const { return status == LoadStatus::Ok || status == LoadStatus::Migrated; }
};

FORGECORE_API LoadResult parseSave(const std::string& text);

// Suma de control FNV-1a de 64 bits (detecta archivos cortados o dañados; no es seguridad).
FORGECORE_API std::uint64_t saveChecksum(const std::string& body);

// ---- Cuándo guardar (14.4) ----

enum class SaveTrigger {
    Interval,      // Cada pocos minutos
    LevelUp,
    Death,
    DungeonEnter,
    DungeonExit,
    ZoneChange,
    Craft,
    Trade,
    BagRecovered,
    Secured,       // Llegar al pueblo y asegurar lo recogido
    Quit,          // Al salir del juego: siempre
    Count
};
FORGECORE_API const char* saveTriggerName(SaveTrigger t);

struct AutosaveConfig {
    double intervalSeconds = 120;  // Guardado periódico
    // Mínimo entre dos guardados por evento: en un combate pueden subir tres disciplinas seguidas y basta un guardado.
    double minEventGapSeconds = 3;
};

// Lleva la cuenta: el motor le avisa de los eventos y del tiempo, y pregunta si toca escribir.
class FORGECORE_API AutosaveScheduler {
public:
    explicit AutosaveScheduler(AutosaveConfig config = {}) : config_(config) {}

    void request(SaveTrigger trigger);
    void tick(double dt);
    // Devuelve true si toca guardar ahora (y por qué); el motor guarda y llama a saved().
    bool due(SaveTrigger& why) const;
    void saved();

    double sinceLastSave() const { return sinceSave_; }
    const AutosaveConfig& config() const { return config_; }

private:
    AutosaveConfig config_;
    double sinceSave_ = 0;
    bool pending_ = false;
    SaveTrigger pendingTrigger_ = SaveTrigger::Interval;
};

} // namespace forge
