#include "CountryDataStore.h"
#include <mutex>

void CountryDataStore::add(const CountryState& cs) {
    index_[cs.code] = countries_.size();
    countries_.push_back(cs);
}

CountryState* CountryDataStore::find(const std::string& code) {
    auto it = index_.find(code);
    if (it == index_.end()) return nullptr;
    return &countries_[it->second];
}

const CountryState* CountryDataStore::find(const std::string& code) const {
    auto it = index_.find(code);
    if (it == index_.end()) return nullptr;
    return &countries_[it->second];
}

void CountryDataStore::merge(const std::vector<CountryState>& updates) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& u : updates) {
        if (u.code.empty()) continue;
        auto* existing = find(u.code);
        if (existing) {
            // Update numeric fields; preserve boundary_poly and history
            existing->population       = u.population > 0       ? u.population       : existing->population;
            existing->birth_rate       = u.birth_rate > 0        ? u.birth_rate       : existing->birth_rate;
            existing->death_rate       = u.death_rate > 0        ? u.death_rate       : existing->death_rate;
            existing->net_migration    = u.net_migration != 0    ? u.net_migration    : existing->net_migration;
            existing->tfr              = u.tfr > 0               ? u.tfr              : existing->tfr;
            existing->life_expectancy  = u.life_expectancy > 0   ? u.life_expectancy  : existing->life_expectancy;
            existing->carrying_capacity= u.carrying_capacity > 0 ? u.carrying_capacity: existing->carrying_capacity;
            existing->growth_rate      = (u.growth_rate != 0.0) ? u.growth_rate : existing->growth_rate;
            existing->ses_education    = u.ses_education > 0     ? u.ses_education    : existing->ses_education;
            existing->ses_urbanization = u.ses_urbanization > 0  ? u.ses_urbanization : existing->ses_urbanization;
            existing->ses_income       = u.ses_income > 0        ? u.ses_income       : existing->ses_income;
            existing->ses_healthcare   = u.ses_healthcare > 0    ? u.ses_healthcare   : existing->ses_healthcare;
        } else {
            add(u);
        }
    }
}
