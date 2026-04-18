#pragma once
#include <glad/glad.h>
#include <string>
#include <unordered_map>
#include <glm/glm.hpp>

class ShaderManager {
public:
    // Compile and link a named shader program from GLSL source strings.
    bool compile(const std::string& name,
                 const std::string& vert_src,
                 const std::string& frag_src);

    GLuint get(const std::string& name) const;
    void   use(const std::string& name) const;

    void set_uniform(const std::string& name, const std::string& uniform, int val) const;
    void set_uniform(const std::string& name, const std::string& uniform, float val) const;
    void set_uniform(const std::string& name, const std::string& uniform, const glm::mat4& val) const;
    void set_uniform(const std::string& name, const std::string& uniform, const glm::vec3& val) const;

private:
    std::unordered_map<std::string, GLuint> programs_;
    GLuint compile_shader(GLenum type, const std::string& src) const;
};
