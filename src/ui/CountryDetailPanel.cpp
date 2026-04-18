#include "CountryDetailPanel.h"
#include <imgui.h>
#include <vector>
#include <string>
#include <cfloat>
#include <cstdio>
#include <algorithm>

void CountryDetailPanel::draw(SimParams& params,
                               CountryDataStore& store,
                               PDEState& pde,
                               CountryPDESolver& solver) {
    if (!params.drill_down_active || params.selected_country.empty()) return;

    auto* cs = store.find(params.selected_country);
    if (!cs) return;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({io.DisplaySize.x - 380, 10}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({370, io.DisplaySize.y - 70}, ImGuiCond_Always);
    ImGui::Begin(cs->name.c_str(), &params.drill_down_active,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

    // Live ODE stats
    ImGui::Text("Population:     %.2f M", cs->population / 1e6);
    ImGui::Text("Birth rate:     %.1f /1000", cs->birth_rate * cs->birth_rate_mod);
    ImGui::Text("Death rate:     %.1f /1000", cs->death_rate * cs->death_rate_mod);
    ImGui::Text("TFR:            %.2f", cs->tfr);
    ImGui::Text("Life expect:    %.1f yrs", cs->life_expectancy);
    ImGui::Text("Growth rate:    %+.3f%%", cs->growth_rate * 100.0);
    ImGui::Separator();

    // Parameter sliders
    float bmod = static_cast<float>(cs->birth_rate_mod);
    float dmod = static_cast<float>(cs->death_rate_mod);
    float mmod = static_cast<float>(cs->migration_mod);
    if (ImGui::SliderFloat("Birth rate mod", &bmod, 0.1f, 3.0f)) cs->birth_rate_mod = bmod;
    if (ImGui::SliderFloat("Death rate mod", &dmod, 0.1f, 3.0f)) cs->death_rate_mod = dmod;
    if (ImGui::SliderFloat("Migration mod",  &mmod, 0.0f, 5.0f)) cs->migration_mod  = mmod;
    ImGui::Separator();

    // Age pyramid (5-year bins, sums 20 bins above 100 into top cohort)
    ImGui::Text("Age Pyramid:");
    if (pde.country_code == cs->code && pde.age_bins > 0) {
        auto pyramid = solver.age_pyramid(pde);
        double max_p = pyramid.maxCoeff();
        if (max_p > 0) {
            for (int a = 100; a >= 0; a -= 5) {
                double val = 0;
                for (int i = a; i < std::min(a + 5, 101); ++i) val += pyramid(i);
                char label[16];
                std::snprintf(label, sizeof(label), "%3d+", a);
                ImGui::Text("%s", label);
                ImGui::SameLine();
                ImGui::ProgressBar(
                    static_cast<float>(val / max_p / 5.0),
                    {200, 10});
            }
        }
    } else {
        ImGui::TextDisabled("(PDE not initialized)");
    }
    ImGui::Separator();

    // Stratum breakdown
    ImGui::Text("SES Strata:");
    if (pde.country_code == cs->code) {
        auto strata = solver.stratum_totals(pde);
        double strata_total = strata.sum();
        const char* labels[] = {"Low SES", "Mid-Low", "Mid-High", "High SES"};
        for (int s = 0; s < 4; ++s) {
            ImGui::Text("%-9s", labels[s]);
            ImGui::SameLine();
            ImGui::ProgressBar(
                strata_total > 0 ? static_cast<float>(strata(s) / strata_total) : 0.0f,
                {200, 14});
        }
    }
    ImGui::Separator();

    // Population history chart
    ImGui::Text("Population history:");
    if (!cs->pop_history.empty()) {
        std::vector<float> hist(cs->pop_history.begin(), cs->pop_history.end());
        for (auto& v : hist) v /= 1e6f;
        ImGui::PlotLines("##hist", hist.data(), static_cast<int>(hist.size()),
                         0, nullptr, 0.0f, FLT_MAX, {340, 80});
    }
    ImGui::End();
}
