#include "GlobeRenderer.h"
#include "CountryHighlighter.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <vector>
#include <iostream>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

const char* GlobeRenderer::GLOBE_VERT = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec2 aUV;
out vec2 vUV;
uniform mat4 uMVP;
void main() {
    vUV = aUV;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

const char* GlobeRenderer::GLOBE_FRAG = R"(
#version 330 core
in vec2 vUV;
out vec4 FragColor;
uniform sampler2D uTexture;
void main() {
    FragColor = texture(uTexture, vUV);
}
)";

const char* GlobeRenderer::BOUNDARY_VERT = R"(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 uMVP;
void main() { gl_Position = uMVP * vec4(aPos, 1.0); }
)";

const char* GlobeRenderer::BOUNDARY_FRAG = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 uColor;
void main() { FragColor = vec4(uColor, 0.7); }
)";

// GeoJSON is (lon, lat). Map to sphere: phi is polar angle from +Y axis,
// theta is azimuth around Y. Texture is equirectangular with origin at
// (lon=-180, lat=+90), so UV and position must use consistent conventions.
glm::vec3 GlobeRenderer::to_sphere(float lat, float lon) {
    float phi   = glm::radians(90.0f - lat);
    float theta = glm::radians(lon + 180.0f);
    return {std::sin(phi) * std::cos(theta),
            std::cos(phi),
            std::sin(phi) * std::sin(theta)};
}

void GlobeRenderer::build_sphere(int stacks, int slices) {
    struct Vertex { glm::vec3 pos; glm::vec2 uv; };
    std::vector<Vertex>   vertices;
    std::vector<unsigned> indices;

    for (int i = 0; i <= stacks; ++i) {
        float phi = glm::pi<float>() * i / stacks;
        for (int j = 0; j <= slices; ++j) {
            float theta = 2.0f * glm::pi<float>() * j / slices;
            glm::vec3 p = {std::sin(phi) * std::cos(theta),
                           std::cos(phi),
                           std::sin(phi) * std::sin(theta)};
            glm::vec2 uv = {(float)j / slices, (float)i / stacks};
            vertices.push_back({p, uv});
        }
    }
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            int a = i * (slices + 1) + j;
            int b = a + slices + 1;
            indices.insert(indices.end(),
                           {(unsigned)a,   (unsigned)b,   (unsigned)(a + 1),
                            (unsigned)b,   (unsigned)(b + 1), (unsigned)(a + 1)});
        }
    }
    index_count_ = static_cast<int>(indices.size());

    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);

    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 vertices.size() * sizeof(Vertex),
                 vertices.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &ebo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 indices.size() * sizeof(unsigned),
                 indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void*)sizeof(glm::vec3));
    glBindVertexArray(0);
}

void GlobeRenderer::build_boundaries(const CountryDataStore& store) {
    std::vector<glm::vec3> pts;
    for (auto& cs : store.all()) {
        auto& poly = cs.boundary_poly;
        if (poly.size() < 2) continue;
        for (size_t i = 0; i < poly.size(); ++i) {
            // boundary_poly is (lon, lat) per GeoJSON convention
            glm::vec2 a = poly[i];
            glm::vec2 b = poly[(i + 1) % poly.size()];
            pts.push_back(to_sphere(a.y, a.x) * 1.002f);
            pts.push_back(to_sphere(b.y, b.x) * 1.002f);
        }
    }
    boundary_vertex_count_ = static_cast<int>(pts.size());

    if (boundary_vao_ == 0) {
        glGenVertexArrays(1, &boundary_vao_);
        glGenBuffers(1, &boundary_vbo_);
    }
    glBindVertexArray(boundary_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, boundary_vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 pts.size() * sizeof(glm::vec3),
                 pts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);
    glBindVertexArray(0);

    boundaries_built_ = true;
}

GLuint GlobeRenderer::load_texture(const std::string& path) {
    int w = 0, h = 0, ch = 0;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &ch, 3);
    if (!data) {
        std::cerr << "Failed to load texture: " << path << "\n";
        return 0;
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0,
                 GL_RGB, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    stbi_image_free(data);
    return tex;
}

void GlobeRenderer::init(ShaderManager& shaders) {
    shaders.compile("globe",    GLOBE_VERT,    GLOBE_FRAG);
    shaders.compile("boundary", BOUNDARY_VERT, BOUNDARY_FRAG);
    shaders.compile("outline",
        CountryHighlighter::OUTLINE_VERT,
        CountryHighlighter::OUTLINE_FRAG);
    build_sphere(64, 128);
    texture_ = load_texture("assets/earth_8k.jpg");
}

void GlobeRenderer::update_heatmap(const CountryDataStore& store) {
    // Reserved for future per-country color shader uniforms.
    (void)store;
}

void GlobeRenderer::draw(const glm::mat4& view, const glm::mat4& proj,
                          float rotation_y, ShaderManager& shaders) {
    glm::mat4 model = glm::rotate(glm::mat4(1.0f), rotation_y, {0, 1, 0});
    glm::mat4 mvp   = proj * view * model;

    shaders.use("globe");
    shaders.set_uniform("globe", "uMVP", mvp);
    shaders.set_uniform("globe", "uTexture", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, index_count_, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void GlobeRenderer::draw_boundaries(const CountryDataStore& store,
                                     const glm::mat4& mvp,
                                     ShaderManager& shaders) {
    if (!boundaries_built_) build_boundaries(store);
    if (boundary_vertex_count_ == 0) return;

    shaders.use("boundary");
    shaders.set_uniform("boundary", "uMVP", mvp);
    shaders.set_uniform("boundary", "uColor", glm::vec3(1.0f, 1.0f, 1.0f));
    glBindVertexArray(boundary_vao_);
    glDrawArrays(GL_LINES, 0, boundary_vertex_count_);
    glBindVertexArray(0);
}
