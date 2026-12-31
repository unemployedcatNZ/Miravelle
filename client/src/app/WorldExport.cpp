#include "app/MiravelleClient.h"

#include "miravelle/shared/Log.h"

#include <filesystem>
#include <fstream>
#include <string>

// Writes the world's solid shapes and trees for the server (--export-collision).
namespace mv {

bool MiravelleClient::ExportCollision(const std::string& path) const
{
    const std::vector<std::uint8_t> bytes = m_scene->collision->SaveShapes();
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        MV_ERROR("Couldn't write {}", path);
        return false;
    }
    MV_INFO("Wrote {} collision shapes to {} (hash {:016x})", m_scene->collision->ShapeCount(), path, m_scene->collision->ShapesHash());

    // The trees, beside it, so the server knows where everyone can chop.
    const std::string treePath = std::filesystem::path(path).replace_extension(".trees").string();
    const std::vector<std::uint8_t> treeBytes = m_treeField.Serialize();
    std::ofstream treeOut(treePath, std::ios::binary);
    treeOut.write(reinterpret_cast<const char*>(treeBytes.data()), static_cast<std::streamsize>(treeBytes.size()));
    if (!treeOut) {
        MV_ERROR("Couldn't write {}", treePath);
        return false;
    }
    MV_INFO("Wrote {} trees to {}", m_treeField.Count(), treePath);
    return true;
}

} // namespace mv
