#pragma once

// Reading JSON fields strictly, noting every mistake against its file and field.

#include <nlohmann/json.hpp>

#include <algorithm>
#include <initializer_list>

namespace mv::game {

using nlohmann::json;

// Reads fields from one JSON object, noting every problem against the file and the field's path.
class Reader {
public:
    Reader(const std::string& file, std::vector<std::string>& errors)
        : m_file(file), m_errors(errors)
    {
    }

    void Error(const std::string& path, const std::string& what) { m_errors.push_back(m_file + ": " + (path.empty() ? "" : path + ": ") + what); }
    bool Ok() const { return m_count == m_errors.size(); }
    void Begin() { m_count = m_errors.size(); }

    // Every field in `o` must be one of `known` (catches spelling mistakes, which would otherwise be silently ignored).
    bool Object(const json& o, const std::string& path, std::initializer_list<const char*> known)
    {
        if (!o.is_object()) {
            Error(path, "should be an object { ... }");
            return false;
        }
        for (auto it = o.begin(); it != o.end(); ++it) {
            if (std::none_of(known.begin(), known.end(), [&](const char* k) { return it.key() == k; })) {
                std::string list;
                for (const char* k : known) list += (list.empty() ? "" : ", ") + std::string(k);
                Error(Join(path, it.key()), "isn't a field here (expected one of: " + list + ")");
            }
        }
        return true;
    }

    std::string String(const json& o, const std::string& path, const char* key, bool required)
    {
        if (!o.contains(key)) {
            if (required) Error(Join(path, key), "is missing");
            return {};
        }
        const json& v = o[key];
        if (!v.is_string()) {
            Error(Join(path, key), "should be text in quotes");
            return {};
        }
        std::string s = v.get<std::string>();
        if (required && s.empty()) Error(Join(path, key), "is empty");
        return s;
    }

    std::int64_t Number(const json& o, const std::string& path, const char* key, std::int64_t fallback, std::int64_t min, std::int64_t max)
    {
        if (!o.contains(key)) return fallback;
        const json& v = o[key];
        if (!v.is_number_integer()) {
            Error(Join(path, key), "should be a whole number");
            return fallback;
        }
        const auto n = v.get<std::int64_t>();
        if (n < min || n > max) {
            Error(Join(path, key), "should be between " + std::to_string(min) + " and " + std::to_string(max));
            return fallback;
        }
        return n;
    }

    bool Bool(const json& o, const std::string& path, const char* key, bool fallback)
    {
        if (!o.contains(key)) return fallback;
        if (!o[key].is_boolean()) {
            Error(Join(path, key), "should be true or false");
            return fallback;
        }
        return o[key].get<bool>();
    }

    float Decimal(const json& o, const std::string& path, const char* key, float fallback, float min, float max)
    {
        if (!o.contains(key)) return fallback;
        const json& v = o[key];
        if (!v.is_number()) {
            Error(Join(path, key), "should be a number");
            return fallback;
        }
        const auto n = v.get<double>();
        if (n < min || n > max) {
            Error(Join(path, key), "should be between " + Num(min) + " and " + Num(max));
            return fallback;
        }
        return static_cast<float>(n);
    }

    static std::string Num(float v)
    {
        std::string s = std::to_string(v);
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
        return s;
    }

    std::vector<std::string> Strings(const json& o, const std::string& path, const char* key, bool required)
    {
        std::vector<std::string> out;
        if (!o.contains(key)) {
            if (required) Error(Join(path, key), "is missing");
            return out;
        }
        const json& v = o[key];
        if (!v.is_array()) {
            Error(Join(path, key), "should be a list [ ... ]");
            return out;
        }
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (!v[i].is_string() || v[i].get<std::string>().empty()) {
                Error(Join(path, key) + "[" + std::to_string(i) + "]", "should be text in quotes");
                continue;
            }
            out.push_back(v[i].get<std::string>());
        }
        if (required && out.empty() && Ok()) Error(Join(path, key), "needs at least one entry");
        return out;
    }

    static std::string Join(const std::string& path, const std::string& key) { return path.empty() ? key : path + "." + key; }

private:
    std::string m_file;
    std::vector<std::string>& m_errors;
    std::size_t m_count = 0;
};

inline bool Parse(const std::string& text, Reader& r, json& out)
{
    try {
        out = json::parse(text, nullptr, true, /*ignore_comments=*/true);
        return true;
    } catch (const json::parse_error& e) {
        // nlohmann reports a byte offset; turn it into a line and column.
        const std::size_t at = std::min<std::size_t>(e.byte > 0 ? e.byte - 1 : 0, text.size());
        const auto line = 1 + std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n');
        const std::size_t lineStart = text.rfind('\n', at > 0 ? at - 1 : 0);
        const std::size_t column = lineStart == std::string::npos ? at + 1 : at - lineStart;
        r.Error("", "isn't valid JSON near line " + std::to_string(line) + ", column " + std::to_string(column) +
                        " (check for a missing comma, quote or bracket)");
        return false;
    }
}

} // namespace mv::game
