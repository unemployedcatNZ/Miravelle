#include "TestFramework.h"
#include "miravelle/engine/render/MeshBuilder.h"
#include "miravelle/engine/render/MeshChunks.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <vector>

MV_TEST("Character profiles share vertices across strips and close the last segment")
{
    mv::MeshBuilder mesh;
    const mv::MeshBuilder::Ring low{{0, 0, 0}, {1, 1}, glm::vec4(1)};
    const mv::MeshBuilder::Ring middle{{0, 1, 0.2f}, {0.7f, 1}, glm::vec4(1)};
    const mv::MeshBuilder::Ring high{{0, 2, 0}, {0.9f, 1}, glm::vec4(1)};
    mesh.AddProfile({low}, 8);
    mesh.AddProfile({low, middle}, 2);
    MV_CHECK(mesh.VertexCount() == 0);
    mesh.AddProfile({low, middle, high}, 8);
    MV_CHECK(mesh.VertexCount() == 24);
    MV_CHECK(mesh.TriangleCount() == 32);
    mesh.AddProfile({low, middle}, 5);
    MV_CHECK(mesh.VertexCount() == 34);
    MV_CHECK(mesh.TriangleCount() == 42);
}

MV_TEST("Splitting a mesh into chunks keeps every triangle, each inside its chunk's box")
{
    std::vector<mv::Vertex> vertices;
    std::vector<std::uint32_t> indices;
    const auto add = [&](float x, float z, float size) {
        for (const glm::vec2 corner : {glm::vec2(0.0f), {size, 0.0f}, {0.0f, size}}) {
            indices.push_back(static_cast<std::uint32_t>(vertices.size()));
            vertices.push_back({{x + corner.x, x * 0.1f, z + corner.y}, {0, 1, 0}, glm::vec4(1)});
        }
    };
    for (int i = 0; i < 400; ++i) add(static_cast<float>(i % 20) * 11.0f - 90.0f, static_cast<float>(i / 20) * 13.0f, 2.0f);
    add(-90.0f, 0.0f, 250.0f); // wider than any chunk
    const auto triangles = [](const std::vector<std::uint32_t>& from) {
        std::vector<std::array<std::uint32_t, 3>> list;
        for (std::size_t i = 0; i < from.size(); i += 3) list.push_back({from[i], from[i + 1], from[i + 2]});
        std::sort(list.begin(), list.end());
        return list;
    };
    const auto before = triangles(indices);
    const std::vector<mv::MeshChunk> chunks = mv::SplitIntoChunks(vertices, indices, 48.0f);
    MV_CHECK(chunks.size() > 10 && triangles(indices) == before);
    std::uint32_t next = 0;
    for (const mv::MeshChunk& chunk : chunks) {
        MV_CHECK(chunk.firstIndex == next && chunk.indexCount > 0);
        next += chunk.indexCount;
        for (std::uint32_t i = chunk.firstIndex; i < next; ++i) {
            const glm::vec3& p = vertices[indices[i]].position;
            MV_CHECK(glm::all(glm::greaterThanEqual(p, chunk.min)) && glm::all(glm::lessThanEqual(p, chunk.max)));
        }
    }
    MV_CHECK(next == indices.size());
}

MV_TEST("A box is drawn if any of it is in view, and left out if it's wholly behind or to one side")
{
    const glm::mat4 view = glm::perspective(glm::radians(60.0f), 1.6f, 0.1f, 500.0f) * glm::lookAt(glm::vec3(0, 2, 0), glm::vec3(0, 2, -10), glm::vec3(0, 1, 0));
    MV_CHECK(mv::BoxInView(view, {-5, 0, -60}, {5, 10, -50}));
    MV_CHECK(mv::BoxInView(view, {-300, -5, -300}, {300, 50, 300})); // all round the camera
    MV_CHECK(mv::BoxInView(view, {-200, 0, -101}, {-40, 10, -100})); // one end of it
    MV_CHECK(!mv::BoxInView(view, {-5, 0, 50}, {5, 10, 60}));
    MV_CHECK(!mv::BoxInView(view, {200, 0, -60}, {210, 10, -50}));
    MV_CHECK(!mv::BoxInView(view, {-5, 0, -800}, {5, 10, -700})); // beyond the far plane
}
