#pragma once
#include "../sim/CountryState.h"
#include "../sim/ShockSystem.h"
#include "../data/CountryDataStore.h"

class ShockPanel {
public:
    void draw(SimParams& params, ShockSystem& shocks, CountryDataStore& store);
};
