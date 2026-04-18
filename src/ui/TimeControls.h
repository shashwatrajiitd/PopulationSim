#pragma once
#include "../sim/CountryState.h"
#include "../sim/SimClock.h"

class TimeControls {
public:
    void draw(SimParams& params, SimClock& clock);
};
