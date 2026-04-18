#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <mutex>
#include <vector>
#include <atomic>
#include "../data/CountryDataStore.h"
#include "../data/WorldBankFetcher.h"
#include "../data/GeoJSONParser.h"
#include "../sim/CountryState.h"
#include "../sim/SimClock.h"
#include "../sim/GlobalODEEngine.h"
#include "../sim/CountryPDESolver.h"
#include "../sim/ShockSystem.h"
#include "../renderer/ShaderManager.h"
#include "../renderer/GlobeRenderer.h"
#include "../renderer/CountryHighlighter.h"
#include "../ui/GlobalStatsPanel.h"
#include "../ui/CountryDetailPanel.h"
#include "../ui/TimeControls.h"
#include "../ui/ShockPanel.h"

class App {
public:
    bool init(GLFWwindow* window);
    void update(double delta);
    void render();
    void on_mouse_click(int x, int y);
    void shutdown();

private:
    GLFWwindow* window_ = nullptr;

    CountryDataStore   store_;
    SimParams          params_;
    SimClock           clock_;
    GlobalODEEngine    ode_;
    CountryPDESolver   pde_solver_;
    PDEState           pde_state_;
    ShockSystem        shocks_;
    ShaderManager      shaders_;
    GlobeRenderer      globe_;
    CountryHighlighter picker_;
    GlobalStatsPanel   stats_panel_;
    CountryDetailPanel detail_panel_;
    TimeControls       time_controls_;
    ShockPanel         shock_panel_;

    float globe_rotation_     = 0.0f;
    float auto_rotate_speed_  = 0.002f;

    std::atomic<bool>    data_loaded_{false};
    std::atomic<bool>    boundaries_loaded_{false};

    // Background fetch posts here; main thread merges each frame.
    std::mutex                  pending_mutex_;
    std::vector<CountryState>   pending_updates_;
    std::atomic<bool>           has_pending_{false};

    void drain_pending_updates();
};
