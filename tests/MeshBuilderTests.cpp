#include "TestFramework.h"
#include "miravelle/engine/render/MeshBuilder.h"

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
