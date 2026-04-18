#include "ShockSystem.h"
#include <algorithm>

void ShockSystem::apply_pandemic(CountryState& cs, double magnitude) {
    cs.death_rate_mod *= (1.0 + 0.5 * magnitude);
}
void ShockSystem::apply_conflict(CountryState& cs, double magnitude) {
    cs.death_rate_mod *= (1.0 + 0.3 * magnitude);
    cs.migration_mod  *= (1.0 + 0.8 * magnitude);
}
void ShockSystem::apply_policy(CountryState& cs, double magnitude) {
    cs.birth_rate_mod *= (1.0 - 0.2 * magnitude);
    cs.birth_rate_mod  = std::max(cs.birth_rate_mod, 0.1);
}
void ShockSystem::apply_tech_leap(CountryState& cs, double magnitude) {
    cs.carrying_capacity *= (1.0 + 0.5 * magnitude);
}
void ShockSystem::apply_famine(CountryState& cs, double magnitude) {
    cs.carrying_capacity *= (1.0 - 0.3 * magnitude);
    cs.death_rate_mod    *= (1.0 + 0.4 * magnitude);
}

void ShockSystem::inject(const ShockEvent& event, CountryDataStore& store) {
    auto apply = [&](CountryState& cs) {
        switch (event.type) {
            case ShockType::PANDEMIC:  apply_pandemic(cs,  event.magnitude); break;
            case ShockType::CONFLICT:  apply_conflict(cs,  event.magnitude); break;
            case ShockType::POLICY:    apply_policy(cs,    event.magnitude); break;
            case ShockType::TECH_LEAP: apply_tech_leap(cs, event.magnitude); break;
            case ShockType::FAMINE:    apply_famine(cs,    event.magnitude); break;
        }
    };

    if (event.target_code.empty()) {
        for (auto& cs : store.all()) apply(cs);
    } else {
        auto* cs = store.find(event.target_code);
        if (cs) apply(*cs);
    }

    // Transient shocks (pandemic, conflict, famine) decay over 3 years.
    // Policy and tech leap are permanent step changes.
    if (event.type != ShockType::POLICY && event.type != ShockType::TECH_LEAP)
        active_.push_back({event, 3.0});
}

void ShockSystem::decay(CountryDataStore& store, double years) {
    for (auto& s : active_) {
        s.years_remaining -= years;
        double factor = std::min(years / 3.0, 1.0) * 0.3;
        auto reverse = [&](CountryState& cs) {
            if (s.event.type == ShockType::PANDEMIC || s.event.type == ShockType::FAMINE)
                cs.death_rate_mod = std::max(1.0, cs.death_rate_mod - factor * s.event.magnitude);
            if (s.event.type == ShockType::CONFLICT)
                cs.migration_mod  = std::max(1.0, cs.migration_mod  - factor * s.event.magnitude);
        };
        if (s.event.target_code.empty())
            for (auto& cs : store.all()) reverse(cs);
        else {
            auto* cs = store.find(s.event.target_code);
            if (cs) reverse(*cs);
        }
    }
    active_.erase(std::remove_if(active_.begin(), active_.end(),
        [](auto& s){ return s.years_remaining <= 0; }), active_.end());
}
