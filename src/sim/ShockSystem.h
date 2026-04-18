#pragma once
#include <vector>
#include "CountryState.h"
#include "../data/CountryDataStore.h"

class ShockSystem {
public:
    void inject(const ShockEvent& event, CountryDataStore& store);

    // Call each sim-year to decay transient shocks back toward baseline.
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
