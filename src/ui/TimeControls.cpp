#include "TimeControls.h"
#include <imgui.h>

void TimeControls::draw(SimParams& params, SimClock& clock) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({0, io.DisplaySize.y - 50}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({io.DisplaySize.x, 50}, ImGuiCond_Always);
    ImGui::Begin("##TimeBar", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse);

    if (ImGui::Button(params.paused ? "  Play  " : "  Pause  ")) {
        params.paused = !params.paused;
        clock.set_paused(params.paused);
    }
    ImGui::SameLine();
    float speed = static_cast<float>(params.speed);
    ImGui::SetNextItemWidth(200);
    if (ImGui::SliderFloat("Speed", &speed, 1.0f, 100.0f, "%.0fx")) {
        params.speed = speed;
        clock.set_speed(speed);
    }
    ImGui::SameLine();
    ImGui::Text("Year: %d", params.sim_year);
    ImGui::End();
}
