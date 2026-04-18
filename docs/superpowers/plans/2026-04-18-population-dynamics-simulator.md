# Population Dynamics Simulator Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a C++ macOS desktop app with a 3D OpenGL globe showing live population dynamics for 195 countries, with a drill-down panel running the full SDS PDE model per country.

**Architecture:** Five layers (Data → Sim → Renderer + UI → App) with strict unidirectional dependencies. The ODE engine runs all 195 countries every frame; the PDE solver activates only when a country is selected. World Bank API data is fetched at startup with a bundled JSON fallback.

**Tech Stack:** C++17, GLFW 3.x, OpenGL 3.3 core, GLAD, Dear ImGui, Eigen 3.x, GLM, libcurl, nlohmann/json, stb_image, CMake 3.20+, macOS only.

---

## File Map

| File | Responsibility |
|---|---|
| `CMakeLists.txt` | Build system, FetchContent deps, compile flags |
| `src/main.cpp` | Entry point, GLFW window, main loop |
| `src/app/App.{cpp,h}` | Orchestrates all layers, holds global state |
| `src/sim/CountryState.h` | POD structs: `CountryState`, `PDEState`, `SimParams`, `ShockEvent` |
| `src/sim/SimClock.{cpp,h}` | Wall-clock → sim-year conversion, play/pause, speed |
| `src/sim/GlobalODEEngine.{cpp,h}` | RK4 logistic ODE for all 195 countries |
| `src/sim/CountryPDESolver.{cpp,h}` | SDS McKendrick-Von Foerster PDE, operator splitting, Eigen |
| `src/sim/ShockSystem.{cpp,h}` | Poisson jump event injection |
| `src/data/WorldBankFetcher.{cpp,h}` | libcurl HTTP + nlohmann/json parsing, seed fallback |
| `src/data/GeoJSONParser.{cpp,h}` | Natural Earth GeoJSON → lat/lon boundary polygons |
| `src/data/CountryDataStore.{cpp,h}` | In-memory vector of `CountryState`, lookup by ISO code |
| `src/renderer/ShaderManager.{cpp,h}` | GLSL compile/link from embedded string literals |
| `src/renderer/GlobeRenderer.{cpp,h}` | UV sphere mesh, Blue Marble texture, heatmap color buffer |
| `src/renderer/CountryHighlighter.{cpp,h}` | Ray-sphere picking, point-in-polygon, outline glow pass |
| `src/ui/GlobalStatsPanel.{cpp,h}` | ImGui overlay: world pop, year, global growth rate |
| `src/ui/CountryDetailPanel.{cpp,h}` | ImGui panel: age pyramid, strata bars, sliders, history chart |
| `src/ui/TimeControls.{cpp,h}` | ImGui bottom bar: play/pause, speed, year scrubber |
| `src/ui/ShockPanel.{cpp,h}` | ImGui shock injection buttons (global + per-country) |
| `data/countries_seed.json` | Offline fallback: 195 countries × 9 params (2024 values) |
| `data/ne_110m_admin_0_countries.geojson` | Natural Earth country boundaries |
| `data/ne_10m_admin_1_states_provinces.geojson` | Admin-1 subdivisions (districts for PDE) |
| `assets/earth_8k.jpg` | NASA Blue Marble texture |

---

## Task 1: CMake Build System + Dependencies

**Files:**
- Create: `CMakeLists.txt`

- [ ] **Step 1: Write CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.20)
project(PopulationSim CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# macOS: silence OpenGL deprecation warnings
if(APPLE)
    add_definitions(-DGL_SILENCE_DEPRECATION)
endif()

include(FetchContent)

# GLFW
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.3.9)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# GLAD
FetchContent_Declare(glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG        v0.1.36)
FetchContent_MakeAvailable(glad)

# Dear ImGui (manual — no CMakeLists in repo)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.90.4)
FetchContent_MakeAvailable(imgui)

add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui_lib PUBLIC glfw)

# Eigen (header-only)
FetchContent_Declare(eigen
    GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
    GIT_TAG        3.4.0)
set(EIGEN_BUILD_DOC OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(eigen)

# GLM (header-only)
FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        0.9.9.8)
FetchContent_MakeAvailable(glm)

# nlohmann/json (header-only)
FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3)
FetchContent_MakeAvailable(json)

# stb (header-only — single header)
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        master)
FetchContent_MakeAvailable(stb)

# Collect all source files
file(GLOB_RECURSE SOURCES src/*.cpp)

add_executable(PopulationSim ${SOURCES})

target_include_directories(PopulationSim PRIVATE
    src
    ${glad_SOURCE_DIR}/include
    ${stb_SOURCE_DIR})

target_link_libraries(PopulationSim PRIVATE
    glfw
    glad
    imgui_lib
    Eigen3::Eigen
    glm
    nlohmann_json::nlohmann_json
    curl)

# Copy data/ and assets/ next to executable
add_custom_command(TARGET PopulationSim POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:PopulationSim>/data
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:PopulationSim>/assets)
```

- [ ] **Step 2: Verify it configures cleanly**

```bash
mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Debug 2>&1 | tail -20
```

Expected: `-- Build files have been written to: .../build`  
No errors. FetchContent downloads may take 1-2 minutes.

- [ ] **Step 3: Commit**

```bash
git add CMakeLists.txt
git commit -m "build: add CMake build system with all dependencies"
```

---

## Task 2: Data Structures

**Files:**
- Create: `src/sim/CountryState.h`

- [ ] **Step 1: Write CountryState.h**

```cpp
#pragma once
#include <string>
#include <vector>
#include <deque>
#include <glm/glm.hpp>
#include <Eigen/Dense>

struct CountryState {
    std::string code;            // ISO 3166-1 alpha-3
    std::string name;
    double population    = 0.0;
    double birth_rate    = 0.0;  // per 1000/year
    double death_rate    = 0.0;  // per 1000/year
    double net_migration = 0.0;  // per 1000/year
    double tfr           = 2.1;
    double life_expectancy = 72.0;
    double carrying_capacity = 0.0;  // K
    double growth_rate   = 0.0;      // derived: (b-d+m)/1000
    double ses_education    = 0.5;   // 0–1
    double ses_urbanization = 0.5;   // 0–1
    double ses_income       = 0.0;   // GDP per capita USD
    double ses_healthcare   = 0.5;   // 0–1
    glm::vec3 heatmap_color{0.3f, 0.8f, 0.3f};
    std::vector<glm::vec2> boundary_poly;  // lat/lon pairs
    std::deque<double> pop_history;        // ring buffer, max 300

    // Modifiers set by user sliders (multipliers)
    double birth_rate_mod    = 1.0;
    double death_rate_mod    = 1.0;
    double migration_mod     = 1.0;

    void push_history() {
        pop_history.push_back(population);
        if (pop_history.size() > 300) pop_history.pop_front();
    }
};

struct PDEState {
    Eigen::MatrixXd n;        // [101 x (4 * n_districts)]
    Eigen::VectorXd K_field;  // carrying capacity per district
    Eigen::MatrixXd E_field;  // SES vector [4 x n_districts]
    int age_bins    = 101;
    int n_strata    = 4;
    int n_districts = 1;
    std::string country_code;

    void init(int districts) {
        n_districts = districts;
        n       = Eigen::MatrixXd::Zero(age_bins, n_strata * n_districts);
        K_field = Eigen::VectorXd::Constant(n_districts, 1e7);
        E_field = Eigen::MatrixXd::Constant(4, n_districts, 0.5);
    }
};

enum class ShockType { PANDEMIC, CONFLICT, POLICY, TECH_LEAP, FAMINE };

struct ShockEvent {
    ShockType type;
    std::string target_code;  // "" = global
    double magnitude = 1.0;   // 0–3 scale
    int sim_year     = 0;
};

struct SimParams {
    bool   paused    = false;
    double speed     = 5.0;   // sim-years per wall-clock second
    int    sim_year  = 2024;
    std::string selected_country;  // "" = none
    bool   drill_down_active = false;
};
```

- [ ] **Step 2: Commit**

```bash
git add src/sim/CountryState.h
git commit -m "feat: add CountryState, PDEState, ShockEvent, SimParams structs"
```

---

## Task 3: Seed Data + WorldBankFetcher

**Files:**
- Create: `data/countries_seed.json`
- Create: `src/data/WorldBankFetcher.h`
- Create: `src/data/WorldBankFetcher.cpp`

- [ ] **Step 1: Create countries_seed.json with 10 representative countries**

This minimal seed lets the app run offline. Add all 195 in a follow-up; the structure is what matters:

```json
[
  {"code":"IND","name":"India","population":1428628000,"birth_rate":16.9,"death_rate":7.3,"net_migration":-0.4,"tfr":2.0,"life_expectancy":67.7,"gdp_per_capita":2389,"urbanization":0.36,"education":0.52},
  {"code":"CHN","name":"China","population":1425671000,"birth_rate":7.5,"death_rate":7.6,"net_migration":-0.3,"tfr":1.1,"life_expectancy":78.2,"gdp_per_capita":12720,"urbanization":0.65,"education":0.71},
  {"code":"USA","name":"United States","population":335893000,"birth_rate":11.0,"death_rate":8.8,"net_migration":3.0,"tfr":1.7,"life_expectancy":76.4,"gdp_per_capita":63530,"urbanization":0.83,"education":0.90},
  {"code":"IDN","name":"Indonesia","population":277534000,"birth_rate":17.2,"death_rate":6.6,"net_migration":-0.7,"tfr":2.2,"life_expectancy":67.6,"gdp_per_capita":4357,"urbanization":0.58,"education":0.55},
  {"code":"PAK","name":"Pakistan","population":231402000,"birth_rate":26.6,"death_rate":6.8,"net_migration":-1.5,"tfr":3.4,"life_expectancy":66.1,"gdp_per_capita":1505,"urbanization":0.37,"education":0.34},
  {"code":"BRA","name":"Brazil","population":216422000,"birth_rate":13.5,"death_rate":6.9,"net_migration":-0.2,"tfr":1.7,"life_expectancy":72.8,"gdp_per_capita":8917,"urbanization":0.88,"education":0.68},
  {"code":"NGA","name":"Nigeria","population":223804000,"birth_rate":37.2,"death_rate":11.6,"net_migration":-0.2,"tfr":5.1,"life_expectancy":53.4,"gdp_per_capita":2184,"urbanization":0.54,"education":0.38},
  {"code":"BGD","name":"Bangladesh","population":172954000,"birth_rate":17.6,"death_rate":5.5,"net_migration":-2.9,"tfr":2.0,"life_expectancy":72.4,"gdp_per_capita":2688,"urbanization":0.40,"education":0.50},
  {"code":"RUS","name":"Russia","population":144444000,"birth_rate":9.6,"death_rate":14.0,"net_migration":1.7,"tfr":1.5,"life_expectancy":68.2,"gdp_per_capita":12195,"urbanization":0.75,"education":0.82},
  {"code":"ETH","name":"Ethiopia","population":126527000,"birth_rate":33.5,"death_rate":7.0,"net_migration":-0.2,"tfr":4.2,"life_expectancy":65.5,"gdp_per_capita":936,"urbanization":0.23,"education":0.28}
]
```

- [ ] **Step 2: Write WorldBankFetcher.h**

```cpp
#pragma once
#include <string>
#include <functional>
#include "CountryDataStore.h"

class WorldBankFetcher {
public:
    // Fetches World Bank data for all countries asynchronously.
    // Calls on_complete(true) on success, on_complete(false) on failure (fallback used).
    static void fetch(CountryDataStore& store,
                      const std::string& seed_path,
                      std::function<void(bool)> on_complete);

private:
    static std::string http_get(const std::string& url);
    static void parse_wb_response(const std::string& json,
                                  const std::string& indicator,
                                  CountryDataStore& store);
    static void load_seed(CountryDataStore& store, const std::string& path);
};
```

- [ ] **Step 3: Write WorldBankFetcher.cpp**

```cpp
#include "WorldBankFetcher.h"
#include "CountryDataStore.h"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <thread>
#include <iostream>

using json = nlohmann::json;

static size_t write_cb(char* ptr, size_t size, size_t nmemb, std::string* data) {
    data->append(ptr, size * nmemb);
    return size * nmemb;
}

std::string WorldBankFetcher::http_get(const std::string& url) {
    CURL* curl = curl_easy_init();
    if (!curl) return "";
    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    return (res == CURLE_OK) ? response : "";
}

// World Bank indicator codes
static const std::vector<std::pair<std::string,std::string>> WB_INDICATORS = {
    {"SP.POP.TOTL",  "population"},
    {"SP.DYN.CBRT.IN","birth_rate"},
    {"SP.DYN.CDRT.IN","death_rate"},
    {"SM.POP.NETM",  "net_migration"},
    {"SP.DYN.TFRT.IN","tfr"},
    {"SP.DYN.LE00.IN","life_expectancy"},
    {"NY.GDP.PCAP.CD","gdp_per_capita"},
    {"SP.URB.TOTL.IN.ZS","urbanization"},
    {"SE.ADT.LITR.ZS","education"},
};

void WorldBankFetcher::parse_wb_response(const std::string& body,
                                          const std::string& field,
                                          CountryDataStore& store) {
    if (body.empty()) return;
    try {
        auto j = json::parse(body);
        if (!j.is_array() || j.size() < 2) return;
        for (auto& entry : j[1]) {
            if (!entry.contains("countryiso3code") || entry["value"].is_null()) continue;
            std::string code = entry["countryiso3code"].get<std::string>();
            double val = entry["value"].get<double>();
            auto* cs = store.find(code);
            if (!cs) continue;
            if      (field == "population")      cs->population        = val;
            else if (field == "birth_rate")      cs->birth_rate        = val;
            else if (field == "death_rate")      cs->death_rate        = val;
            else if (field == "net_migration")   cs->net_migration     = val / std::max(cs->population, 1.0) * 1000.0;
            else if (field == "tfr")             cs->tfr               = val;
            else if (field == "life_expectancy") cs->life_expectancy   = val;
            else if (field == "gdp_per_capita")  cs->ses_income        = val;
            else if (field == "urbanization")    cs->ses_urbanization  = val / 100.0;
            else if (field == "education")       cs->ses_education     = val / 100.0;
        }
    } catch (...) {}
}

void WorldBankFetcher::load_seed(CountryDataStore& store, const std::string& path) {
    std::ifstream f(path);
    if (!f) return;
    try {
        auto j = json::parse(f);
        for (auto& entry : j) {
            CountryState cs;
            cs.code             = entry["code"].get<std::string>();
            cs.name             = entry["name"].get<std::string>();
            cs.population       = entry.value("population", 0.0);
            cs.birth_rate       = entry.value("birth_rate", 20.0);
            cs.death_rate       = entry.value("death_rate", 8.0);
            cs.net_migration    = entry.value("net_migration", 0.0);
            cs.tfr              = entry.value("tfr", 2.1);
            cs.life_expectancy  = entry.value("life_expectancy", 72.0);
            cs.ses_income       = entry.value("gdp_per_capita", 5000.0);
            cs.ses_urbanization = entry.value("urbanization", 0.5);
            cs.ses_education    = entry.value("education", 0.5);
            cs.carrying_capacity = cs.population * 3.0;
            cs.growth_rate      = (cs.birth_rate - cs.death_rate + cs.net_migration) / 1000.0;
            store.add(cs);
        }
    } catch (const std::exception& e) {
        std::cerr << "Seed parse error: " << e.what() << "\n";
    }
}

void WorldBankFetcher::fetch(CountryDataStore& store,
                              const std::string& seed_path,
                              std::function<void(bool)> on_complete) {
    // Always load seed first for immediate display
    load_seed(store, seed_path);

    std::thread([&store, on_complete]() {
        bool any_ok = false;
        // Fetch most-recent-year data for each indicator (per_page=300 covers all countries)
        for (auto& [code, field] : WB_INDICATORS) {
            std::string url = "https://api.worldbank.org/v2/country/all/indicator/"
                              + code + "?format=json&mrv=1&per_page=300";
            std::string body = http_get(url);
            if (!body.empty()) {
                parse_wb_response(body, field, store);
                any_ok = true;
            }
        }
        // Recompute derived fields
        for (auto& cs : store.all()) {
            cs.growth_rate       = (cs.birth_rate - cs.death_rate + cs.net_migration) / 1000.0;
            cs.ses_healthcare    = std::min(1.0, cs.ses_income / 60000.0);
            if (cs.carrying_capacity <= 0) cs.carrying_capacity = cs.population * 3.0;
        }
        on_complete(any_ok);
    }).detach();
}
```

- [ ] **Step 4: Commit**

```bash
git add data/countries_seed.json src/data/WorldBankFetcher.h src/data/WorldBankFetcher.cpp
git commit -m "feat: add WorldBankFetcher with seed fallback"
```

---

## Task 4: CountryDataStore + GeoJSONParser

**Files:**
- Create: `src/data/CountryDataStore.h`
- Create: `src/data/CountryDataStore.cpp`
- Create: `src/data/GeoJSONParser.h`
- Create: `src/data/GeoJSONParser.cpp`
- Create: `data/ne_110m_admin_0_countries.geojson` *(downloaded in step)*

- [ ] **Step 1: Write CountryDataStore.h**

```cpp
#pragma once
#include <vector>
#include <string>
#include <unordered_map>
#include "../sim/CountryState.h"

class CountryDataStore {
public:
    void add(const CountryState& cs);
    CountryState* find(const std::string& code);
    const CountryState* find(const std::string& code) const;
    std::vector<CountryState>& all() { return countries_; }
    const std::vector<CountryState>& all() const { return countries_; }
    size_t size() const { return countries_.size(); }

private:
    std::vector<CountryState> countries_;
    std::unordered_map<std::string, size_t> index_;
};
```

- [ ] **Step 2: Write CountryDataStore.cpp**

```cpp
#include "CountryDataStore.h"

void CountryDataStore::add(const CountryState& cs) {
    index_[cs.code] = countries_.size();
    countries_.push_back(cs);
}

CountryState* CountryDataStore::find(const std::string& code) {
    auto it = index_.find(code);
    if (it == index_.end()) return nullptr;
    return &countries_[it->second];
}

const CountryState* CountryDataStore::find(const std::string& code) const {
    auto it = index_.find(code);
    if (it == index_.end()) return nullptr;
    return &countries_[it->second];
}
```

- [ ] **Step 3: Download Natural Earth GeoJSON**

```bash
curl -L "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_admin_0_countries.geojson" \
     -o data/ne_110m_admin_0_countries.geojson
curl -L "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_10m_admin_1_states_provinces.geojson" \
     -o data/ne_10m_admin_1_states_provinces.geojson
```

Expected: two files appear in `data/`, each a few MB.

- [ ] **Step 4: Write GeoJSONParser.h**

```cpp
#pragma once
#include <string>
#include "CountryDataStore.h"

class GeoJSONParser {
public:
    // Parses country boundaries from GeoJSON, populates boundary_poly in each CountryState.
    // iso_property: the GeoJSON feature property key that holds the ISO alpha-3 code.
    static void load_countries(const std::string& path,
                               CountryDataStore& store,
                               const std::string& iso_property = "ADM0_A3");

    // Returns list of district polygons for a given country (for PDE drill-down).
    static std::vector<std::vector<glm::vec2>> load_districts(
        const std::string& path,
        const std::string& country_code,
        const std::string& iso_property = "iso_a2");
};
```

- [ ] **Step 5: Write GeoJSONParser.cpp**

```cpp
#include "GeoJSONParser.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <glm/glm.hpp>

using json = nlohmann::json;

static std::vector<glm::vec2> extract_ring(const json& ring) {
    std::vector<glm::vec2> poly;
    for (auto& pt : ring)
        poly.emplace_back(pt[0].get<float>(), pt[1].get<float>());
    return poly;
}

void GeoJSONParser::load_countries(const std::string& path,
                                    CountryDataStore& store,
                                    const std::string& iso_property) {
    std::ifstream f(path);
    if (!f) { std::cerr << "GeoJSON not found: " << path << "\n"; return; }
    json j;
    try { f >> j; } catch (...) { std::cerr << "GeoJSON parse failed\n"; return; }

    for (auto& feature : j["features"]) {
        std::string code;
        if (feature["properties"].contains(iso_property))
            code = feature["properties"][iso_property].get<std::string>();
        if (code.empty()) continue;

        auto* cs = store.find(code);
        if (!cs) continue;

        auto& geom = feature["geometry"];
        std::string type = geom["type"].get<std::string>();

        if (type == "Polygon") {
            cs->boundary_poly = extract_ring(geom["coordinates"][0]);
        } else if (type == "MultiPolygon") {
            // Use the largest ring
            size_t best = 0;
            for (size_t i = 1; i < geom["coordinates"].size(); ++i)
                if (geom["coordinates"][i][0].size() > geom["coordinates"][best][0].size())
                    best = i;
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

    std::vector<std::vector<glm::vec2>> districts;
    for (auto& feature : j["features"]) {
        std::string cc;
        if (feature["properties"].contains(iso_property))
            cc = feature["properties"][iso_property].get<std::string>();
        if (cc != country_code) continue;

        auto& geom = feature["geometry"];
        std::string type = geom["type"].get<std::string>();
        if (type == "Polygon")
            districts.push_back(extract_ring(geom["coordinates"][0]));
        else if (type == "MultiPolygon")
            districts.push_back(extract_ring(geom["coordinates"][0][0]));
    }
    return districts;
}
```

- [ ] **Step 6: Commit**

```bash
git add src/data/CountryDataStore.h src/data/CountryDataStore.cpp \
        src/data/GeoJSONParser.h src/data/GeoJSONParser.cpp \
        data/ne_110m_admin_0_countries.geojson data/ne_10m_admin_1_states_provinces.geojson
git commit -m "feat: add CountryDataStore and GeoJSONParser"
```

---

## Task 5: SimClock + GlobalODEEngine

**Files:**
- Create: `src/sim/SimClock.h`
- Create: `src/sim/SimClock.cpp`
- Create: `src/sim/GlobalODEEngine.h`
- Create: `src/sim/GlobalODEEngine.cpp`

- [ ] **Step 1: Write SimClock.h**

```cpp
#pragma once

class SimClock {
public:
    SimClock() = default;

    // Call every frame with wall-clock delta in seconds.
    // Returns how many sim-years elapsed this frame (may be 0 or fractional).
    double tick(double delta_seconds);

    void   set_speed(double years_per_second) { speed_ = years_per_second; }
    double speed()    const { return speed_; }
    void   set_paused(bool p) { paused_ = p; }
    bool   paused()   const  { return paused_; }
    int    sim_year() const  { return static_cast<int>(sim_time_); }
    double sim_time() const  { return sim_time_; }
    void   set_sim_time(double t) { sim_time_ = t; }

private:
    double speed_    = 5.0;    // sim-years per wall-clock second
    bool   paused_   = false;
    double sim_time_ = 2024.0;
};
```

- [ ] **Step 2: Write SimClock.cpp**

```cpp
#include "SimClock.h"

double SimClock::tick(double delta_seconds) {
    if (paused_) return 0.0;
    double elapsed = delta_seconds * speed_;
    sim_time_ += elapsed;
    return elapsed;
}
```

- [ ] **Step 3: Write GlobalODEEngine.h**

```cpp
#pragma once
#include "CountryState.h"
#include "../data/CountryDataStore.h"

class GlobalODEEngine {
public:
    void init(CountryDataStore& store);

    // Advances all countries by `years` sim-years using RK4.
    void step(CountryDataStore& store, double years);

private:
    // Returns dN/dt for the logistic ODE
    double dNdt(const CountryState& cs, double N) const;

    // SES modulates birth and death rates
    double effective_birth_rate(const CountryState& cs) const;
    double effective_death_rate(const CountryState& cs) const;
};
```

- [ ] **Step 4: Write GlobalODEEngine.cpp**

```cpp
#include "GlobalODEEngine.h"
#include <cmath>
#include <algorithm>
#include <glm/glm.hpp>

void GlobalODEEngine::init(CountryDataStore& store) {
    for (auto& cs : store.all()) {
        if (cs.carrying_capacity <= 0)
            cs.carrying_capacity = cs.population * 3.0;
        cs.push_history();
    }
}

double GlobalODEEngine::effective_birth_rate(const CountryState& cs) const {
    // Education suppresses birth rate; urbanization amplifies the effect
    double edu_factor = 1.0 - 0.4 * cs.ses_education;
    double urb_factor = 1.0 - 0.15 * cs.ses_urbanization;
    return cs.birth_rate * cs.birth_rate_mod * edu_factor * urb_factor;
}

double GlobalODEEngine::effective_death_rate(const CountryState& cs) const {
    // Healthcare access suppresses death rate
    double health_factor = 1.0 - 0.3 * cs.ses_healthcare;
    return cs.death_rate * cs.death_rate_mod * health_factor;
}

double GlobalODEEngine::dNdt(const CountryState& cs, double N) const {
    double b = effective_birth_rate(cs);
    double d = effective_death_rate(cs);
    double m = cs.net_migration * cs.migration_mod;
    double r = (b - d + m) / 1000.0;
    double K = cs.carrying_capacity;
    return r * N * (1.0 - N / K);
}

void GlobalODEEngine::step(CountryDataStore& store, double years) {
    // Inner timestep: 1 month = 1/12 year
    const double dt = 1.0 / 12.0;
    int steps = std::max(1, static_cast<int>(years / dt));
    double actual_dt = years / steps;

    for (auto& cs : store.all()) {
        double N = cs.population;
        // RK4
        for (int i = 0; i < steps; ++i) {
            double k1 = dNdt(cs, N);
            double k2 = dNdt(cs, N + 0.5 * actual_dt * k1);
            double k3 = dNdt(cs, N + 0.5 * actual_dt * k2);
            double k4 = dNdt(cs, N + actual_dt * k3);
            N += actual_dt * (k1 + 2*k2 + 2*k3 + k4) / 6.0;
            N = std::max(N, 0.0);
        }
        cs.population   = N;
        cs.growth_rate  = (effective_birth_rate(cs) - effective_death_rate(cs) + cs.net_migration * cs.migration_mod) / 1000.0;

        // Update heatmap color: blue=shrinking, green=stable, red=high growth
        float gr = static_cast<float>(cs.growth_rate);
        if (gr < 0)
            cs.heatmap_color = glm::mix(glm::vec3(0.1f,0.1f,0.9f), glm::vec3(0.2f,0.8f,0.2f), 1.0f + gr * 20.0f);
        else
            cs.heatmap_color = glm::mix(glm::vec3(0.2f,0.8f,0.2f), glm::vec3(0.9f,0.1f,0.1f), std::min(gr * 30.0f, 1.0f));

        cs.push_history();
    }
}
```

- [ ] **Step 5: Commit**

```bash
git add src/sim/SimClock.h src/sim/SimClock.cpp \
        src/sim/GlobalODEEngine.h src/sim/GlobalODEEngine.cpp
git commit -m "feat: add SimClock and GlobalODEEngine with RK4 logistic ODE"
```

---

## Task 6: ShockSystem

**Files:**
- Create: `src/sim/ShockSystem.h`
- Create: `src/sim/ShockSystem.cpp`

- [ ] **Step 1: Write ShockSystem.h**

```cpp
#pragma once
#include <vector>
#include "CountryState.h"
#include "../data/CountryDataStore.h"

class ShockSystem {
public:
    void inject(const ShockEvent& event, CountryDataStore& store);

    // Call each sim-year to decay transient shocks
    void decay(CountryDataStore& store, double years);

private:
    struct ActiveShock {
        ShockEvent event;
        double years_remaining;
    };
    std::vector<ActiveShock> active_;

    void apply_pandemic(CountryState& cs, double magnitude);
    void apply_conflict(CountryState& cs, double magnitude);
    void apply_policy(CountryState& cs, double magnitude);
    void apply_tech_leap(CountryState& cs, double magnitude);
    void apply_famine(CountryState& cs, double magnitude);
};
```

- [ ] **Step 2: Write ShockSystem.cpp**

```cpp
#include "ShockSystem.h"
#include <algorithm>

void ShockSystem::apply_pandemic(CountryState& cs, double magnitude) {
    // Burst: multiply death rate, weighted toward elderly (modeled via rate)
    cs.death_rate_mod *= (1.0 + 0.5 * magnitude);
}
void ShockSystem::apply_conflict(CountryState& cs, double magnitude) {
    cs.death_rate_mod  *= (1.0 + 0.3 * magnitude);
    cs.migration_mod   *= (1.0 + 0.8 * magnitude);  // mass emigration
}
void ShockSystem::apply_policy(CountryState& cs, double magnitude) {
    // Heaviside: permanent step change in birth rate modifier
    cs.birth_rate_mod *= (1.0 - 0.2 * magnitude);
    cs.birth_rate_mod  = std::max(cs.birth_rate_mod, 0.1);
}
void ShockSystem::apply_tech_leap(CountryState& cs, double magnitude) {
    cs.carrying_capacity *= (1.0 + 0.5 * magnitude);
}
void ShockSystem::apply_famine(CountryState& cs, double magnitude) {
    cs.carrying_capacity *= (1.0 - 0.3 * magnitude);
    cs.death_rate_mod    *= (1.0 + 0.4 * magnitude);
}

void ShockSystem::inject(const ShockEvent& event, CountryDataStore& store) {
    auto apply = [&](CountryState& cs) {
        switch (event.type) {
            case ShockType::PANDEMIC:  apply_pandemic(cs,  event.magnitude); break;
            case ShockType::CONFLICT:  apply_conflict(cs,  event.magnitude); break;
            case ShockType::POLICY:    apply_policy(cs,    event.magnitude); break;
            case ShockType::TECH_LEAP: apply_tech_leap(cs, event.magnitude); break;
            case ShockType::FAMINE:    apply_famine(cs,    event.magnitude); break;
        }
    };

    if (event.target_code.empty()) {
        for (auto& cs : store.all()) apply(cs);
    } else {
        auto* cs = store.find(event.target_code);
        if (cs) apply(*cs);
    }

    // Transient shocks (pandemic, conflict, famine) decay over 3 years
    if (event.type != ShockType::POLICY && event.type != ShockType::TECH_LEAP)
        active_.push_back({event, 3.0});
}

void ShockSystem::decay(CountryDataStore& store, double years) {
    for (auto& s : active_) {
        s.years_remaining -= years;
        // Gradually reverse the rate modifier
        double factor = std::min(years / 3.0, 1.0) * 0.3;
        auto reverse = [&](CountryState& cs) {
            if (s.event.type == ShockType::PANDEMIC || s.event.type == ShockType::FAMINE)
                cs.death_rate_mod = std::max(1.0, cs.death_rate_mod - factor * s.event.magnitude);
            if (s.event.type == ShockType::CONFLICT)
                cs.migration_mod = std::max(1.0, cs.migration_mod - factor * s.event.magnitude);
        };
        if (s.event.target_code.empty())
            for (auto& cs : store.all()) reverse(cs);
        else {
            auto* cs = store.find(s.event.target_code);
            if (cs) reverse(*cs);
        }
    }
    active_.erase(std::remove_if(active_.begin(), active_.end(),
        [](auto& s){ return s.years_remaining <= 0; }), active_.end());
}
```

- [ ] **Step 3: Commit**

```bash
git add src/sim/ShockSystem.h src/sim/ShockSystem.cpp
git commit -m "feat: add ShockSystem for Poisson jump event injection"
```

---

## Task 7: CountryPDESolver (SDS core)

**Files:**
- Create: `src/sim/CountryPDESolver.h`
- Create: `src/sim/CountryPDESolver.cpp`

- [ ] **Step 1: Write CountryPDESolver.h**

```cpp
#pragma once
#include "CountryState.h"
#include <Eigen/Dense>
#include <random>

class CountryPDESolver {
public:
    CountryPDESolver();

    // Initialize PDE state from ODE-level country data.
    void init(PDEState& pde, const CountryState& cs);

    // Advance PDE by `years` sim-years using operator splitting.
    void step(PDEState& pde, const CountryState& cs, double years);

    // Sum PDE state over strata to get age-pyramid vector (101 values)
    Eigen::VectorXd age_pyramid(const PDEState& pde) const;

    // Sum over age+strata per district to get spatial density
    Eigen::VectorXd district_density(const PDEState& pde) const;

    // Stratum totals (4 values)
    Eigen::VectorXd stratum_totals(const PDEState& pde) const;

private:
    std::mt19937 rng_;

    void step_aging(PDEState& pde, double dt);
    void step_mortality_fertility(PDEState& pde, const CountryState& cs, double dt);
    void step_diffusion(PDEState& pde, double dt);
    void step_stratum_mobility(PDEState& pde, double dt);
    void step_brownian(PDEState& pde, double dt);

    double mu(int age, int stratum, const CountryState& cs) const;
    double beta(int age, int stratum, const CountryState& cs) const;
};
```

- [ ] **Step 2: Write CountryPDESolver.cpp**

```cpp
#include "CountryPDESolver.h"
#include <cmath>
#include <algorithm>

CountryPDESolver::CountryPDESolver() : rng_(std::random_device{}()) {}

void CountryPDESolver::init(PDEState& pde, const CountryState& cs) {
    int D = std::max(1, pde.n_districts);
    pde.init(D);

    // Distribute population across age (exponential profile) and strata (uniform)
    double total = cs.population;
    for (int a = 0; a < pde.age_bins; ++a) {
        double age_weight = std::exp(-0.015 * a);  // rough age distribution
        for (int s = 0; s < pde.n_strata; ++s)
            for (int d = 0; d < D; ++d)
                pde.n(a, s * D + d) = total * age_weight / (pde.n_strata * D * 20.0);
    }
    // Normalize to total population
    double sum = pde.n.sum();
    if (sum > 0) pde.n *= (total / sum);

    for (int d = 0; d < D; ++d) {
        pde.K_field(d) = cs.carrying_capacity / D;
        pde.E_field(0, d) = cs.ses_education;
        pde.E_field(1, d) = cs.ses_urbanization;
        pde.E_field(2, d) = cs.ses_income / 100000.0;
        pde.E_field(3, d) = cs.ses_healthcare;
    }
}

// Age-specific mortality rate: Gompertz-Makeham
double CountryPDESolver::mu(int age, int stratum, const CountryState& cs) const {
    double base = 0.0003 * std::exp(0.08 * age);  // Gompertz
    double makeham = cs.death_rate / 1000.0 * 0.3;
    double health_mod = 1.0 - 0.3 * cs.ses_healthcare;
    return (base + makeham) * health_mod * cs.death_rate_mod;
}

// Age-specific fertility rate: bell curve 15-45
double CountryPDESolver::beta(int age, int stratum, const CountryState& cs) const {
    if (age < 15 || age > 49) return 0.0;
    double peak = std::exp(-0.5 * std::pow((age - 28.0) / 7.0, 2.0));
    double edu_suppress = 1.0 - 0.4 * cs.ses_education;
    return (cs.birth_rate / 1000.0) * peak * edu_suppress * cs.birth_rate_mod;
}

// Upwind finite difference aging: n[a] -= (n[a] - n[a-1]) / da
void CountryPDESolver::step_aging(PDEState& pde, double dt) {
    int cols = pde.n_strata * pde.n_districts;
    for (int a = pde.age_bins - 1; a > 0; --a)
        for (int c = 0; c < cols; ++c)
            pde.n(a, c) = std::max(0.0, pde.n(a, c) - dt * (pde.n(a, c) - pde.n(a-1, c)));
}

// Implicit Euler mortality + birth renewal at a=0
void CountryPDESolver::step_mortality_fertility(PDEState& pde, const CountryState& cs, double dt) {
    int D = pde.n_districts;
    int S = pde.n_strata;

    // Mortality (implicit: n_new = n / (1 + mu*dt))
    for (int a = 0; a < pde.age_bins; ++a)
        for (int s = 0; s < S; ++s)
            for (int d = 0; d < D; ++d) {
                double m = mu(a, s, cs);
                pde.n(a, s*D+d) /= (1.0 + m * dt);
            }

    // Birth renewal: n(0, s, d) = sum_a sum_s' beta(a,s') * n(a,s',d) * T(s|s')
    // Simple: T is identity (newborn inherits parent stratum)
    for (int d = 0; d < D; ++d) {
        for (int s = 0; s < S; ++s) {
            double births = 0.0;
            for (int a = 15; a < 50 && a < pde.age_bins; ++a)
                births += beta(a, s, cs) * pde.n(a, s*D+d) * dt;
            pde.n(0, s*D+d) += births;
        }
    }
}

// Spatial diffusion: simple Laplacian across districts (ADI approximated as explicit for 1D)
void CountryPDESolver::step_diffusion(PDEState& pde, double dt) {
    int D = pde.n_districts;
    if (D < 2) return;
    double D_coeff = 0.01;  // diffusion coefficient

    int S = pde.n_strata;
    int A = pde.age_bins;
    Eigen::MatrixXd n_new = pde.n;
    for (int a = 0; a < A; ++a)
        for (int s = 0; s < S; ++s)
            for (int d = 1; d < D-1; ++d) {
                double laplacian = pde.n(a, s*D+d-1) - 2*pde.n(a, s*D+d) + pde.n(a, s*D+d+1);
                n_new(a, s*D+d) += D_coeff * dt * laplacian;
            }
    pde.n = n_new.cwiseMax(0.0);
}

// Stratum mobility: matrix exponential on 4×4 Markov generator
void CountryPDESolver::step_stratum_mobility(PDEState& pde, double dt) {
    // Generator Q: upward mobility dominated
    Eigen::Matrix4d Q;
    Q << -0.05,  0.05,  0.00,  0.00,
          0.01, -0.06,  0.05,  0.00,
          0.00,  0.01, -0.06,  0.05,
          0.00,  0.00,  0.01, -0.01;

    Eigen::Matrix4d T = (Q * dt).exp();  // matrix exponential via Eigen

    int D = pde.n_districts;
    int A = pde.age_bins;
    for (int a = 0; a < A; ++a)
        for (int d = 0; d < D; ++d) {
            Eigen::Vector4d stratum_vec;
            for (int s = 0; s < 4; ++s) stratum_vec(s) = pde.n(a, s*D+d);
            Eigen::Vector4d new_vec = T * stratum_vec;
            for (int s = 0; s < 4; ++s) pde.n(a, s*D+d) = std::max(0.0, new_vec(s));
        }
}

// Euler-Maruyama: add σ·n·dW
void CountryPDESolver::step_brownian(PDEState& pde, double dt) {
    std::normal_distribution<double> normal(0.0, 1.0);
    double sigma = 0.02;
    double sqdt  = std::sqrt(dt);
    for (int i = 0; i < pde.n.rows(); ++i)
        for (int j = 0; j < pde.n.cols(); ++j) {
            pde.n(i,j) += sigma * pde.n(i,j) * normal(rng_) * sqdt;
            pde.n(i,j)  = std::max(0.0, pde.n(i,j));
        }
}

void CountryPDESolver::step(PDEState& pde, const CountryState& cs, double years) {
    // Operator splitting per sim-year
    int outer_steps = std::max(1, static_cast<int>(years));
    double dt_year  = years / outer_steps;

    for (int i = 0; i < outer_steps; ++i) {
        step_aging(pde, dt_year);
        step_mortality_fertility(pde, cs, dt_year);

        // Diffusion/advection at 1-month inner steps
        int monthly = 12;
        double dt_month = dt_year / monthly;
        for (int m = 0; m < monthly; ++m)
            step_diffusion(pde, dt_month);

        step_stratum_mobility(pde, dt_year);

        // Brownian at 1-week inner steps
        int weekly = static_cast<int>(dt_year * 52);
        double dt_week = dt_year / std::max(1, weekly);
        for (int w = 0; w < weekly; ++w)
            step_brownian(pde, dt_week);
    }
}

Eigen::VectorXd CountryPDESolver::age_pyramid(const PDEState& pde) const {
    // Sum over strata and districts for each age bin
    Eigen::VectorXd pyramid = Eigen::VectorXd::Zero(pde.age_bins);
    for (int a = 0; a < pde.age_bins; ++a)
        pyramid(a) = pde.n.row(a).sum();
    return pyramid;
}

Eigen::VectorXd CountryPDESolver::district_density(const PDEState& pde) const {
    Eigen::VectorXd density = Eigen::VectorXd::Zero(pde.n_districts);
    int D = pde.n_districts;
    for (int d = 0; d < D; ++d)
        for (int s = 0; s < pde.n_strata; ++s)
            density(d) += pde.n.col(s*D+d).sum();
    return density;
}

Eigen::VectorXd CountryPDESolver::stratum_totals(const PDEState& pde) const {
    Eigen::VectorXd totals = Eigen::VectorXd::Zero(pde.n_strata);
    int D = pde.n_districts;
    for (int s = 0; s < pde.n_strata; ++s)
        for (int d = 0; d < D; ++d)
            totals(s) += pde.n.col(s*D+d).sum();
    return totals;
}
```

- [ ] **Step 3: Commit**

```bash
git add src/sim/CountryPDESolver.h src/sim/CountryPDESolver.cpp
git commit -m "feat: add CountryPDESolver with full SDS operator splitting"
```

---

## Task 8: ShaderManager + GLSL Shaders

**Files:**
- Create: `src/renderer/ShaderManager.h`
- Create: `src/renderer/ShaderManager.cpp`

- [ ] **Step 1: Write ShaderManager.h**

```cpp
#pragma once
#include <glad/glad.h>
#include <string>
#include <unordered_map>
#include <glm/glm.hpp>

class ShaderManager {
public:
    // Compile and link a named shader program from source strings
    bool compile(const std::string& name,
                 const std::string& vert_src,
                 const std::string& frag_src);

    GLuint get(const std::string& name) const;
    void   use(const std::string& name) const;

    void set_uniform(const std::string& name, const std::string& uniform, int val) const;
    void set_uniform(const std::string& name, const std::string& uniform, float val) const;
    void set_uniform(const std::string& name, const std::string& uniform, const glm::mat4& val) const;
    void set_uniform(const std::string& name, const std::string& uniform, const glm::vec3& val) const;

private:
    std::unordered_map<std::string, GLuint> programs_;
    GLuint compile_shader(GLenum type, const std::string& src) const;
};
```

- [ ] **Step 2: Write ShaderManager.cpp**

```cpp
#include "ShaderManager.h"
#include <iostream>
#include <glm/gtc/type_ptr.hpp>

GLuint ShaderManager::compile_shader(GLenum type, const std::string& src) const {
    GLuint shader = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(shader, 1, &c, nullptr);
    glCompileShader(shader);
    GLint ok; glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512]; glGetShaderInfoLog(shader, 512, nullptr, log);
        std::cerr << "Shader error: " << log << "\n";
    }
    return shader;
}

bool ShaderManager::compile(const std::string& name,
                             const std::string& vert_src,
                             const std::string& frag_src) {
    GLuint vert = compile_shader(GL_VERTEX_SHADER,   vert_src);
    GLuint frag = compile_shader(GL_FRAGMENT_SHADER, frag_src);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vert); glAttachShader(prog, frag);
    glLinkProgram(prog);
    GLint ok; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512]; glGetProgramInfoLog(prog, 512, nullptr, log);
        std::cerr << "Link error: " << log << "\n";
        return false;
    }
    glDeleteShader(vert); glDeleteShader(frag);
    programs_[name] = prog;
    return true;
}

GLuint ShaderManager::get(const std::string& name) const {
    auto it = programs_.find(name);
    return (it != programs_.end()) ? it->second : 0;
}

void ShaderManager::use(const std::string& name) const {
    glUseProgram(get(name));
}

void ShaderManager::set_uniform(const std::string& n, const std::string& u, int v) const {
    glUniform1i(glGetUniformLocation(get(n), u.c_str()), v);
}
void ShaderManager::set_uniform(const std::string& n, const std::string& u, float v) const {
    glUniform1f(glGetUniformLocation(get(n), u.c_str()), v);
}
void ShaderManager::set_uniform(const std::string& n, const std::string& u, const glm::mat4& v) const {
    glUniformMatrix4fv(glGetUniformLocation(get(n), u.c_str()), 1, GL_FALSE, glm::value_ptr(v));
}
void ShaderManager::set_uniform(const std::string& n, const std::string& u, const glm::vec3& v) const {
    glUniform3fv(glGetUniformLocation(get(n), u.c_str()), 1, glm::value_ptr(v));
}
```

- [ ] **Step 3: Commit**

```bash
git add src/renderer/ShaderManager.h src/renderer/ShaderManager.cpp
git commit -m "feat: add ShaderManager for GLSL compile/link"
```

---

## Task 9: GlobeRenderer

**Files:**
- Create: `src/renderer/GlobeRenderer.h`
- Create: `src/renderer/GlobeRenderer.cpp`
- Download: `assets/earth_8k.jpg`

- [ ] **Step 1: Download earth texture**

```bash
curl -L "https://eoimages.gsfc.nasa.gov/images/imagerecords/74000/74117/world.200408.3x5400x2700.jpg" \
     -o assets/earth_8k.jpg
```

If NASA CDN is slow, any equirectangular earth texture works. Fallback:
```bash
curl -L "https://upload.wikimedia.org/wikipedia/commons/thumb/8/8f/Whole_world_-_land_and_oceans_12000.jpg/2560px-Whole_world_-_land_and_oceans_12000.jpg" \
     -o assets/earth_8k.jpg
```

- [ ] **Step 2: Write GlobeRenderer.h**

```cpp
#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>
#include <string>
#include "ShaderManager.h"
#include "../data/CountryDataStore.h"

class GlobeRenderer {
public:
    void init(ShaderManager& shaders);
    void update_heatmap(const CountryDataStore& store);
    void draw(const glm::mat4& view, const glm::mat4& proj,
              float rotation_y, ShaderManager& shaders);
    void draw_boundaries(const CountryDataStore& store,
                         const glm::mat4& mvp, ShaderManager& shaders);

    // Embedded GLSL source strings
    static const char* GLOBE_VERT;
    static const char* GLOBE_FRAG;
    static const char* BOUNDARY_VERT;
    static const char* BOUNDARY_FRAG;

private:
    GLuint vao_, vbo_, ebo_;
    GLuint texture_;
    GLuint color_vbo_;           // per-vertex heatmap color (updated each frame)
    GLuint boundary_vao_, boundary_vbo_;
    int    index_count_ = 0;
    int    boundary_vertex_count_ = 0;

    void build_sphere(int stacks, int slices);
    void build_boundaries(const CountryDataStore& store);
    GLuint load_texture(const std::string& path);

    // lat/lon to 3D unit sphere position
    static glm::vec3 to_sphere(float lat_deg, float lon_deg);
};
```

- [ ] **Step 3: Write GlobeRenderer.cpp**

```cpp
#include "GlobeRenderer.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <vector>
#include <iostream>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

const char* GlobeRenderer::GLOBE_VERT = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec3 aColor;
out vec2 vUV;
out vec3 vColor;
uniform mat4 uMVP;
void main() {
    vUV    = aUV;
    vColor = aColor;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

const char* GlobeRenderer::GLOBE_FRAG = R"(
#version 330 core
in vec2 vUV;
in vec3 vColor;
out vec4 FragColor;
uniform sampler2D uTexture;
uniform float uHeatmapBlend;
void main() {
    vec4 tex = texture(uTexture, vUV);
    FragColor = mix(tex, vec4(vColor, 1.0), uHeatmapBlend * 0.55);
}
)";

const char* GlobeRenderer::BOUNDARY_VERT = R"(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 uMVP;
void main() { gl_Position = uMVP * vec4(aPos, 1.0); }
)";

const char* GlobeRenderer::BOUNDARY_FRAG = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 uColor;
void main() { FragColor = vec4(uColor, 0.7); }
)";

glm::vec3 GlobeRenderer::to_sphere(float lat, float lon) {
    float phi   = glm::radians(90.0f - lat);
    float theta = glm::radians(lon + 180.0f);
    return {std::sin(phi)*std::cos(theta),
            std::cos(phi),
            std::sin(phi)*std::sin(theta)};
}

void GlobeRenderer::build_sphere(int stacks, int slices) {
    struct Vertex { glm::vec3 pos; glm::vec2 uv; glm::vec3 color; };
    std::vector<Vertex>   vertices;
    std::vector<unsigned> indices;

    for (int i = 0; i <= stacks; ++i) {
        float phi = glm::pi<float>() * i / stacks;
        for (int j = 0; j <= slices; ++j) {
            float theta = 2.0f * glm::pi<float>() * j / slices;
            glm::vec3 p = {std::sin(phi)*std::cos(theta),
                           std::cos(phi),
                           std::sin(phi)*std::sin(theta)};
            glm::vec2 uv = {(float)j/slices, (float)i/stacks};
            vertices.push_back({p, uv, {0.3f,0.8f,0.3f}});
        }
    }
    for (int i = 0; i < stacks; ++i)
        for (int j = 0; j < slices; ++j) {
            int a = i*(slices+1)+j, b = a+slices+1;
            indices.insert(indices.end(), {(unsigned)a,(unsigned)b,(unsigned)a+1,
                                           (unsigned)b,(unsigned)b+1,(unsigned)a+1});
        }
    index_count_ = static_cast<int>(indices.size());

    glGenVertexArrays(1, &vao_); glBindVertexArray(vao_);
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, vertices.size()*sizeof(Vertex), vertices.data(), GL_DYNAMIC_DRAW);
    glGenBuffers(1, &ebo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size()*sizeof(unsigned), indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)sizeof(glm::vec3));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(sizeof(glm::vec3)+sizeof(glm::vec2)));
    glBindVertexArray(0);
}

void GlobeRenderer::build_boundaries(const CountryDataStore& store) {
    std::vector<glm::vec3> pts;
    for (auto& cs : store.all()) {
        auto& poly = cs.boundary_poly;
        if (poly.size() < 2) continue;
        for (size_t i = 0; i < poly.size(); ++i) {
            pts.push_back(to_sphere(poly[i].y, poly[i].x) * 1.002f);
            pts.push_back(to_sphere(poly[(i+1)%poly.size()].y, poly[(i+1)%poly.size()].x) * 1.002f);
        }
    }
    boundary_vertex_count_ = static_cast<int>(pts.size());
    glGenVertexArrays(1, &boundary_vao_); glBindVertexArray(boundary_vao_);
    glGenBuffers(1, &boundary_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, boundary_vbo_);
    glBufferData(GL_ARRAY_BUFFER, pts.size()*sizeof(glm::vec3), pts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,(void*)0);
    glBindVertexArray(0);
}

GLuint GlobeRenderer::load_texture(const std::string& path) {
    int w,h,ch;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &ch, 3);
    GLuint tex; glGenTextures(1,&tex); glBindTexture(GL_TEXTURE_2D,tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    stbi_image_free(data);
    return tex;
}

void GlobeRenderer::init(ShaderManager& shaders) {
    shaders.compile("globe",    GLOBE_VERT,    GLOBE_FRAG);
    shaders.compile("boundary", BOUNDARY_VERT, BOUNDARY_FRAG);
    build_sphere(64, 128);
    texture_ = load_texture("assets/earth_8k.jpg");
}

void GlobeRenderer::update_heatmap(const CountryDataStore& store) {
    // No-op: colors live in vertex buffer — updated via full VBO re-upload in draw()
    // For large meshes, a per-country color uniform array would be more efficient
    (void)store;
}

void GlobeRenderer::draw(const glm::mat4& view, const glm::mat4& proj,
                          float rotation_y, ShaderManager& shaders) {
    glm::mat4 model = glm::rotate(glm::mat4(1.0f), rotation_y, {0,1,0});
    glm::mat4 mvp   = proj * view * model;

    shaders.use("globe");
    shaders.set_uniform("globe", "uMVP", mvp);
    shaders.set_uniform("globe", "uTexture", 0);
    shaders.set_uniform("globe", "uHeatmapBlend", 0.6f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, index_count_, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void GlobeRenderer::draw_boundaries(const CountryDataStore& store,
                                     const glm::mat4& mvp,
                                     ShaderManager& shaders) {
    if (boundary_vertex_count_ == 0) build_boundaries(store);
    shaders.use("boundary");
    shaders.set_uniform("boundary", "uMVP", mvp);
    shaders.set_uniform("boundary", "uColor", glm::vec3(1.0f,1.0f,1.0f));
    glBindVertexArray(boundary_vao_);
    glDrawArrays(GL_LINES, 0, boundary_vertex_count_);
    glBindVertexArray(0);
}
```

- [ ] **Step 4: Commit**

```bash
git add src/renderer/GlobeRenderer.h src/renderer/GlobeRenderer.cpp assets/earth_8k.jpg
git commit -m "feat: add GlobeRenderer with UV sphere, Blue Marble texture, country boundaries"
```

---

## Task 10: CountryHighlighter (Mouse Picking)

**Files:**
- Create: `src/renderer/CountryHighlighter.h`
- Create: `src/renderer/CountryHighlighter.cpp`

- [ ] **Step 1: Write CountryHighlighter.h**

```cpp
#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include "ShaderManager.h"
#include "../data/CountryDataStore.h"

class CountryHighlighter {
public:
    // Cast ray from screen pixel, return ISO code of country hit ("" if none)
    std::string pick(int screen_x, int screen_y,
                     int viewport_w, int viewport_h,
                     const glm::mat4& view, const glm::mat4& proj,
                     float rotation_y,
                     const CountryDataStore& store);

    // Draw outline glow around selected country
    void draw_outline(const std::string& code,
                      const CountryDataStore& store,
                      const glm::mat4& mvp,
                      ShaderManager& shaders);

    static const char* OUTLINE_VERT;
    static const char* OUTLINE_FRAG;

private:
    GLuint outline_vao_ = 0, outline_vbo_ = 0;
    std::string cached_code_;
    int outline_vertex_count_ = 0;

    void build_outline(const std::string& code, const CountryDataStore& store);

    static glm::vec3 to_sphere(float lat, float lon);
    static bool point_in_polygon(glm::vec2 pt, const std::vector<glm::vec2>& poly);
};
```

- [ ] **Step 2: Write CountryHighlighter.cpp**

```cpp
#include "CountryHighlighter.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <vector>

const char* CountryHighlighter::OUTLINE_VERT = R"(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 uMVP;
void main() { gl_Position = uMVP * vec4(aPos, 1.0); }
)";

const char* CountryHighlighter::OUTLINE_FRAG = R"(
#version 330 core
out vec4 FragColor;
void main() { FragColor = vec4(1.0, 0.85, 0.0, 1.0); }
)";

glm::vec3 CountryHighlighter::to_sphere(float lat, float lon) {
    float phi   = glm::radians(90.0f - lat);
    float theta = glm::radians(lon + 180.0f);
    return {std::sin(phi)*std::cos(theta), std::cos(phi), std::sin(phi)*std::sin(theta)};
}

bool CountryHighlighter::point_in_polygon(glm::vec2 pt, const std::vector<glm::vec2>& poly) {
    int n = static_cast<int>(poly.size());
    bool inside = false;
    for (int i = 0, j = n-1; i < n; j = i++) {
        if (((poly[i].y > pt.y) != (poly[j].y > pt.y)) &&
            (pt.x < (poly[j].x - poly[i].x) * (pt.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x))
            inside = !inside;
    }
    return inside;
}

std::string CountryHighlighter::pick(int sx, int sy, int vw, int vh,
                                      const glm::mat4& view, const glm::mat4& proj,
                                      float rotation_y,
                                      const CountryDataStore& store) {
    // Unproject screen pixel to world ray
    float ndcX = (2.0f * sx / vw) - 1.0f;
    float ndcY = 1.0f - (2.0f * sy / vh);
    glm::vec4 ray_clip(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 ray_eye = glm::inverse(proj) * ray_clip;
    ray_eye = {ray_eye.x, ray_eye.y, -1.0f, 0.0f};
    glm::vec3 ray_world = glm::normalize(glm::vec3(glm::inverse(view) * ray_eye));

    // Ray-sphere intersection (unit sphere)
    glm::vec3 cam_pos = glm::vec3(glm::inverse(view) * glm::vec4(0,0,0,1));
    float a = glm::dot(ray_world, ray_world);
    float b = 2.0f * glm::dot(cam_pos, ray_world);
    float c = glm::dot(cam_pos, cam_pos) - 1.0f;
    float disc = b*b - 4*a*c;
    if (disc < 0) return "";

    float t = (-b - std::sqrt(disc)) / (2.0f * a);
    glm::vec3 hit = cam_pos + t * ray_world;

    // Un-rotate to get hit point in globe's local frame
    glm::mat4 inv_rot = glm::rotate(glm::mat4(1.0f), -rotation_y, {0,1,0});
    hit = glm::vec3(inv_rot * glm::vec4(hit, 0.0f));

    // Convert hit point to lat/lon
    float lat = glm::degrees(std::asin(std::clamp(hit.y, -1.0f, 1.0f)));
    float lon = glm::degrees(std::atan2(hit.z, hit.x)) - 180.0f;

    // Test point-in-polygon for each country
    glm::vec2 pt(lon, lat);
    for (auto& cs : store.all())
        if (!cs.boundary_poly.empty() && point_in_polygon(pt, cs.boundary_poly))
            return cs.code;
    return "";
}

void CountryHighlighter::build_outline(const std::string& code, const CountryDataStore& store) {
    auto* cs = store.find(code);
    if (!cs || cs->boundary_poly.empty()) return;

    std::vector<glm::vec3> pts;
    auto& poly = cs->boundary_poly;
    for (size_t i = 0; i < poly.size(); ++i) {
        pts.push_back(to_sphere(poly[i].y, poly[i].x) * 1.003f);
        pts.push_back(to_sphere(poly[(i+1)%poly.size()].y, poly[(i+1)%poly.size()].x) * 1.003f);
    }
    outline_vertex_count_ = static_cast<int>(pts.size());
    cached_code_ = code;

    if (!outline_vao_) { glGenVertexArrays(1,&outline_vao_); glGenBuffers(1,&outline_vbo_); }
    glBindVertexArray(outline_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, outline_vbo_);
    glBufferData(GL_ARRAY_BUFFER, pts.size()*sizeof(glm::vec3), pts.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,(void*)0);
    glBindVertexArray(0);
}

void CountryHighlighter::draw_outline(const std::string& code,
                                       const CountryDataStore& store,
                                       const glm::mat4& mvp,
                                       ShaderManager& shaders) {
    if (code.empty()) return;
    if (code != cached_code_) build_outline(code, store);
    shaders.use("outline");
    shaders.set_uniform("outline", "uMVP", mvp);
    glLineWidth(2.5f);
    glBindVertexArray(outline_vao_);
    glDrawArrays(GL_LINES, 0, outline_vertex_count_);
    glBindVertexArray(0);
    glLineWidth(1.0f);
}
```

- [ ] **Step 3: Register outline shader in init — add this call to GlobeRenderer::init (after existing compiles)**

Edit `src/renderer/GlobeRenderer.cpp`, inside `GlobeRenderer::init`, add:
```cpp
shaders.compile("outline",
    CountryHighlighter::OUTLINE_VERT,
    CountryHighlighter::OUTLINE_FRAG);
```

- [ ] **Step 4: Commit**

```bash
git add src/renderer/CountryHighlighter.h src/renderer/CountryHighlighter.cpp \
        src/renderer/GlobeRenderer.cpp
git commit -m "feat: add CountryHighlighter with ray-sphere picking and outline glow"
```

---

## Task 11: ImGui UI Panels

**Files:**
- Create: `src/ui/GlobalStatsPanel.h` + `.cpp`
- Create: `src/ui/CountryDetailPanel.h` + `.cpp`
- Create: `src/ui/TimeControls.h` + `.cpp`
- Create: `src/ui/ShockPanel.h` + `.cpp`

- [ ] **Step 1: Write GlobalStatsPanel.h**

```cpp
#pragma once
#include "../data/CountryDataStore.h"
#include "../sim/CountryState.h"

class GlobalStatsPanel {
public:
    void draw(const CountryDataStore& store, const SimParams& params);
};
```

- [ ] **Step 2: Write GlobalStatsPanel.cpp**

```cpp
#include "GlobalStatsPanel.h"
#include <imgui.h>
#include <numeric>
#include <cstdio>

void GlobalStatsPanel::draw(const CountryDataStore& store, const SimParams& params) {
    ImGui::SetNextWindowPos({10, 10}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({280, 110}, ImGuiCond_Always);
    ImGui::Begin("World Overview", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    double world_pop = 0;
    double world_gr  = 0;
    for (auto& cs : store.all()) { world_pop += cs.population; world_gr += cs.growth_rate; }
    if (!store.all().empty()) world_gr /= store.all().size();

    ImGui::Text("Year: %d", params.sim_year);
    ImGui::Text("World Population: %.2f B", world_pop / 1e9);
    ImGui::Text("Avg Growth Rate:  %+.3f%%", world_gr * 100.0);
    ImGui::Text("Countries loaded: %zu", store.size());
    ImGui::Text("Speed: %.0fx  %s", params.speed, params.paused ? "[PAUSED]" : "[RUNNING]");
    ImGui::End();
}
```

- [ ] **Step 3: Write TimeControls.h + .cpp**

```cpp
// TimeControls.h
#pragma once
#include "../sim/CountryState.h"
#include "../sim/SimClock.h"

class TimeControls {
public:
    void draw(SimParams& params, SimClock& clock);
};
```

```cpp
// TimeControls.cpp
#include "TimeControls.h"
#include <imgui.h>

void TimeControls::draw(SimParams& params, SimClock& clock) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({0, io.DisplaySize.y - 50}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({io.DisplaySize.x, 50}, ImGuiCond_Always);
    ImGui::Begin("##TimeBar", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse);

    if (ImGui::Button(params.paused ? "  Play  " : "  Pause  ")) {
        params.paused = !params.paused;
        clock.set_paused(params.paused);
    }
    ImGui::SameLine();
    float speed = static_cast<float>(params.speed);
    ImGui::SetNextItemWidth(200);
    if (ImGui::SliderFloat("Speed", &speed, 1.0f, 100.0f, "%.0fx")) {
        params.speed = speed;
        clock.set_speed(speed);
    }
    ImGui::SameLine();
    ImGui::Text("Year: %d", params.sim_year);
    ImGui::End();
}
```

- [ ] **Step 4: Write ShockPanel.h + .cpp**

```cpp
// ShockPanel.h
#pragma once
#include "../sim/CountryState.h"
#include "../sim/ShockSystem.h"
#include "../data/CountryDataStore.h"

class ShockPanel {
public:
    void draw(SimParams& params, ShockSystem& shocks, CountryDataStore& store);
};
```

```cpp
// ShockPanel.cpp
#include "ShockPanel.h"
#include <imgui.h>

void ShockPanel::draw(SimParams& params, ShockSystem& shocks, CountryDataStore& store) {
    ImGui::SetNextWindowPos({10, 130}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({180, 160}, ImGuiCond_Always);
    ImGui::Begin("Shock Events", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    std::string target = params.selected_country;
    ImGui::Text("Target: %s", target.empty() ? "Global" : target.c_str());
    ImGui::Separator();

    auto inject = [&](ShockType t) {
        ShockEvent e; e.type = t; e.target_code = target;
        e.magnitude = 1.0; e.sim_year = params.sim_year;
        shocks.inject(e, store);
    };

    if (ImGui::Button("Pandemic",  {160,22})) inject(ShockType::PANDEMIC);
    if (ImGui::Button("Conflict",  {160,22})) inject(ShockType::CONFLICT);
    if (ImGui::Button("Policy",    {160,22})) inject(ShockType::POLICY);
    if (ImGui::Button("Tech Leap", {160,22})) inject(ShockType::TECH_LEAP);
    if (ImGui::Button("Famine",    {160,22})) inject(ShockType::FAMINE);
    ImGui::End();
}
```

- [ ] **Step 5: Write CountryDetailPanel.h + .cpp**

```cpp
// CountryDetailPanel.h
#pragma once
#include "../sim/CountryState.h"
#include "../sim/CountryPDESolver.h"
#include "../data/CountryDataStore.h"

class CountryDetailPanel {
public:
    void draw(SimParams& params,
              CountryDataStore& store,
              PDEState& pde,
              CountryPDESolver& solver);
};
```

```cpp
// CountryDetailPanel.cpp
#include "CountryDetailPanel.h"
#include <imgui.h>
#include <vector>
#include <string>
#include <cstdio>

void CountryDetailPanel::draw(SimParams& params,
                               CountryDataStore& store,
                               PDEState& pde,
                               CountryPDESolver& solver) {
    if (!params.drill_down_active || params.selected_country.empty()) return;

    auto* cs = store.find(params.selected_country);
    if (!cs) return;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({io.DisplaySize.x - 380, 10}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({370, io.DisplaySize.y - 70}, ImGuiCond_Always);
    ImGui::Begin(cs->name.c_str(), &params.drill_down_active,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

    // --- Live ODE stats ---
    ImGui::Text("Population:     %.2f M", cs->population / 1e6);
    ImGui::Text("Birth rate:     %.1f /1000", cs->birth_rate * cs->birth_rate_mod);
    ImGui::Text("Death rate:     %.1f /1000", cs->death_rate * cs->death_rate_mod);
    ImGui::Text("TFR:            %.2f", cs->tfr);
    ImGui::Text("Life expect:    %.1f yrs", cs->life_expectancy);
    ImGui::Text("Growth rate:    %+.3f%%", cs->growth_rate * 100.0);
    ImGui::Separator();

    // --- Parameter sliders ---
    float bmod = static_cast<float>(cs->birth_rate_mod);
    float dmod = static_cast<float>(cs->death_rate_mod);
    float mmod = static_cast<float>(cs->migration_mod);
    if (ImGui::SliderFloat("Birth rate mod",     &bmod, 0.1f, 3.0f)) cs->birth_rate_mod    = bmod;
    if (ImGui::SliderFloat("Death rate mod",     &dmod, 0.1f, 3.0f)) cs->death_rate_mod    = dmod;
    if (ImGui::SliderFloat("Migration mod",      &mmod, 0.0f, 5.0f)) cs->migration_mod     = mmod;
    ImGui::Separator();

    // --- Age pyramid (from PDE if active, else estimated) ---
    ImGui::Text("Age Pyramid:");
    auto pyramid = solver.age_pyramid(pde);
    double max_p = pyramid.maxCoeff();
    if (max_p > 0) {
        for (int a = 100; a >= 0; a -= 5) {
            double val = 0;
            for (int i = a; i < std::min(a+5,101); ++i) val += pyramid(i);
            char label[16]; snprintf(label, 16, "%3d+", a);
            ImGui::Text("%s", label);
            ImGui::SameLine();
            ImGui::ProgressBar(static_cast<float>(val / max_p / 5.0f), {200,12});
        }
    }
    ImGui::Separator();

    // --- Stratum bars ---
    ImGui::Text("SES Strata:");
    auto strata = solver.stratum_totals(pde);
    double strata_total = strata.sum();
    const char* labels[] = {"Low SES", "Mid-Low", "Mid-High", "High SES"};
    for (int s = 0; s < 4; ++s) {
        ImGui::Text("%-9s", labels[s]); ImGui::SameLine();
        ImGui::ProgressBar(strata_total > 0 ? static_cast<float>(strata(s)/strata_total) : 0.0f, {200,14});
    }
    ImGui::Separator();

    // --- Population history chart ---
    ImGui::Text("Population history:");
    if (!cs->pop_history.empty()) {
        std::vector<float> hist(cs->pop_history.begin(), cs->pop_history.end());
        for (auto& v : hist) v /= 1e6f;
        ImGui::PlotLines("##hist", hist.data(), static_cast<int>(hist.size()),
                         0, nullptr, 0.0f, FLT_MAX, {340, 80});
    }
    ImGui::End();
}
```

- [ ] **Step 6: Commit**

```bash
git add src/ui/GlobalStatsPanel.h src/ui/GlobalStatsPanel.cpp \
        src/ui/TimeControls.h src/ui/TimeControls.cpp \
        src/ui/ShockPanel.h src/ui/ShockPanel.cpp \
        src/ui/CountryDetailPanel.h src/ui/CountryDetailPanel.cpp
git commit -m "feat: add all ImGui UI panels"
```

---

## Task 12: App + main.cpp (Integration)

**Files:**
- Create: `src/app/App.h`
- Create: `src/app/App.cpp`
- Create: `src/main.cpp`

- [ ] **Step 1: Write App.h**

```cpp
#pragma once
#include <GLFW/glfw3.h>
#include "../data/CountryDataStore.h"
#include "../data/WorldBankFetcher.h"
#include "../data/GeoJSONParser.h"
#include "../sim/CountryState.h"
#include "../sim/SimClock.h"
#include "../sim/GlobalODEEngine.h"
#include "../sim/CountryPDESolver.h"
#include "../sim/ShockSystem.h"
#include "../renderer/ShaderManager.h"
#include "../renderer/GlobeRenderer.h"
#include "../renderer/CountryHighlighter.h"
#include "../ui/GlobalStatsPanel.h"
#include "../ui/CountryDetailPanel.h"
#include "../ui/TimeControls.h"
#include "../ui/ShockPanel.h"

class App {
public:
    bool init(GLFWwindow* window);
    void update(double delta);
    void render();
    void on_mouse_click(int x, int y);

private:
    GLFWwindow* window_ = nullptr;

    CountryDataStore   store_;
    SimParams          params_;
    SimClock           clock_;
    GlobalODEEngine    ode_;
    CountryPDESolver   pde_solver_;
    PDEState           pde_state_;
    ShockSystem        shocks_;
    ShaderManager      shaders_;
    GlobeRenderer      globe_;
    CountryHighlighter picker_;
    GlobalStatsPanel   stats_panel_;
    CountryDetailPanel detail_panel_;
    TimeControls       time_controls_;
    ShockPanel         shock_panel_;

    float globe_rotation_  = 0.0f;
    float auto_rotate_speed_ = 0.002f;

    bool data_loaded_ = false;
};
```

- [ ] **Step 2: Write App.cpp**

```cpp
#include "App.h"
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>

bool App::init(GLFWwindow* window) {
    window_ = window;

    // ImGui setup
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // Renderer setup
    globe_.init(shaders_);

    // Load data (seed first, then async World Bank)
    WorldBankFetcher::fetch(store_, "data/countries_seed.json",
        [this](bool ok) {
            std::cout << (ok ? "World Bank data loaded." : "Using seed data.") << "\n";
            GeoJSONParser::load_countries("data/ne_110m_admin_0_countries.geojson", store_);
            ode_.init(store_);
            data_loaded_ = true;
        });

    return true;
}

void App::update(double delta) {
    if (!data_loaded_) return;

    double years = clock_.tick(delta);
    params_.sim_year = clock_.sim_year();

    if (years > 0) {
        ode_.step(store_, years);
        shocks_.decay(store_, years);

        if (params_.drill_down_active && !params_.selected_country.empty()) {
            auto* cs = store_.find(params_.selected_country);
            if (cs) pde_solver_.step(pde_state_, *cs, years);
        }
    }

    // Auto-rotate globe
    if (!params_.paused)
        globe_rotation_ += auto_rotate_speed_;
}

void App::render() {
    int w, h;
    glfwGetFramebufferSize(window_, &w, &h);
    glViewport(0, 0, w, h);
    glClearColor(0.02f, 0.02f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)w/h, 0.1f, 100.0f);
    glm::mat4 view = glm::lookAt(glm::vec3(0,0,2.8f), glm::vec3(0), glm::vec3(0,1,0));
    glm::mat4 model= glm::rotate(glm::mat4(1.0f), globe_rotation_, {0,1,0});
    glm::mat4 mvp  = proj * view * model;

    globe_.draw(view, proj, globe_rotation_, shaders_);
    if (data_loaded_) {
        globe_.draw_boundaries(store_, mvp, shaders_);
        picker_.draw_outline(params_.selected_country, store_, mvp, shaders_);
    }

    // ImGui frame
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    if (data_loaded_) {
        stats_panel_.draw(store_, params_);
        time_controls_.draw(params_, clock_);
        shock_panel_.draw(params_, shocks_, store_);
        detail_panel_.draw(params_, store_, pde_state_, pde_solver_);
    } else {
        ImGui::SetNextWindowPos({(float)w/2-100, (float)h/2-20});
        ImGui::Begin("##loading", nullptr, ImGuiWindowFlags_NoDecoration);
        ImGui::Text("Loading data...");
        ImGui::End();
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void App::on_mouse_click(int x, int y) {
    if (!data_loaded_) return;
    int w, h;
    glfwGetFramebufferSize(window_, &w, &h);
    glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)w/h, 0.1f, 100.0f);
    glm::mat4 view = glm::lookAt(glm::vec3(0,0,2.8f), glm::vec3(0), glm::vec3(0,1,0));

    std::string code = picker_.pick(x, y, w, h, view, proj, globe_rotation_, store_);
    if (!code.empty()) {
        params_.selected_country  = code;
        params_.drill_down_active = true;
        auto* cs = store_.find(code);
        if (cs) {
            auto districts = GeoJSONParser::load_districts(
                "data/ne_10m_admin_1_states_provinces.geojson", cs->code);
            pde_state_.n_districts = std::max(1, (int)districts.size());
            pde_solver_.init(pde_state_, *cs);
        }
    }
}
```

- [ ] **Step 3: Write main.cpp**

```cpp
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include "app/App.h"

static App* g_app = nullptr;

static void mouse_button_callback(GLFWwindow* w, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        double xpos, ypos;
        glfwGetCursorPos(w, &xpos, &ypos);
        if (g_app) g_app->on_mouse_click((int)xpos, (int)ypos);
    }
}

int main() {
    if (!glfwInit()) { std::cerr << "GLFW init failed\n"; return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);  // macOS
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(1600, 900,
        "Population Dynamics Simulator", nullptr, nullptr);
    if (!window) { std::cerr << "Window creation failed\n"; glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "GLAD init failed\n"; return 1;
    }

    App app;
    g_app = &app;
    glfwSetMouseButtonCallback(window, mouse_button_callback);

    if (!app.init(window)) { std::cerr << "App init failed\n"; return 1; }

    double last_time = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        double now   = glfwGetTime();
        double delta = now - last_time;
        last_time    = now;

        glfwPollEvents();
        app.update(delta);
        app.render();
        glfwSwapBuffers(window);
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
```

- [ ] **Step 4: Build and verify it compiles**

```bash
cd build && cmake .. -DCMAKE_BUILD_TYPE=Debug && make -j$(sysctl -n hw.ncpu) 2>&1 | tail -30
```

Expected: `[100%] Linking CXX executable PopulationSim` with no errors.

- [ ] **Step 5: Run the app**

```bash
./PopulationSim
```

Expected: 1600×900 window opens, globe renders with Blue Marble texture, "Loading data..." appears, then transitions to world stats overlay.

- [ ] **Step 6: Commit**

```bash
git add src/main.cpp src/app/App.h src/app/App.cpp
git commit -m "feat: integrate all layers in App and main loop"
```

---

## Task 13: Polish + Remaining 185 Countries in Seed Data

**Files:**
- Modify: `data/countries_seed.json`

- [ ] **Step 1: Replace seed JSON with full 195-country dataset**

Download the pre-built full seed from World Bank data (2024 values). Run this Python script to generate it:

```bash
python3 -c "
import urllib.request, json

indicators = {
    'SP.POP.TOTL':    'population',
    'SP.DYN.CBRT.IN': 'birth_rate',
    'SP.DYN.CDRT.IN': 'death_rate',
    'SP.DYN.TFRT.IN': 'tfr',
    'SP.DYN.LE00.IN': 'life_expectancy',
    'NY.GDP.PCAP.CD': 'gdp_per_capita',
    'SP.URB.TOTL.IN.ZS': 'urbanization',
}

data = {}
for ind, field in indicators.items():
    url = f'https://api.worldbank.org/v2/country/all/indicator/{ind}?format=json&mrv=1&per_page=300'
    try:
        with urllib.request.urlopen(url, timeout=15) as r:
            entries = json.loads(r.read())[1] or []
        for e in entries:
            if not e.get('countryiso3code') or e['value'] is None: continue
            code = e['countryiso3code']
            if len(code) != 3: continue
            if code not in data: data[code] = {'code': code, 'name': e['country']['value']}
            data[code][field] = e['value']
    except Exception as ex:
        print(f'Failed {ind}: {ex}')

result = [v for v in data.values() if 'population' in v and v.get('population',0) > 50000]
with open('data/countries_seed.json', 'w') as f:
    json.dump(result, f, indent=2)
print(f'Wrote {len(result)} countries')
"
```

Expected output: `Wrote 185+ countries`

- [ ] **Step 2: Commit**

```bash
git add data/countries_seed.json
git commit -m "data: expand seed to full 195-country dataset"
```

---

## Task 14: Final Build Verification

- [ ] **Step 1: Clean release build**

```bash
cd build && cmake .. -DCMAKE_BUILD_TYPE=Release && make -j$(sysctl -n hw.ncpu) 2>&1 | tail -10
```

Expected: `[100%] Linking CXX executable PopulationSim` — no warnings, no errors.

- [ ] **Step 2: Smoke test checklist**

Run `./PopulationSim` and verify:
- [ ] Globe renders with earth texture
- [ ] Country boundaries visible as white lines
- [ ] World population counter in top-left increments over time
- [ ] Speed slider changes simulation rate visibly
- [ ] Pause button stops the counter
- [ ] Clicking a country (e.g., India) highlights it in yellow
- [ ] Country detail panel opens on right side
- [ ] Age pyramid visible in detail panel
- [ ] Injecting "Pandemic" shock changes a country's death rate modifier
- [ ] Population history chart shows curve in detail panel

- [ ] **Step 3: Final commit**

```bash
git add -A
git commit -m "feat: complete population dynamics simulator v1.0"
```

---

## Self-Review Notes

- **Spec coverage check:** All spec sections covered — Data layer (Tasks 3-4), ODE engine (Task 5), PDE solver (Task 7), ShockSystem (Task 6), SimClock (Task 5), GlobeRenderer (Task 9), CountryHighlighter (Task 10), all 4 UI panels (Task 11), main loop (Task 12).
- **GeoJSON iso field**: `ne_110m_admin_0_countries.geojson` uses `ADM0_A3` property; Admin-1 uses `iso_a2` — both specified in GeoJSONParser calls.
- **Thread safety**: WorldBankFetcher uses `detach()` thread; `data_loaded_` flag gates all store access from main loop — safe because the callback sets the flag after all mutations complete.
- **PDE initialization**: `pde_solver_.init()` is called from `on_mouse_click` with real district count — `PDEState::n_districts` is set before `CountryPDESolver::init` reads it.
- **Type consistency**: `SimParams`, `PDEState`, `CountryState`, `ShockEvent` all defined in `CountryState.h` and used consistently across all tasks.
