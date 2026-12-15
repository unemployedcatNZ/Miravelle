#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace mv::net {

// Writes values into a byte buffer for sending over the network (little-endian, as on every platform we ship).
class ByteWriter {
public:
    template <typename T>
        requires std::is_arithmetic_v<T> || std::is_enum_v<T>
    void Put(T value)
    {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
        m_data.insert(m_data.end(), bytes, bytes + sizeof(T));
    }

    void PutBool(bool value) { Put<std::uint8_t>(value ? 1 : 0); }
    void PutVec2(const glm::vec2& v) { Put(v.x); Put(v.y); }
    void PutVec3(const glm::vec3& v) { Put(v.x); Put(v.y); Put(v.z); }

    // Length-prefixed (up to 65535 bytes).
    void PutString(std::string_view text)
    {
        const auto length = static_cast<std::uint16_t>(std::min<std::size_t>(text.size(), 0xFFFF));
        Put(length);
        m_data.insert(m_data.end(), text.begin(), text.begin() + length);
    }

    const std::vector<std::uint8_t>& Data() const { return m_data; }
    std::vector<std::uint8_t>&& Take() { return std::move(m_data); }

private:
    std::vector<std::uint8_t> m_data;
};

// Reads values back. Never reads past the end: once anything is missing, Ok() turns false and reads return zeros.
// Data from the network can be anything, so always check Ok() before trusting what was read.
class ByteReader {
public:
    explicit ByteReader(std::span<const std::uint8_t> data) : m_data(data) {}

    template <typename T>
        requires std::is_arithmetic_v<T> || std::is_enum_v<T>
    T Get()
    {
        T value{};
        if (m_position + sizeof(T) > m_data.size()) {
            m_ok = false;
            m_position = m_data.size();
            return value;
        }
        std::memcpy(&value, m_data.data() + m_position, sizeof(T));
        m_position += sizeof(T);
        return value;
    }

    bool GetBool() { return Get<std::uint8_t>() != 0; }
    glm::vec2 GetVec2()
    {
        const float x = Get<float>();
        return {x, Get<float>()};
    }
    glm::vec3 GetVec3()
    {
        const float x = Get<float>();
        const float y = Get<float>();
        return {x, y, Get<float>()};
    }

    // Strings longer than maxLength are rejected (Ok() turns false).
    std::string GetString(std::size_t maxLength)
    {
        const auto length = Get<std::uint16_t>();
        if (!m_ok || length > maxLength || m_position + length > m_data.size()) {
            m_ok = false;
            return {};
        }
        std::string text(reinterpret_cast<const char*>(m_data.data() + m_position), length);
        m_position += length;
        return text;
    }

    bool Ok() const { return m_ok; }
    bool AtEnd() const { return m_position == m_data.size(); }

private:
    std::span<const std::uint8_t> m_data;
    std::size_t m_position = 0;
    bool m_ok = true;
};

} // namespace mv::net
