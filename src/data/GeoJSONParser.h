#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "CountryDataStore.h"

class GeoJSONParser {
public:
    // Parses country boundaries from GeoJSON, populates boundary_poly in each CountryState.
    static void load_countries(const std::string& path,
                               CountryDataStore& store,
                               const std::string& iso_property = "ADM0_A3");

    // Returns list of district polygons for a given country (for PDE drill-down).
    static std::vector<std::vector<glm::vec2>> load_districts(
        const std::string& path,
        const std::string& country_code,
        const std::string& iso_property = "adm0_a3");
};
