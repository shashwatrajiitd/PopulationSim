#include "ShockPanel.h"
#include <imgui.h>

void ShockPanel::draw(SimParams& params, ShockSystem& shocks, CountryDataStore& store) {
    ImGui::SetNextWindowPos({10, 140}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({180, 180}, ImGuiCond_Always);
    ImGui::Begin("Shock Events", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    const std::string& target = params.selected_country;
    ImGui::Text("Target: %s", target.empty() ? "Global" : target.c_str());
    ImGui::Separator();

    auto inject = [&](ShockType t) {
        ShockEvent e;
        e.type        = t;
        e.target_code = target;
        e.magnitude   = 1.0;
        e.sim_year    = params.sim_year;
        shocks.inject(e, store);
    };

    if (ImGui::Button("Pandemic",  {160, 22})) inject(ShockType::PANDEMIC);
    if (ImGui::Button("Conflict",  {160, 22})) inject(ShockType::CONFLICT);
    if (ImGui::Button("Policy",    {160, 22})) inject(ShockType::POLICY);
    if (ImGui::Button("Tech Leap", {160, 22})) inject(ShockType::TECH_LEAP);
    if (ImGui::Button("Famine",    {160, 22})) inject(ShockType::FAMINE);
    ImGui::End();
}
