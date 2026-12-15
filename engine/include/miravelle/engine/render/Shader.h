#pragma once

#include <glm/glm.hpp>

#include <string>
#include <string_view>
#include <unordered_map>

namespace mv {

// A compiled and linked GPU program (vertex + fragment shader).
class Shader {
public:
    Shader(std::string_view vertexSource, std::string_view fragmentSource, std::string_view debugName);
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void Bind() const;

    void Set(std::string_view name, int value);
    void Set(std::string_view name, float value);
    void Set(std::string_view name, const glm::vec2& value);
    void Set(std::string_view name, const glm::vec3& value);
    void Set(std::string_view name, const glm::vec4& value);
    void Set(std::string_view name, const glm::mat4& value);

private:
    int Location(std::string_view name);

    unsigned m_program = 0;
    std::string m_name;
    std::unordered_map<std::string, int> m_locations;
};

} // namespace mv
