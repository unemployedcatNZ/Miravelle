#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;

struct Image {
    int width = 0, height = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels;

    explicit Image(const std::string& path)
        : pixels(stbi_load(path.c_str(), &width, &height, nullptr, 4), stbi_image_free) {}
};

bool Compare(const std::string& name)
{
    const Image before("reference/" + name), after("ui-preview/" + name);
    if (!before.pixels || !after.pixels || before.width != after.width || before.height != after.height) {
        std::fprintf(stderr, "%s: missing, unreadable or different dimensions (%dx%d vs %dx%d)\n",
                     name.c_str(), before.width, before.height, after.width, after.height);
        return false;
    }
    const auto count = static_cast<std::size_t>(before.width) * before.height;
    std::vector<stbi_uc> diff(count * 3);
    std::size_t changed = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto* a = before.pixels.get() + i * 4;
        const auto* b = after.pixels.get() + i * 4;
        int delta = 0;
        for (int c = 0; c < 4; ++c) delta = std::max(delta, std::abs(a[c] - b[c]));
        if (delta > 4) {
            ++changed;
            diff[i * 3] = 255;
            diff[i * 3 + 2] = 128;
        } else {
            for (int c = 0; c < 3; ++c) diff[i * 3 + c] = b[c] / 3;
        }
    }
    if (changed == 0) return true;
    std::fprintf(stderr, "%s: %zu changed pixels\n", name.c_str(), changed);
    if (!stbi_write_png(("difference/" + name).c_str(), before.width, before.height, 3, diff.data(), before.width * 3))
        std::fprintf(stderr, "Failed to save difference for %s\n", name.c_str());
    return false;
}
} // namespace

// Run in a separate process so comparing saved PNGs needs no graphics context.
int CompareScreenshots()
{
    fs::create_directories("difference");
    std::set<std::string> names;
    for (const auto* dir : {"reference", "ui-preview"}) {
        for (const auto& entry : fs::directory_iterator(dir)) {
            if (entry.path().extension() == ".png") names.insert(entry.path().filename().string());
        }
    }
    int failures = 0;
    for (const auto& name : names) {
        if (!Compare(name)) ++failures;
    }
    std::printf("Compared %zu UI screenshots, %d failures\n", names.size(), failures);
    constexpr std::size_t expected = 17 * 3; // states per resolution, across the three software captures
    if (names.size() != expected) std::fprintf(stderr, "Expected %zu UI screenshots, found %zu\n", expected, names.size());
    return names.size() == expected && failures == 0 ? 0 : 1;
}
