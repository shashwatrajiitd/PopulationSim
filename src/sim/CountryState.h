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
    std::vector<glm::vec2> boundary_poly;  // lon/lat pairs (GeoJSON order: x=longitude, y=latitude)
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
