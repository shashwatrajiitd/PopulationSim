#pragma once

class SimClock {
public:
    SimClock() = default;

    // Call every frame with wall-clock delta in seconds.
    // Returns how many sim-years elapsed this frame (may be 0 or fractional).
    double tick(double delta_seconds);

    void   set_speed(double years_per_second) { speed_ = years_per_second; }
    double speed()    const { return speed_; }
    void   set_paused(bool p) { paused_ = p; }
    bool   paused()   const  { return paused_; }
    int    sim_year() const  { return static_cast<int>(sim_time_); }
    double sim_time() const  { return sim_time_; }
    void   set_sim_time(double t) { sim_time_ = t; }

private:
    double speed_    = 5.0;
    bool   paused_   = false;
    double sim_time_ = 2024.0;
};
