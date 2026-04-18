#include "CountryHighlighter.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <algorithm>

const char* CountryHighlighter::OUTLINE_VERT = R"(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 uMVP;
void main() { gl_Position = uMVP * vec4(aPos, 1.0); }
)";

const char* CountryHighlighter::OUTLINE_FRAG = R"(
#version 330 core
out vec4 FragColor;
void main() { FragColor = vec4(1.0, 0.85, 0.0, 1.0); }
)";

glm::vec3 CountryHighlighter::to_sphere(float lat, float lon) {
    float phi   = glm::radians(90.0f - lat);
    float theta = glm::radians(lon + 180.0f);
    return {std::sin(phi) * std::cos(theta),
            std::cos(phi),
            std::sin(phi) * std::sin(theta)};
}

// poly is (lon, lat) pairs per GeoJSON convention.
// pt is (lon, lat).
bool CountryHighlighter::point_in_polygon(glm::vec2 pt,
                                           const std::vector<glm::vec2>& poly) {
    int n = static_cast<int>(poly.size());
    bool inside = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        if (((poly[i].y > pt.y) != (poly[j].y > pt.y)) &&
            (pt.x < (poly[j].x - poly[i].x) *
                    (pt.y - poly[i].y) /
                    (poly[j].y - poly[i].y) + poly[i].x))
            inside = !inside;
    }
    return inside;
}

std::string CountryHighlighter::pick(int sx, int sy, int vw, int vh,
                                      const glm::mat4& view, const glm::mat4& proj,
                                      float rotation_y,
                                      const CountryDataStore& store) {
    // Unproject screen pixel → world-space ray direction
    float ndcX = (2.0f * sx / vw) - 1.0f;
    float ndcY = 1.0f - (2.0f * sy / vh);
    glm::vec4 ray_clip(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 ray_eye = glm::inverse(proj) * ray_clip;
    ray_eye = {ray_eye.x, ray_eye.y, -1.0f, 0.0f};
    glm::vec3 ray_world = glm::normalize(
        glm::vec3(glm::inverse(view) * ray_eye));

    // Ray-sphere intersection (unit sphere at origin)
    glm::vec3 cam_pos = glm::vec3(glm::inverse(view) * glm::vec4(0, 0, 0, 1));
    float a = glm::dot(ray_world, ray_world);
    float b = 2.0f * glm::dot(cam_pos, ray_world);
    float c = glm::dot(cam_pos, cam_pos) - 1.0f;
    float disc = b * b - 4 * a * c;
    if (disc < 0) return "";

    float t = (-b - std::sqrt(disc)) / (2.0f * a);
    glm::vec3 hit = cam_pos + t * ray_world;

    // Un-rotate hit into the globe's local frame so we can compare to boundary lat/lon
    glm::mat4 inv_rot = glm::rotate(glm::mat4(1.0f), -rotation_y, {0, 1, 0});
    hit = glm::vec3(inv_rot * glm::vec4(hit, 0.0f));

    // Sphere point → lat/lon (inverse of to_sphere)
    float lat = glm::degrees(std::asin(std::clamp(hit.y, -1.0f, 1.0f)));
    float lon = glm::degrees(std::atan2(hit.z, hit.x)) - 180.0f;
    // Normalize lon to [-180, 180]
    while (lon < -180.0f) lon += 360.0f;
    while (lon >  180.0f) lon -= 360.0f;

    glm::vec2 pt(lon, lat);
    for (auto& cs : store.all())
        if (!cs.boundary_poly.empty() && point_in_polygon(pt, cs.boundary_poly))
            return cs.code;
    return "";
}

void CountryHighlighter::build_outline(const std::string& code,
                                        const CountryDataStore& store) {
    auto* cs = store.find(code);
    if (!cs || cs->boundary_poly.empty()) {
        outline_vertex_count_ = 0;
        return;
    }

    std::vector<glm::vec3> pts;
    auto& poly = cs->boundary_poly;
    for (size_t i = 0; i < poly.size(); ++i) {
        glm::vec2 a = poly[i];
        glm::vec2 b = poly[(i + 1) % poly.size()];
        pts.push_back(to_sphere(a.y, a.x) * 1.003f);
        pts.push_back(to_sphere(b.y, b.x) * 1.003f);
    }
    outline_vertex_count_ = static_cast<int>(pts.size());
    cached_code_ = code;

    if (outline_vao_ == 0) {
        glGenVertexArrays(1, &outline_vao_);
        glGenBuffers(1, &outline_vbo_);
    }
    glBindVertexArray(outline_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, outline_vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 pts.size() * sizeof(glm::vec3),
                 pts.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);
    glBindVertexArray(0);
}

void CountryHighlighter::draw_outline(const std::string& code,
                                       const CountryDataStore& store,
                                       const glm::mat4& mvp,
                                       ShaderManager& shaders) {
    if (code.empty()) return;
    if (code != cached_code_) build_outline(code, store);
    if (outline_vertex_count_ == 0) return;

    shaders.use("outline");
    shaders.set_uniform("outline", "uMVP", mvp);
    glLineWidth(2.5f);
    glBindVertexArray(outline_vao_);
    glDrawArrays(GL_LINES, 0, outline_vertex_count_);
    glBindVertexArray(0);
    glLineWidth(1.0f);
}
