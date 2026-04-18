# Population Dynamics Simulator — Design Spec
**Date:** 2026-04-18  
**Model source:** Spatial–Demographic–Stochastic (SDS) Framework (attached PDF)

---

## Overview

A C++ desktop application that simulates global population dynamics using a layered mathematical model. A 3D OpenGL globe displays all ~195 countries simultaneously, colored by growth rate. Clicking any country opens a drill-down panel running the full SDS PDE model for that country. Live data is fetched from the World Bank API at startup.

---

## Stack

| Component | Library |
|---|---|
| Window / Input | GLFW 3.x |
| OpenGL loader | GLAD (OpenGL 3.3 core) |
| UI panels | Dear ImGui |
| Matrix math (PDE) | Eigen 3.x |
| HTTP | libcurl |
| JSON | nlohmann/json |
| Image loading | stb_image |
| Vector/matrix math (rendering) | GLM |
| Build | CMake 3.20+, macOS only |
| Deps | CMake FetchContent (all vendored) |

---

## Architecture

Five layers with strict unidirectional dependency: Data → Sim → (Renderer + UI) → App.

### 1. Data Layer
- **WorldBankFetcher**: Fetches 9 parameters per country at startup via World Bank REST API (libcurl + nlohmann/json). Falls back to `data/countries_seed.json` on network failure.
  - Parameters fetched: population, birth rate, death rate, net migration, TFR, life expectancy, GDP per capita, urbanization fraction, female education index
- **GeoJSONParser**: Loads country boundary polygons from the bundled Natural Earth 110m GeoJSON (`ne_110m_admin_0_countries.geojson`), converts lat/lon to sphere-surface vertices, uploads to VBOs. Admin-1 subdivisions (`ne_10m_admin_1_states_provinces.geojson`) used as districts in the PDE drill-down.
- **CountryDataStore**: In-memory store holding all `CountryState` structs. Single source of truth for both the simulation engine and renderer.

### 2. Simulation Engine

#### GlobalODEEngine (always running, all 195 countries)
Logistic ODE per country, stepped every sim tick:

```
dN/dt = (b - d + m) / 1000 · N · (1 - N/K)
```

Where `b` = birth rate, `d` = death rate, `m` = net migration (all per 1000/year), `K` = carrying capacity. SES vector `E` modulates `b` and `d` via empirical lookup tables calibrated from World Bank data.

Integration: 4th-order Runge-Kutta, inner timestep = 1 month, outer tick = 1 sim-year.

#### CountryPDESolver (one active country, drill-down only)
Full SDS McKendrick–Von Foerster PDE with operator splitting:

```
∂n/∂t + ∂n/∂a = −µ(a,s,x,t)·n + ∇·(D∇n) − ∇·(vn) + Tₛ[n] + σn·dW + Σqᵢn·dNᵢ
```

State: `n(a, s, x, t)` — density over age [0,100] × 4 SES strata × N_districts.  
Stored as `Eigen::MatrixXd` of shape `[101 × (4 · N_districts)]`.

Operator-splitting schedule (per sim-year):
| Sub-operator | Scheme | Inner step |
|---|---|---|
| Aging ∂n/∂a | Upwind finite difference | 1 year |
| Mortality/fertility | Implicit Euler | 1 year |
| Spatial diffusion | Finite volume, ADI | 1 month |
| Spatial advection | Upwind finite volume | 1 month |
| Stratum mobility Tₛ | Matrix exponential (Eigen) | 1 year |
| Brownian forcing | Euler–Maruyama | 1 week |
| Jump shocks | Ogata thinning | Event-driven |

Birth boundary condition at `a=0` uses intergenerational mobility kernel `T(s|s',x)`.  
Carrying capacity field `K(x,t)` and SES field `E(x,t)` evolve as coupled ODEs alongside `n`.

#### ShockSystem
User-injectable Poisson jump events:
- `PANDEMIC` — burst increase in death rate µ, age-weighted toward elderly
- `CONFLICT` — increased deaths + forced emigration, spatially localized
- `POLICY` — step change in birth rate via Heaviside function
- `TECH_LEAP` — increases carrying capacity K toward new ceiling Kmax
- `FAMINE` — reduces K + increases µ

#### SimClock
Controls simulation time: play/pause, speed 1x–100x (years per wall-clock second), current sim year. Broadcasts tick events to ODE engine and PDE solver.

### 3. Renderer (OpenGL 3.3)
- **GlobeRenderer**: UV sphere mesh (128×64 segments), NASA Blue Marble 8K texture, heatmap fragment shader maps growth rate to color (green=stable, blue=declining, red=high growth). Country boundary polygons rendered as line strips.
- **CountryHighlighter**: Ray–sphere intersection + point-in-polygon test for mouse picking. Selected country rendered with bright outline glow (additive blend pass).
- **ShaderManager**: Compiles/links GLSL shaders at startup from embedded string literals (no file I/O at runtime).

### 4. UI Layer (Dear ImGui)
- **GlobalStatsPanel** (top-left overlay): World population, current sim year, global growth rate, time speed slider.
- **CountryDetailPanel** (right dockable panel, appears on country click):
  - Country name, flag emoji, ISO code
  - Live ODE stats: population, birth rate, death rate, TFR, life expectancy, growth rate
  - Age pyramid: horizontal bar chart (5-year cohorts, M/F split from PDE state)
  - SES strata bars: 4-stratum population breakdown
  - District heatmap: mini 2D grid colored by local density (from PDE spatial state)
  - Parameter sliders: birth rate modifier (0.1–3.0×), death rate modifier, migration modifier, carrying capacity
  - Shock injection buttons: Pandemic / Conflict / Policy / Tech Leap / Famine
  - Population history chart (last 300 sim-years, ring buffer)
- **TimeControls** (bottom bar): Play/pause button, speed slider, year scrubber.
- **ShockPanel**: Global shock injection — applies to all countries simultaneously.

---

## Data Model

### CountryState (195 instances)
```cpp
struct CountryState {
    std::string code;            // ISO 3166-1 alpha-3
    std::string name;
    double population;
    double birth_rate;           // per 1000/year
    double death_rate;           // per 1000/year
    double net_migration;        // per 1000/year
    double tfr;
    double life_expectancy;
    double carrying_capacity;    // K
    double growth_rate;          // derived
    double ses_education;        // 0–1
    double ses_urbanization;     // 0–1
    double ses_income;           // GDP per capita USD
    double ses_healthcare;       // 0–1
    glm::vec3 heatmap_color;
    std::vector<glm::vec2> boundary_poly;
    std::deque<double> pop_history;  // ring buffer, 300 years
};
```

### PDEState (one active instance)
```cpp
struct PDEState {
    Eigen::MatrixXd n;        // [101 × (4 * n_districts)]
    Eigen::VectorXd K_field;  // carrying capacity per district
    Eigen::MatrixXd E_field;  // SES vector per district [4 × n_districts]
    int age_bins   = 101;
    int n_strata   = 4;
    int n_districts;
};
```

---

## File Structure

```
Simulation/
├── CMakeLists.txt
├── src/
│   ├── main.cpp
│   ├── app/App.{cpp,h}
│   ├── sim/
│   │   ├── CountryState.h
│   │   ├── GlobalODEEngine.{cpp,h}
│   │   ├── CountryPDESolver.{cpp,h}
│   │   ├── ShockSystem.{cpp,h}
│   │   └── SimClock.{cpp,h}
│   ├── data/
│   │   ├── WorldBankFetcher.{cpp,h}
│   │   ├── GeoJSONParser.{cpp,h}
│   │   └── CountryDataStore.{cpp,h}
│   ├── renderer/
│   │   ├── GlobeRenderer.{cpp,h}
│   │   ├── CountryHighlighter.{cpp,h}
│   │   └── ShaderManager.{cpp,h}
│   ├── ui/
│   │   ├── GlobalStatsPanel.{cpp,h}
│   │   ├── CountryDetailPanel.{cpp,h}
│   │   ├── TimeControls.{cpp,h}
│   │   └── ShockPanel.{cpp,h}
│   └── shaders/
│       ├── globe.vert / globe.frag
│       ├── heatmap.frag
│       └── outline.vert / outline.frag
├── assets/
│   └── earth_8k.jpg
├── data/
│   └── countries_seed.json
└── third_party/
    └── (glfw, glad, imgui, eigen, glm, nlohmann, stb — via FetchContent)
```

---

## Main Loop

```
startup:
  1. WorldBankFetcher::fetch() → CountryDataStore
  2. GeoJSONParser::load() → upload boundary VBOs
  3. GlobeRenderer::init() → compile shaders, upload sphere mesh + texture
  4. GlobalODEEngine::init(store)
  5. ImGui::init(glfw_window)

per-frame loop:
  1. SimClock::tick(delta_time) → may emit N sim-year events
  2. GlobalODEEngine::step(years) → update all CountryState populations
  3. GlobeRenderer::updateHeatmap(store) → upload color buffer to GPU
  4. GlobeRenderer::draw()
  5. CountryHighlighter::draw(selected)
  6. if drill_down_active: CountryPDESolver::step(years, pde_state)
  7. ImGui::render(store, pde_state, sim_params)
  8. glfwSwapBuffers()
```

---

## Constraints & Decisions

- **macOS only**: Uses OpenGL 3.3 core profile (available on all modern macOS via GLFW).
- **Network fallback**: If World Bank API is unreachable, `countries_seed.json` provides 2024 baseline values for all 195 countries.
- **PDE runs only when drill-down is open**: Keeps the global ODE loop at 60fps even at 100x speed.
- **Eigen for PDE only**: GLM handles all rendering math (vec3, mat4); Eigen is isolated to `sim/CountryPDESolver`.
- **No audio, no save/load in v1**: Out of scope.
