#include "miravelle/engine/render/Shader.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

#include <stdexcept>
#include <string>

namespace mv {

namespace {

// Compiles one stage. A failure is thrown with the driver's log and the shader's name: our shaders are built into the
// game, so a failure means a bug (or a driver that can't run us), and the message is what we'd need to fix it.
GLuint Compile(GLenum stage, std::string_view source, std::string_view debugName)
{
    const GLuint shader = glCreateShader(stage);
    const char* text = source.data();
    const GLint length = static_cast<GLint>(source.size());
    glShaderSource(shader, 1, &text, &length);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(static_cast<size_t>(logLength > 1 ? logLength : 1), '\0');
        glGetShaderInfoLog(shader, logLength, nullptr, log.data());
        glDeleteShader(shader);
        throw std::runtime_error(std::string(debugName) +
            (stage == GL_VERTEX_SHADER ? " vertex" : " fragment") + " shader failed to compile:\n" + log);
    }
    return shader;
}

} // namespace

Shader::Shader(std::string_view vertexSource, std::string_view fragmentSource, std::string_view debugName)
    : m_name(debugName)
{
    const GLuint vs = Compile(GL_VERTEX_SHADER, vertexSource, debugName);
    const GLuint fs = Compile(GL_FRAGMENT_SHADER, fragmentSource, debugName);

    m_program = glCreateProgram();
    glAttachShader(m_program, vs);
    glAttachShader(m_program, fs);
    glLinkProgram(m_program);
    // The program keeps what it needs once linked; the separate stages can go.
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = GL_FALSE;
    glGetProgramiv(m_program, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint logLength = 0;
        glGetProgramiv(m_program, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(static_cast<size_t>(logLength > 1 ? logLength : 1), '\0');
        glGetProgramInfoLog(m_program, logLength, nullptr, log.data());
        glDeleteProgram(m_program);
        throw std::runtime_error(m_name + " shader failed to link:\n" + log);
    }
}

Shader::~Shader()
{
    glDeleteProgram(m_program);
}

void Shader::Bind() const
{
    glUseProgram(m_program);
}

// Uniform locations are looked up once by name and cached: asking the driver every frame is slow. A name the shader
// doesn't use (or that the compiler optimised away) gives -1, which GL quietly ignores when set; it's logged at debug
// level, since that's usually a typo.
int Shader::Location(std::string_view name)
{
    auto it = m_locations.find(std::string(name));
    if (it != m_locations.end()) {
        return it->second;
    }
    const std::string key(name);
    const int location = glGetUniformLocation(m_program, key.c_str());
    if (location < 0) {
        MV_DEBUG("Shader '{}' has no active uniform '{}'", m_name, key);
    }
    m_locations.emplace(key, location);
    return location;
}

// glProgramUniform* sets a value on this program directly, without it having to be bound first.
void Shader::Set(std::string_view name, int value) { glProgramUniform1i(m_program, Location(name), value); }
void Shader::Set(std::string_view name, float value) { glProgramUniform1f(m_program, Location(name), value); }
void Shader::Set(std::string_view name, const glm::vec2& value) { glProgramUniform2fv(m_program, Location(name), 1, glm::value_ptr(value)); }
void Shader::Set(std::string_view name, const glm::vec3& value) { glProgramUniform3fv(m_program, Location(name), 1, glm::value_ptr(value)); }
void Shader::Set(std::string_view name, const glm::vec4& value) { glProgramUniform4fv(m_program, Location(name), 1, glm::value_ptr(value)); }
void Shader::Set(std::string_view name, const glm::mat4& value) { glProgramUniformMatrix4fv(m_program, Location(name), 1, GL_FALSE, glm::value_ptr(value)); }

} // namespace mv
