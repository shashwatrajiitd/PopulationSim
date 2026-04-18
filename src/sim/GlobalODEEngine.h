#pragma once
#include "CountryState.h"
#include "../data/CountryDataStore.h"

class GlobalODEEngine {
public:
    void init(CountryDataStore& store);

    // Advances all countries by `years` sim-years using RK4 logistic ODE.
    void step(CountryDataStore& store, double years);

private:
    // Returns dN/dt for the logistic ODE at state N
    double dNdt(const CountryState& cs, double N) const;

    // SES modulates birth and death rates
    double effective_birth_rate(const CountryState& cs) const;
    double effective_death_rate(const CountryState& cs) const;
};
