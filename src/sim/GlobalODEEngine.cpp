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
    double K = cs.carrying_capacity > 0 ? cs.carrying_capacity : 1e9;
    return r * N * (1.0 - N / K);
}

void GlobalODEEngine::step(CountryDataStore& store, double years) {
    if (years <= 0) return;
    // Inner timestep: 1 month = 1/12 year
    const double dt = 1.0 / 12.0;
    int steps = std::max(1, static_cast<int>(years / dt));
    double actual_dt = years / steps;

    for (auto& cs : store.all()) {
        double N = cs.population;
        // RK4 integration
        for (int i = 0; i < steps; ++i) {
            double k1 = dNdt(cs, N);
            double k2 = dNdt(cs, N + 0.5 * actual_dt * k1);
            double k3 = dNdt(cs, N + 0.5 * actual_dt * k2);
            double k4 = dNdt(cs, N + actual_dt * k3);
            N += actual_dt * (k1 + 2*k2 + 2*k3 + k4) / 6.0;
            N = std::max(N, 0.0);
        }
        cs.population   = N;
        cs.growth_rate  = (effective_birth_rate(cs) - effective_death_rate(cs)
                           + cs.net_migration * cs.migration_mod) / 1000.0;

        // Heatmap color: blue = shrinking, green = stable, red = high growth
        float gr = static_cast<float>(cs.growth_rate);
        if (gr < 0)
            cs.heatmap_color = glm::mix(glm::vec3(0.1f, 0.1f, 0.9f),
                                        glm::vec3(0.2f, 0.8f, 0.2f),
                                        std::clamp(1.0f + gr * 20.0f, 0.0f, 1.0f));
        else
            cs.heatmap_color = glm::mix(glm::vec3(0.2f, 0.8f, 0.2f),
                                        glm::vec3(0.9f, 0.1f, 0.1f),
                                        std::clamp(gr * 30.0f, 0.0f, 1.0f));

        cs.push_history();
    }
}
