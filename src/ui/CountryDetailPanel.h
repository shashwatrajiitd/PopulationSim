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
