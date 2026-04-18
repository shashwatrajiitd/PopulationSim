#include "WorldBankFetcher.h"
#include "CountryDataStore.h"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <thread>
#include <iostream>
#include <unordered_map>
#include <algorithm>

using json = nlohmann::json;

static size_t write_cb(char* ptr, size_t size, size_t nmemb, std::string* data) {
    data->append(ptr, size * nmemb);
    return size * nmemb;
}

std::string WorldBankFetcher::http_get(const std::string& url) {
    CURL* curl = curl_easy_init();
    if (!curl) return "";
    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    return (res == CURLE_OK) ? response : "";
}

// World Bank indicator codes
static const std::vector<std::pair<std::string,std::string>> WB_INDICATORS = {
    {"SP.POP.TOTL",  "population"},
    {"SP.DYN.CBRT.IN","birth_rate"},
    {"SP.DYN.CDRT.IN","death_rate"},
    {"SM.POP.NETM",  "net_migration"},
    {"SP.DYN.TFRT.IN","tfr"},
    {"SP.DYN.LE00.IN","life_expectancy"},
    {"NY.GDP.PCAP.CD","gdp_per_capita"},
    {"SP.URB.TOTL.IN.ZS","urbanization"},
    {"SE.ADT.LITR.ZS","education"},
};

void WorldBankFetcher::parse_wb_response(const std::string& body,
                                          const std::string& field,
                                          CountryDataStore& store) {
    if (body.empty()) return;
    try {
        auto j = json::parse(body);
        if (!j.is_array() || j.size() < 2) return;
        for (auto& entry : j[1]) {
            if (!entry.contains("countryiso3code") || entry["value"].is_null()) continue;
            std::string code = entry["countryiso3code"].get<std::string>();
            double val = entry["value"].get<double>();
            auto* cs = store.find(code);
            if (!cs) continue;
            if      (field == "population")      cs->population        = val;
            else if (field == "birth_rate")      cs->birth_rate        = val;
            else if (field == "death_rate")      cs->death_rate        = val;
            else if (field == "net_migration")   cs->net_migration     = val / std::max(cs->population, 1.0) * 1000.0;
            else if (field == "tfr")             cs->tfr               = val;
            else if (field == "life_expectancy") cs->life_expectancy   = val;
            else if (field == "gdp_per_capita")  cs->ses_income        = val;
            else if (field == "urbanization")    cs->ses_urbanization  = val / 100.0;
            else if (field == "education")       cs->ses_education     = val / 100.0;
        }
    } catch (...) {}
}

void WorldBankFetcher::load_seed(CountryDataStore& store, const std::string& path) {
    std::ifstream f(path);
    if (!f) return;
    json j;
    try {
        j = json::parse(f);
    } catch (const std::exception& e) {
        std::cerr << "Seed file parse error: " << e.what() << "\n";
        return;
    }
    for (auto& entry : j) {
        try {
            CountryState cs;
            cs.code             = entry["code"].get<std::string>();
            cs.name             = entry["name"].get<std::string>();
            cs.population       = entry.value("population", 0.0);
            cs.birth_rate       = entry.value("birth_rate", 20.0);
            cs.death_rate       = entry.value("death_rate", 8.0);
            cs.net_migration    = entry.value("net_migration", 0.0);
            cs.tfr              = entry.value("tfr", 2.1);
            cs.life_expectancy  = entry.value("life_expectancy", 72.0);
            cs.ses_income       = entry.value("gdp_per_capita", 5000.0);
            cs.ses_urbanization = entry.value("urbanization", 0.5);
            cs.ses_education    = entry.value("education", 0.5);
            cs.carrying_capacity = cs.population * 3.0;
            cs.growth_rate      = (cs.birth_rate - cs.death_rate + cs.net_migration) / 1000.0;
            store.add(cs);
        } catch (const std::exception& e) {
            std::cerr << "Seed entry parse error: " << e.what() << "\n";
        }
    }
}

void WorldBankFetcher::fetch(CountryDataStore& store,
                              const std::string& seed_path,
                              std::function<void(bool, std::vector<CountryState>)> on_complete) {
    // Load seed synchronously first — main thread can display seed data immediately.
    load_seed(store, seed_path);

    // Fetch live API data on a background thread.
    // All state is local to the thread; no shared store is touched.
    // on_complete is called on the background thread — caller must marshal to main thread
    // before applying updates to the live store or touching GL/ImGui state.
    std::thread([on_complete]() {
        // Per-country field accumulator: code -> { field_name -> value }
        std::vector<std::pair<std::string, std::unordered_map<std::string, double>>> results;
        bool any_ok = false;

        for (auto& [indicator, field] : WB_INDICATORS) {
            std::string url = "https://api.worldbank.org/v2/country/all/indicator/"
                              + indicator + "?format=json&mrv=1&per_page=300";
            std::string body = http_get(url);
            if (!body.empty()) {
                try {
                    auto j = json::parse(body);
                    if (j.is_array() && j.size() >= 2) {
                        for (auto& entry : j[1]) {
                            if (!entry.contains("countryiso3code") || entry["value"].is_null()) continue;
                            std::string code = entry["countryiso3code"].get<std::string>();
                            double val = entry["value"].get<double>();
                            auto it = std::find_if(results.begin(), results.end(),
                                [&code](const auto& r) { return r.first == code; });
                            if (it == results.end()) {
                                results.push_back({code, {}});
                                it = results.end() - 1;
                            }
                            it->second[field] = val;
                        }
                        any_ok = true;
                    }
                } catch (...) {
                    std::cerr << "Parse error for indicator " << field << "\n";
                }
            }
        }

        // Build typed CountryState vector from accumulated results.
        std::vector<CountryState> updates;
        for (auto& [code, fields] : results) {
            if (code.size() != 3) continue;
            CountryState cs;
            cs.code = code;
            if (fields.count("population"))      cs.population       = fields.at("population");
            if (fields.count("birth_rate"))      cs.birth_rate       = fields.at("birth_rate");
            if (fields.count("death_rate"))      cs.death_rate       = fields.at("death_rate");
            // SM.POP.NETM is a 5-year cumulative total — divide by 5 for annual, then
            // convert to per-1000 rate relative to population.
            if (fields.count("net_migration") && cs.population > 0)
                cs.net_migration = (fields.at("net_migration") / 5.0) / cs.population * 1000.0;
            if (fields.count("tfr"))             cs.tfr              = fields.at("tfr");
            if (fields.count("life_expectancy")) cs.life_expectancy  = fields.at("life_expectancy");
            if (fields.count("gdp_per_capita"))  cs.ses_income       = fields.at("gdp_per_capita");
            if (fields.count("urbanization"))    cs.ses_urbanization = fields.at("urbanization") / 100.0;
            if (fields.count("education"))       cs.ses_education    = fields.at("education") / 100.0;
            cs.growth_rate    = (cs.birth_rate - cs.death_rate + cs.net_migration) / 1000.0;
            cs.ses_healthcare = std::min(1.0, cs.ses_income / 60000.0);
            cs.carrying_capacity = cs.population > 0 ? cs.population * 3.0 : 1e8;
            updates.push_back(cs);
        }

        on_complete(any_ok, std::move(updates));
    }).detach();
}
