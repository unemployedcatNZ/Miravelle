#include "miravelle/engine/ClientProfile.h"
#include "miravelle/engine/render/Mesh.h"

#include <glad/glad.h>

#include <cstddef>
#include <utility>

namespace mv {

namespace {

constexpr std::size_t kChunkedFrom = 600000; // indices: from here on a mesh is worth splitting up
constexpr float kChunkSize = 48.0f;

} // namespace

Mesh::Mesh(const std::vector<Vertex>& vertices, std::vector<std::uint32_t> indices)
    : m_indexCount(indices.size())
{
    if (indices.size() >= kChunkedFrom) {
        profile::Span split("chunk_split");
        m_chunks = SplitIntoChunks(vertices, indices, kChunkSize);
    }
    profile::Span upload("mesh_upload");

    glCreateBuffers(1, &m_vbo);
    glNamedBufferStorage(m_vbo, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(), 0);

    glCreateBuffers(1, &m_ebo);
    glNamedBufferStorage(m_ebo, static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint32_t)), indices.data(), 0);

    glCreateVertexArrays(1, &m_vao);
    glVertexArrayVertexBuffer(m_vao, 0, m_vbo, 0, sizeof(Vertex));
    glVertexArrayElementBuffer(m_vao, m_ebo);

    glEnableVertexArrayAttrib(m_vao, 0);
    glVertexArrayAttribFormat(m_vao, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, position));
    glVertexArrayAttribBinding(m_vao, 0, 0);

    glEnableVertexArrayAttrib(m_vao, 1);
    glVertexArrayAttribFormat(m_vao, 1, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, normal));
    glVertexArrayAttribBinding(m_vao, 1, 0);

    glEnableVertexArrayAttrib(m_vao, 2);
    glVertexArrayAttribFormat(m_vao, 2, 4, GL_FLOAT, GL_FALSE, offsetof(Vertex, color));
    glVertexArrayAttribBinding(m_vao, 2, 0);
}

Mesh::~Mesh()
{
    Release();
}

Mesh::Mesh(Mesh&& other) noexcept
    : m_vao(std::exchange(other.m_vao, 0))
    , m_vbo(std::exchange(other.m_vbo, 0))
    , m_ebo(std::exchange(other.m_ebo, 0))
    , m_indexCount(std::exchange(other.m_indexCount, 0))
    , m_chunks(std::move(other.m_chunks))
{
}

Mesh& Mesh::operator=(Mesh&& other) noexcept
{
    if (this != &other) {
        Release();
        m_vao = std::exchange(other.m_vao, 0);
        m_vbo = std::exchange(other.m_vbo, 0);
        m_ebo = std::exchange(other.m_ebo, 0);
        m_indexCount = std::exchange(other.m_indexCount, 0);
        m_chunks = std::move(other.m_chunks);
    }
    return *this;
}

void Mesh::Release()
{
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_ebo) glDeleteBuffers(1, &m_ebo);
    m_vao = m_vbo = m_ebo = 0;
}

void Mesh::Draw(const glm::mat4& toClip) const
{
    glBindVertexArray(m_vao);
    if (m_chunks.empty()) {
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(m_indexCount), GL_UNSIGNED_INT, nullptr);
        return;
    }
    // The chunks in view, neighbours in the index list run together.
    std::vector<GLsizei> counts;
    std::vector<const void*> starts;
    std::uint32_t end = 0;
    for (const MeshChunk& chunk : m_chunks) {
        if (!BoxInView(toClip, chunk.min, chunk.max)) continue;
        if (!counts.empty() && chunk.firstIndex == end) {
            counts.back() += static_cast<GLsizei>(chunk.indexCount);
        } else {
            counts.push_back(static_cast<GLsizei>(chunk.indexCount));
            starts.push_back(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(chunk.firstIndex) * sizeof(std::uint32_t)));
        }
        end = chunk.firstIndex + chunk.indexCount;
    }
    glMultiDrawElements(GL_TRIANGLES, counts.data(), GL_UNSIGNED_INT, starts.data(), static_cast<GLsizei>(counts.size()));
}

} // namespace mv
