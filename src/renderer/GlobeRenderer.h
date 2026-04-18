#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>
#include <string>
#include "ShaderManager.h"
#include "../data/CountryDataStore.h"

class GlobeRenderer {
public:
    void init(ShaderManager& shaders);
    void update_heatmap(const CountryDataStore& store);
    void draw(const glm::mat4& view, const glm::mat4& proj,
              float rotation_y, ShaderManager& shaders);
    void draw_boundaries(const CountryDataStore& store,
                         const glm::mat4& mvp, ShaderManager& shaders);

    static const char* GLOBE_VERT;
    static const char* GLOBE_FRAG;
    static const char* BOUNDARY_VERT;
    static const char* BOUNDARY_FRAG;

private:
    GLuint vao_ = 0, vbo_ = 0, ebo_ = 0;
    GLuint texture_ = 0;
    GLuint boundary_vao_ = 0, boundary_vbo_ = 0;
    int    index_count_ = 0;
    int    boundary_vertex_count_ = 0;
    bool   boundaries_built_ = false;

    void build_sphere(int stacks, int slices);
    void build_boundaries(const CountryDataStore& store);
    GLuint load_texture(const std::string& path);

    // lat/lon (degrees) to 3D position on unit sphere
    static glm::vec3 to_sphere(float lat_deg, float lon_deg);
};
