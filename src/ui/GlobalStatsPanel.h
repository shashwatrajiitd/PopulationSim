#pragma once
#include "../data/CountryDataStore.h"
#include "../sim/CountryState.h"

class GlobalStatsPanel {
public:
    void draw(const CountryDataStore& store, const SimParams& params);
};
