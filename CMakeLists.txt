cmake_minimum_required(VERSION 3.20)
project(PopulationSim CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# macOS: silence OpenGL deprecation warnings
if(APPLE)
    add_definitions(-DGL_SILENCE_DEPRECATION)
endif()

include(FetchContent)

# CMake 4.x policy: allow sub-projects with older cmake_minimum_required
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# Eigen (header-only) — declared and made available FIRST so its "uninstall"
# custom target is registered before GLFW, which guards with "if(NOT TARGET uninstall)"
FetchContent_Declare(eigen
    GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
    GIT_TAG        3.4.0)
set(EIGEN_BUILD_DOC OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(eigen)

# GLFW
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.3.9)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# GLAD
FetchContent_Declare(glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG        v0.1.36)
set(GLAD_PROFILE "core" CACHE STRING "" FORCE)
set(GLAD_API "gl=3.3" CACHE STRING "" FORCE)
FetchContent_MakeAvailable(glad)

# Dear ImGui (manual — no CMakeLists in repo)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.90.4)
FetchContent_MakeAvailable(imgui)

add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui_lib PUBLIC glfw)

# GLM (header-only)
FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        0.9.9.8)
FetchContent_MakeAvailable(glm)

# nlohmann/json (header-only)
FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3)
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_MakeAvailable(json)

# stb (header-only — single header)
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        f75e8d1cad7d90d72ef7a4661f1b994ef78b4e31)
FetchContent_MakeAvailable(stb)

# Collect all source files
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

find_package(CURL REQUIRED)

add_executable(PopulationSim ${SOURCES})

target_include_directories(PopulationSim PRIVATE
    src
    ${glad_SOURCE_DIR}/include
    ${stb_SOURCE_DIR})

target_link_libraries(PopulationSim PRIVATE
    glfw
    glad
    imgui_lib
    Eigen3::Eigen
    glm
    nlohmann_json::nlohmann_json
    CURL::libcurl)

# Copy data/ and assets/ next to executable
add_custom_command(TARGET PopulationSim POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:PopulationSim>/data
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:PopulationSim>/assets)
