#include "App.h"
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>

bool App::init(GLFWwindow* window) {
    window_ = window;

    // ImGui setup
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // GL setup
    glEnable(GL_DEPTH_TEST);

    // Renderer setup (compiles shaders, loads globe texture)
    globe_.init(shaders_);

    // Kick off data load.
    // on_complete fires on the background thread — we stash updates in pending_updates_
    // and merge on the main thread during update().
    WorldBankFetcher::fetch(store_, "data/countries_seed.json",
        [this](bool ok, std::vector<CountryState> updates) {
            std::cout << (ok ? "World Bank data loaded."
                             : "Using seed only (World Bank unreachable).") << "\n";
            {
                std::lock_guard<std::mutex> lock(pending_mutex_);
                pending_updates_ = std::move(updates);
                has_pending_.store(true);
            }
        });

    // Seed is loaded synchronously inside fetch() — safe to load boundaries + init ODE now.
    GeoJSONParser::load_countries("data/ne_110m_admin_0_countries.geojson", store_);
    ode_.init(store_);
    data_loaded_.store(true);
    boundaries_loaded_.store(true);

    return true;
}

void App::drain_pending_updates() {
    if (!has_pending_.load()) return;
    std::vector<CountryState> updates;
    {
        std::lock_guard<std::mutex> lock(pending_mutex_);
        updates.swap(pending_updates_);
        has_pending_.store(false);
    }
    if (!updates.empty()) {
        store_.merge(updates);
        // Refresh heatmap colors after merge
        ode_.step(store_, 0.0);  // no-op
    }
}

void App::update(double delta) {
    drain_pending_updates();
    if (!data_loaded_.load()) return;

    double years = clock_.tick(delta);
    params_.sim_year = clock_.sim_year();

    if (years > 0) {
        ode_.step(store_, years);
        shocks_.decay(store_, years);

        if (params_.drill_down_active && !params_.selected_country.empty()) {
            auto* cs = store_.find(params_.selected_country);
            if (cs) pde_solver_.step(pde_state_, *cs, years);
        }
    }

    if (!params_.paused)
        globe_rotation_ += auto_rotate_speed_;
}

void App::render() {
    int w = 0, h = 0;
    glfwGetFramebufferSize(window_, &w, &h);
    glViewport(0, 0, w, h);
    glClearColor(0.02f, 0.02f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 proj  = glm::perspective(glm::radians(45.0f),
                                        (float)w / std::max(1, h),
                                        0.1f, 100.0f);
    glm::mat4 view  = glm::lookAt(glm::vec3(0, 0, 2.8f),
                                   glm::vec3(0),
                                   glm::vec3(0, 1, 0));
    glm::mat4 model = glm::rotate(glm::mat4(1.0f), globe_rotation_, {0, 1, 0});
    glm::mat4 mvp   = proj * view * model;

    globe_.draw(view, proj, globe_rotation_, shaders_);
    if (boundaries_loaded_.load()) {
        globe_.draw_boundaries(store_, mvp, shaders_);
        picker_.draw_outline(params_.selected_country, store_, mvp, shaders_);
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    if (data_loaded_.load()) {
        stats_panel_.draw(store_, params_);
        time_controls_.draw(params_, clock_);
        shock_panel_.draw(params_, shocks_, store_);
        detail_panel_.draw(params_, store_, pde_state_, pde_solver_);
    } else {
        ImGui::SetNextWindowPos({(float)w / 2 - 100, (float)h / 2 - 20});
        ImGui::Begin("##loading", nullptr, ImGuiWindowFlags_NoDecoration);
        ImGui::Text("Loading data...");
        ImGui::End();
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void App::on_mouse_click(int x, int y) {
    if (!boundaries_loaded_.load()) return;

    // Ignore clicks that landed on ImGui panels
    if (ImGui::GetIO().WantCaptureMouse) return;

    int w = 0, h = 0;
    glfwGetFramebufferSize(window_, &w, &h);
    glm::mat4 proj = glm::perspective(glm::radians(45.0f),
                                       (float)w / std::max(1, h),
                                       0.1f, 100.0f);
    glm::mat4 view = glm::lookAt(glm::vec3(0, 0, 2.8f),
                                  glm::vec3(0), glm::vec3(0, 1, 0));

    std::string code = picker_.pick(x, y, w, h, view, proj,
                                     globe_rotation_, store_);
    if (!code.empty()) {
        params_.selected_country  = code;
        params_.drill_down_active = true;
        auto* cs = store_.find(code);
        if (cs) {
            auto districts = GeoJSONParser::load_districts(
                "data/ne_10m_admin_1_states_provinces.geojson", cs->code);
            pde_state_.n_districts = std::max<int>(1, static_cast<int>(districts.size()));
            pde_solver_.init(pde_state_, *cs);
        }
    }
}

void App::shutdown() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}
