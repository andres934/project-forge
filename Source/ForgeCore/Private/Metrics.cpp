#include "forge/Metrics.h"

#include <cstdio>
#include <sstream>

namespace forge {

namespace {

std::string escapeJson(const std::string& s) {
    std::string out;
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            default: out += c;
        }
    }
    return out;
}

std::string escapeCsv(const std::string& s) {
    if (s.find_first_of(",\"\n;") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += '"';
        out += c;
    }
    return out + "\"";
}

std::string number(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.6g", v);
    return buf;
}

std::string joinTags(const MetricEvent& e) {
    std::string s;
    for (const auto& [k, v] : e.tags) {
        if (!s.empty()) s += ';';
        s += k + "=" + v;
    }
    return s;
}

} // namespace

void MetricsLog::setSessionInfo(std::string gameVersion, std::string configProfile) {
    version_ = std::move(gameVersion);
    profile_ = std::move(configProfile);
}

MetricEvent& MetricsLog::add(double time, std::string type) {
    if (!enabled_) {
        static MetricEvent discarded;  // Desactivado: se escribe en un evento que no se guarda
        discarded = {};
        return discarded;
    }
    events_.push_back({time, std::move(type), {}, {}});
    return events_.back();
}

std::string MetricsLog::toCsv() const {
    std::ostringstream out;
    out << "version,perfil,time,type,tags,key,value\n";
    for (const MetricEvent& e : events_) {
        const std::string tags = escapeCsv(joinTags(e));
        if (e.values.empty()) {
            out << escapeCsv(version_) << ',' << escapeCsv(profile_) << ',' << number(e.time) << ',' << escapeCsv(e.type)
                << ',' << tags << ",,\n";
        }
        for (const auto& [k, v] : e.values) {
            out << escapeCsv(version_) << ',' << escapeCsv(profile_) << ',' << number(e.time) << ',' << escapeCsv(e.type)
                << ',' << tags << ',' << escapeCsv(k) << ',' << number(v) << '\n';
        }
    }
    return out.str();
}

std::string MetricsLog::toJson() const {
    std::ostringstream out;
    out << "{\"version\":\"" << escapeJson(version_) << "\",\"perfil\":\"" << escapeJson(profile_) << "\",\"eventos\":[";
    for (std::size_t i = 0; i < events_.size(); ++i) {
        const MetricEvent& e = events_[i];
        out << (i ? "," : "") << "{\"t\":" << number(e.time) << ",\"tipo\":\"" << escapeJson(e.type) << "\"";
        for (const auto& [k, v] : e.tags) out << ",\"" << escapeJson(k) << "\":\"" << escapeJson(v) << "\"";
        for (const auto& [k, v] : e.values) out << ",\"" << escapeJson(k) << "\":" << number(v);
        out << "}";
    }
    out << "]}";
    return out.str();
}

double MetricsLog::sum(const std::string& type, const std::string& key) const {
    double total = 0;
    for (const MetricEvent& e : events_) {
        if (e.type != type) continue;
        for (const auto& [k, v] : e.values) {
            if (k == key) total += v;
        }
    }
    return total;
}

int MetricsLog::count(const std::string& type) const {
    int n = 0;
    for (const MetricEvent& e : events_) n += e.type == type ? 1 : 0;
    return n;
}

} // namespace forge
