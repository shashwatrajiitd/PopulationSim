#include "CountryPDESolver.h"
#include <unsupported/Eigen/MatrixFunctions>  // matrix exponential
#include <cmath>
#include <algorithm>

CountryPDESolver::CountryPDESolver() : rng_(std::random_device{}()) {}

void CountryPDESolver::init(PDEState& pde, const CountryState& cs) {
    int D = std::max(1, pde.n_districts);
    pde.init(D);

    // Distribute population across age (exponential age profile) and strata (uniform)
    double total = cs.population;
    for (int a = 0; a < pde.age_bins; ++a) {
        double age_weight = std::exp(-0.015 * a);
        for (int s = 0; s < pde.n_strata; ++s)
            for (int d = 0; d < D; ++d)
                pde.n(a, s * D + d) = total * age_weight / (pde.n_strata * D * 20.0);
    }
    double sum = pde.n.sum();
    if (sum > 0) pde.n *= (total / sum);

    for (int d = 0; d < D; ++d) {
        pde.K_field(d) = cs.carrying_capacity / D;
        pde.E_field(0, d) = cs.ses_education;
        pde.E_field(1, d) = cs.ses_urbanization;
        pde.E_field(2, d) = cs.ses_income / 100000.0;
        pde.E_field(3, d) = cs.ses_healthcare;
    }
    pde.country_code = cs.code;
}

// Age-specific mortality rate: Gompertz-Makeham
double CountryPDESolver::mu(int age, int stratum, const CountryState& cs) const {
    (void)stratum;
    double base = 0.0003 * std::exp(0.08 * age);
    double makeham = cs.death_rate / 1000.0 * 0.3;
    double health_mod = 1.0 - 0.3 * cs.ses_healthcare;
    return (base + makeham) * health_mod * cs.death_rate_mod;
}

// Age-specific fertility rate: bell curve centered at age 28, reproductive window 15-49
double CountryPDESolver::beta(int age, int stratum, const CountryState& cs) const {
    (void)stratum;
    if (age < 15 || age > 49) return 0.0;
    double peak = std::exp(-0.5 * std::pow((age - 28.0) / 7.0, 2.0));
    double edu_suppress = 1.0 - 0.4 * cs.ses_education;
    return (cs.birth_rate / 1000.0) * peak * edu_suppress * cs.birth_rate_mod;
}

// Upwind finite difference aging: shift each age-bin forward by (dt) years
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

    // Mortality: implicit Euler — n_new = n / (1 + mu*dt)
    for (int a = 0; a < pde.age_bins; ++a)
        for (int s = 0; s < S; ++s)
            for (int d = 0; d < D; ++d) {
                double m = mu(a, s, cs);
                pde.n(a, s*D+d) /= (1.0 + m * dt);
            }

    // Birth renewal: newborn inherits parent stratum (identity kernel T)
    for (int d = 0; d < D; ++d) {
        for (int s = 0; s < S; ++s) {
            double births = 0.0;
            for (int a = 15; a < 50 && a < pde.age_bins; ++a)
                births += beta(a, s, cs) * pde.n(a, s*D+d) * dt;
            pde.n(0, s*D+d) += births;
        }
    }
}

// Spatial diffusion: 1-D Laplacian across district indices (simple explicit)
void CountryPDESolver::step_diffusion(PDEState& pde, double dt) {
    int D = pde.n_districts;
    if (D < 2) return;
    double D_coeff = 0.01;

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

// Stratum mobility: matrix exponential on 4x4 Markov generator
void CountryPDESolver::step_stratum_mobility(PDEState& pde, double dt) {
    Eigen::Matrix4d Q;
    Q << -0.05,  0.05,  0.00,  0.00,
          0.01, -0.06,  0.05,  0.00,
          0.00,  0.01, -0.06,  0.05,
          0.00,  0.00,  0.01, -0.01;

    Eigen::Matrix4d T = (Q * dt).exp();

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

// Euler-Maruyama: add sigma*n*dW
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
    if (years <= 0) return;

    int outer_steps = std::max(1, static_cast<int>(years));
    double dt_year  = years / outer_steps;

    for (int i = 0; i < outer_steps; ++i) {
        step_aging(pde, dt_year);
        step_mortality_fertility(pde, cs, dt_year);

        int monthly = 12;
        double dt_month = dt_year / monthly;
        for (int m = 0; m < monthly; ++m)
            step_diffusion(pde, dt_month);

        step_stratum_mobility(pde, dt_year);

        int weekly = std::max(1, static_cast<int>(dt_year * 52));
        double dt_week = dt_year / weekly;
        for (int w = 0; w < weekly; ++w)
            step_brownian(pde, dt_week);
    }
}

Eigen::VectorXd CountryPDESolver::age_pyramid(const PDEState& pde) const {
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
