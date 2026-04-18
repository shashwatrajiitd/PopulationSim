#include "GlobalStatsPanel.h"
#include <imgui.h>

void GlobalStatsPanel::draw(const CountryDataStore& store, const SimParams& params) {
    ImGui::SetNextWindowPos({10, 10}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({280, 120}, ImGuiCond_Always);
    ImGui::Begin("World Overview", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    double world_pop = 0;
    double world_gr  = 0;
    for (auto& cs : store.all()) {
        world_pop += cs.population;
        world_gr  += cs.growth_rate;
    }
    if (!store.all().empty()) world_gr /= static_cast<double>(store.all().size());

    ImGui::Text("Year: %d", params.sim_year);
    ImGui::Text("World Population: %.2f B", world_pop / 1e9);
    ImGui::Text("Avg Growth Rate:  %+.3f%%", world_gr * 100.0);
    ImGui::Text("Countries loaded: %zu", store.size());
    ImGui::Text("Speed: %.0fx  %s", params.speed, params.paused ? "[PAUSED]" : "[RUNNING]");
    ImGui::End();
}
