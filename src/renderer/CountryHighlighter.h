#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include "ShaderManager.h"
#include "../data/CountryDataStore.h"

class CountryHighlighter {
public:
    // Cast ray from screen pixel, returns ISO code of hit country ("" if none).
    std::string pick(int screen_x, int screen_y,
                     int viewport_w, int viewport_h,
                     const glm::mat4& view, const glm::mat4& proj,
                     float rotation_y,
                     const CountryDataStore& store);

    // Draw outline around selected country (GL_LINES).
    void draw_outline(const std::string& code,
                      const CountryDataStore& store,
                      const glm::mat4& mvp,
                      ShaderManager& shaders);

    static const char* OUTLINE_VERT;
    static const char* OUTLINE_FRAG;

private:
    GLuint outline_vao_ = 0, outline_vbo_ = 0;
    std::string cached_code_;
    int outline_vertex_count_ = 0;

    void build_outline(const std::string& code, const CountryDataStore& store);

    static glm::vec3 to_sphere(float lat, float lon);
    static bool point_in_polygon(glm::vec2 pt, const std::vector<glm::vec2>& poly);
};
