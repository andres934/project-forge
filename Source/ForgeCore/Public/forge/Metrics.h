// Registro local de eventos para métricas (GDD 1.4.3): se exporta a CSV y JSON para analizarlo.
// Sin servicios externos. Cada evento lleva tiempo, tipo, etiquetas de texto y valores numéricos.
#pragma once

#include "forge/Export.h"

#include <string>
#include <utility>
#include <vector>

namespace forge {

struct MetricEvent {
    double time = 0;  // s de juego desde el inicio de la sesión
    std::string type; // «golpe», «xp», «esquiva»…
    std::vector<std::pair<std::string, std::string>> tags;
    std::vector<std::pair<std::string, double>> values;
};

class FORGECORE_API MetricsLog {
public:
    void setEnabled(bool enabled) { enabled_ = enabled; }
    bool enabled() const { return enabled_; }
    void setSessionInfo(std::string gameVersion, std::string configProfile);

    MetricEvent& add(double time, std::string type);
    const std::vector<MetricEvent>& events() const { return events_; }
    void clear() { events_.clear(); }

    // CSV en formato largo: una fila por valor (time,type,tags,key,value), fácil de pivotar.
    std::string toCsv() const;
    std::string toJson() const;

    // Resumen rápido: suma y número de eventos de un tipo para una clave.
    double sum(const std::string& type, const std::string& key) const;
    int count(const std::string& type) const;

private:
    bool enabled_ = true;
    std::string version_;
    std::string profile_;
    std::vector<MetricEvent> events_;
};

} // namespace forge
