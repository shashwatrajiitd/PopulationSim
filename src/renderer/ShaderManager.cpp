#include "ShaderManager.h"
#include <iostream>
#include <glm/gtc/type_ptr.hpp>

GLuint ShaderManager::compile_shader(GLenum type, const std::string& src) const {
    GLuint shader = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(shader, 1, &c, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(shader, 512, nullptr, log);
        std::cerr << "Shader compile error ("
                  << (type == GL_VERTEX_SHADER ? "vertex" : "fragment")
                  << "): " << log << "\n";
    }
    return shader;
}

bool ShaderManager::compile(const std::string& name,
                             const std::string& vert_src,
                             const std::string& frag_src) {
    GLuint vert = compile_shader(GL_VERTEX_SHADER,   vert_src);
    GLuint frag = compile_shader(GL_FRAGMENT_SHADER, frag_src);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vert);
    glAttachShader(prog, frag);
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(prog, 512, nullptr, log);
        std::cerr << "Shader link error (" << name << "): " << log << "\n";
        glDeleteShader(vert);
        glDeleteShader(frag);
        glDeleteProgram(prog);
        return false;
    }
    glDeleteShader(vert);
    glDeleteShader(frag);
    programs_[name] = prog;
    return true;
}

GLuint ShaderManager::get(const std::string& name) const {
    auto it = programs_.find(name);
    return (it != programs_.end()) ? it->second : 0;
}

void ShaderManager::use(const std::string& name) const {
    glUseProgram(get(name));
}

void ShaderManager::set_uniform(const std::string& n, const std::string& u, int v) const {
    glUniform1i(glGetUniformLocation(get(n), u.c_str()), v);
}
void ShaderManager::set_uniform(const std::string& n, const std::string& u, float v) const {
    glUniform1f(glGetUniformLocation(get(n), u.c_str()), v);
}
void ShaderManager::set_uniform(const std::string& n, const std::string& u, const glm::mat4& v) const {
    glUniformMatrix4fv(glGetUniformLocation(get(n), u.c_str()), 1, GL_FALSE, glm::value_ptr(v));
}
void ShaderManager::set_uniform(const std::string& n, const std::string& u, const glm::vec3& v) const {
    glUniform3fv(glGetUniformLocation(get(n), u.c_str()), 1, glm::value_ptr(v));
}
