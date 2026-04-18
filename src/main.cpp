#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <curl/curl.h>
#include <iostream>
#include "app/App.h"

static App* g_app = nullptr;

static void mouse_button_callback(GLFWwindow* w, int button, int action, int /*mods*/) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        double xpos = 0, ypos = 0;
        glfwGetCursorPos(w, &xpos, &ypos);
        if (g_app) g_app->on_mouse_click(static_cast<int>(xpos), static_cast<int>(ypos));
    }
}

int main() {
    if (!glfwInit()) {
        std::cerr << "GLFW init failed\n";
        return 1;
    }
    // libcurl global init — required before any curl_easy_init from background threads
    curl_global_init(CURL_GLOBAL_DEFAULT);

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);  // macOS
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(1600, 900,
        "Population Dynamics Simulator", nullptr, nullptr);
    if (!window) {
        std::cerr << "Window creation failed\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "GLAD init failed\n";
        return 1;
    }

    App app;
    g_app = &app;
    glfwSetMouseButtonCallback(window, mouse_button_callback);

    if (!app.init(window)) {
        std::cerr << "App init failed\n";
        return 1;
    }

    double last_time = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        double now   = glfwGetTime();
        double delta = now - last_time;
        last_time    = now;

        glfwPollEvents();
        app.update(delta);
        app.render();
        glfwSwapBuffers(window);
    }

    app.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    curl_global_cleanup();
    return 0;
}
