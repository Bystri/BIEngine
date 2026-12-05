#pragma once

#include "Vertex.h"
#include "Texture.h"
#include "../StdLib/DynamicArray.h"

namespace BIEngine {

struct MeshBounds {
   glm::vec3 center{0.0f};
   // Negative half extents indicate that bounds are unavailable.
   glm::vec3 halfExtents{-1.0f};
};

class Mesh {
   friend class MeshGeometryGenerator;

public:
   Mesh(DynamicArray<Vertex> vertices, DynamicArray<unsigned int> indices);

   const MeshBounds& GetLocalBounds() const { return m_localBounds; }

   unsigned int GetVao() const { return m_VAO; }

   const DynamicArray<Vertex>& GetVertices() const { return m_vertices; }

   const DynamicArray<unsigned int>& GetIndices() const { return m_indices; }

private:
   void setupMesh();

private:
   MeshBounds m_localBounds;
   DynamicArray<Vertex> m_vertices;
   DynamicArray<unsigned int> m_indices;

   unsigned int m_VAO, m_VBO, m_EBO;
};

} // namespace BIEngine
