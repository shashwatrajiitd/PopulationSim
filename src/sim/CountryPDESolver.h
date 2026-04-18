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

    // Sum PDE state over strata and districts to get age-pyramid vector (101 values)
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
