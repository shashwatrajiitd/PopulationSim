#include "GeoJSONParser.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>

using json = nlohmann::json;

static std::vector<glm::vec2> extract_ring(const json& ring) {
    std::vector<glm::vec2> poly;
    for (auto& pt : ring) {
        if (!pt.is_array() || pt.size() < 2) continue;
        poly.emplace_back(pt[0].get<float>(), pt[1].get<float>());
    }
    return poly;
}

void GeoJSONParser::load_countries(const std::string& path,
                                    CountryDataStore& store,
                                    const std::string& iso_property) {
    std::ifstream f(path);
    if (!f) { std::cerr << "GeoJSON not found: " << path << "\n"; return; }
    json j;
    try { f >> j; } catch (...) { std::cerr << "GeoJSON parse failed\n"; return; }

    if (!j.contains("features") || !j["features"].is_array()) {
        std::cerr << "GeoJSON missing features array: " << path << "\n";
        return;
    }

    for (auto& feature : j["features"]) {
        if (!feature.contains("properties") || !feature.contains("geometry")) continue;
        if (feature["geometry"].is_null()) continue;

        std::string code;
        if (feature["properties"].contains(iso_property))
            code = feature["properties"][iso_property].get<std::string>();
        if (code.empty()) continue;

        auto* cs = store.find(code);
        if (!cs) continue;

        auto& geom = feature["geometry"];
        if (!geom.contains("type") || !geom.contains("coordinates")) continue;
        std::string type = geom["type"].get<std::string>();

        if (type == "Polygon") {
            if (geom["coordinates"].empty()) continue;
            cs->boundary_poly = extract_ring(geom["coordinates"][0]);
        } else if (type == "MultiPolygon") {
            if (geom["coordinates"].empty()) continue;
            // Use the largest ring
            size_t best = 0;
            for (size_t i = 1; i < geom["coordinates"].size(); ++i) {
                if (geom["coordinates"][i].empty()) continue;
                if (geom["coordinates"][best].empty() ||
                    geom["coordinates"][i][0].size() > geom["coordinates"][best][0].size())
                    best = i;
            }
            if (!geom["coordinates"][best].empty())
                cs->boundary_poly = extract_ring(geom["coordinates"][best][0]);
        }
    }
}

std::vector<std::vector<glm::vec2>> GeoJSONParser::load_districts(
        const std::string& path,
        const std::string& country_code,
        const std::string& iso_property) {
    std::ifstream f(path);
    if (!f) return {};
    json j;
    try { f >> j; } catch (...) { return {}; }

    if (!j.contains("features") || !j["features"].is_array()) return {};

    std::vector<std::vector<glm::vec2>> districts;
    for (auto& feature : j["features"]) {
        if (!feature.contains("properties") || !feature.contains("geometry")) continue;
        if (feature["geometry"].is_null()) continue;

        std::string cc;
        if (feature["properties"].contains(iso_property))
            cc = feature["properties"][iso_property].get<std::string>();
        if (cc != country_code) continue;

        auto& geom = feature["geometry"];
        if (!geom.contains("type") || !geom.contains("coordinates")) continue;
        std::string type = geom["type"].get<std::string>();
        if (type == "Polygon") {
            if (!geom["coordinates"].empty())
                districts.push_back(extract_ring(geom["coordinates"][0]));
        } else if (type == "MultiPolygon") {
            for (auto& poly : geom["coordinates"])
                if (!poly.empty())
                    districts.push_back(extract_ring(poly[0]));
        }
    }
    return districts;
}
