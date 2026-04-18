#include "SimClock.h"

double SimClock::tick(double delta_seconds) {
    if (paused_) return 0.0;
    double elapsed = delta_seconds * speed_;
    sim_time_ += elapsed;
    return elapsed;
}
