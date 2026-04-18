#pragma once
#include <string>
#include <functional>
#include <vector>
#include "CountryDataStore.h"

class WorldBankFetcher {
public:
    // Fetches World Bank data for all countries asynchronously.
    // on_complete is called on the background fetch thread with (success, updates).
    // Caller must marshal the updates to the main thread before applying to the live store.
    // Do not touch GL or ImGui state from this callback.
    static void fetch(CountryDataStore& store,
                      const std::string& seed_path,
                      std::function<void(bool, std::vector<CountryState>)> on_complete);

private:
    static std::string http_get(const std::string& url);
    static void parse_wb_response(const std::string& json,
                                  const std::string& indicator,
                                  CountryDataStore& store);
    static void load_seed(CountryDataStore& store, const std::string& path);
};
